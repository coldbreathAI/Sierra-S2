from collections import Counter
import argparse, hashlib, json, os, re, shutil, struct, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from disc import Disc

SECTOR=2048
MAX=16*1024*1024
def check(ok,why):
    if not ok: raise ValueError(why)
def digest(b):return hashlib.sha256(b).hexdigest()
def chunks(b,start=0,end=None):
    if end is None:end=len(b)
    pos=start
    while pos<end:
        check(pos+12<=end,'truncated chunk')
        kind,sz,version=struct.unpack_from('<III',b,pos)
        nxt=pos+12+sz
        check(nxt<=end,'chunk size')
        yield kind,pos,nxt
        pos=nxt
def u32(b,p):return struct.unpack_from('<I',b,p)[0]
def u16(b,p):return struct.unpack_from('<H',b,p)[0]
def first(b):
    check(len(b)>=12 and u32(b,4)+12<=len(b),'RW header')
    return b[:u32(b,4)+12]
def img(p):
    data={}
    with p.open('rb') as f:
        sig,n=struct.unpack('<4sI',f.read(8))
        check(sig==b'VER2' and 0<n<=65536,'IMG VER2')
        end=(8+32*n+2047)//2048
        length=p.stat().st_size//SECTOR
        for off,size,raw,s in struct.iter_unpack('<IHH24s',f.read(n*32)):
            name=s.split(b'\0')[0].decode('ascii','replace').lower()
            if not name.endswith(('.txd','.dff')):continue
            if len(name)>23 or not re.fullmatch(r'[a-z0-9._ +()$@!&-]+',name):continue
            size=raw or size
            check(off>=end and size>0 and off+size<=length and size*SECTOR<=MAX,'IMG range')
            data.setdefault(name,(off*SECTOR,size*SECTOR))
    return data
def entry(f,r):
    f.seek(r[0]); b=f.read(r[1]);check(len(b)==r[1],'short read');return b
def txd(b,ps2=False):
    b=first(b)
    check(u32(b,0)==22 and u32(b,12)==1 and u32(b,16)==4,'TXD header')
    count=u16(b,24)
    parts=[]
    for kind,p,z in chunks(b,28):
        if kind==3:continue
        check(kind==21 and u32(b,p+12)==1,'native texture header')
        if ps2:
            check(b[p+24:p+28]==b'PS2\0' and u32(b,p+32)==2,'TXD PS2')
            name=b[p+44:p+44+u32(b,p+36)].split(b'\0')[0].lower()
        else:
            check(u32(b,p+24) in (8,9) and z>=p+112,'TXD PC')
            name=b[p+32:p+64].split(b'\0')[0].lower()
        parts.append((name,b[p:z]))
    check(count==len(parts),'texture count')
    return parts


def merge_txd(aa,bb,cc,stats):
    # Keep PS2 materials, then keep any keys only present in the PC engine.
    orig=txd(aa,True)
    base=txd(bb)
    converted=txd(cc)
    names={k for k,t in converted}
    check(names=={k for k,t in orig} and len(orig)==len(converted),'PS2 name mismatch')
    check(orig,'empty TXD')
    missing=[(k,t) for k,t in base if k not in names]
    parts=converted+missing
    check(len(parts)<4096,'too many textures')
    s=bytearray(cc[:28])
    struct.pack_into('<HH',s,24,len(parts),2)
    s.extend(b''.join(t for _,t in parts))
    s.extend(struct.pack('<III',3,0,u32(cc,8)))
    struct.pack_into('<I',s,4,len(s)-12)
    check(len(s)<=MAX,'TXD >16MiB')
    check(len(txd(s))==len(parts),'merged TXD invalid')
    stats['textures']+=len(orig)
    stats['pc_keys']+=len(missing)
    return bytes(s)

def dff_info(b):
    pos=0
    if u32(b,0)==0x2b:pos=12+u32(b,4)
    check(u32(b,pos)==16,'clump not found')
    end=pos+12+u32(b,pos+4)
    check(end<=len(b),'clump size')
    ids=Counter();declared=None
    for kind,a,z in chunks(b,pos+12,end):
        # Light frame references also use type 1, but are not clump headers.
        if a==pos+12:
            check(kind==1 and z-a==24, 'clump header')
            declared=struct.unpack_from('<III',b,a+12)
        if kind==20:ids['atoms']+=1
        if kind==18:ids['lights']+=1
        if kind==5:ids['cameras']+=1
        if kind==14:ids['frames']=u32(b,a+24)
        if kind==26:
            for k,x,y in chunks(b,a+12,z):
                if k==15:
                    ids['geometry']+=1
                    if u32(b,x+24)&0x01000000:ids['native']+=1
                    for typ,t,v in chunks(b,x+12,y):
                        if typ!=3:continue
                        for plugin,m,n in chunks(b,t+12,v):
                            if plugin in (0x116,0x253f2f8,0x253f2f9):ids[plugin]+=1
    check(tuple(ids[k] for k in ('atoms','lights','cameras'))==declared, 'clump count')
    return ids,end

def accept_model(aa,bb,cc):
    src,_=dff_info(aa)
    converted,n=dff_info(cc)
    check(not converted['native'] and 0<n<=MAX and converted['geometry']>0,'native DFF')
    for key in ('atoms','lights','cameras','frames','geometry',0x116):
        check(src[key]==converted[key],'structure mismatch '+str(key))
    return cc[:n]

def clothing(aa,bb):
    # PLAYER contains generic PC-compatible clumps for the three body shapes.
    # Preserve the three streams including frame/skin data and sector layout.
    check(len(aa)==len(bb),'clothing length')
    off=0
    for _ in range(3):
        src,n=dff_info(aa[off:])
        dst,m=dff_info(bb[off:])
        check(n==m and src==dst and not src['native'] and src['geometry'] and
              src['geometry']==src[0x116] and not src['cameras'] and not src['lights'],
              'clothing structure')
        off+=n
    check(not any(aa[off:]) and 0<=len(aa)-off<SECTOR,'clothing padding')
    return aa

def blocks(n):return (n+SECTOR-1)//SECTOR
def pack(out,paths):
    # Align both directory and streams to CD sectors. No absolute host paths.
    check(0<len(paths)<=65536,'IMG count')
    off=blocks(8+32*len(paths))
    with out.open('xb') as f:
        f.write(struct.pack('<4sI',b'VER2',len(paths)))
        for key,dst in paths:
            n=blocks(dst.stat().st_size)
            check(len(key.encode('ascii'))<24 and n<=MAX//SECTOR and n>0,'IMG entry')
            f.write(struct.pack('<IHH24s',off,n,0,key.encode('ascii')))
            off+=n
        f.write(bytes(-f.tell()%SECTOR))
        for key,dst in paths:
            with dst.open('rb') as src:shutil.copyfileobj(src,f)
            f.write(bytes(-f.tell()%SECTOR))
        check(f.tell()==off*SECTOR,'IMG padding')
    index=img(out)
    check(len(index)==len(paths),'IMG entries')
    with out.open('rb') as f:
        for key,dst in paths:
            data=entry(f,index[key]); size=dst.stat().st_size
            check(data[:size]==dst.read_bytes() and not any(data[size:]),'IMG verification')

def pcfiles(base):
    return {p.relative_to(base).as_posix().lower():p for p in (base/'models').rglob('*') if p.is_file()}

def convert_folder(ps,pc,cache,program,jobs,which):
    # Files in this cache are keyed by both the source bytes and the converter.
    # Do not keep a whole IMG or tens of thousands of streams in memory.
    targets=pcfiles(pc)
    datadir=cache/'work'
    datadir.mkdir(exist_ok=True,parents=True)
    records=[]
    for group in ('gta3','gta_int','cutscene','player'):
        path='models/'+group+'.img'
        a=img(ps/path); b=img(targets[path])
        for name,(offset,n) in a.items():
            if name not in b or (group=='player' and name.endswith('.dff')):continue
            if which!='all' and not name.endswith('.'+which):continue
            records.append((group,name,ps/path,offset,n))
    if which!='dff':
        for name,path in external(ps,targets):
            records.append(('external',name,path,0,path.stat().st_size))
    stamp=digest(program.read_bytes())
    def work(spec):
        group,name,path,offset,n=spec
        with path.open('rb') as f:raw=entry(f,(offset,n))
        key=digest(stamp.encode()+raw)
        suffix=Path(name).suffix
        target=cache/group/name
        sig=Path(str(target)+'.ok')
        if sig.is_file() and target.is_file() and sig.read_text()==key+' '+digest(target.read_bytes()):return None
        # Invalidate any previous success before trying different input.
        # A failed conversion must never make an old cached asset eligible.
        if sig.exists():sig.unlink()
        target.parent.mkdir(exist_ok=True,parents=True)
        with tempfile.TemporaryDirectory(dir=datadir) as tmp:
            src=Path(tmp)/('raw'+suffix);dst=Path(tmp)/('result'+suffix)
            src.write_bytes(raw)
            try:
                result=subprocess.run([str(program),str(src),str(dst)],stdin=subprocess.DEVNULL,
                                stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,timeout=35)
                if result.returncode or not dst.exists() or not (0<dst.stat().st_size<=MAX):
                    return group+'/'+name,'exit '+str(result.returncode)+' '+result.stderr.decode('utf-8','replace')[-240:]
                dst.replace(target)
                sig.write_text(key+' '+digest(target.read_bytes()))
                return None
            except subprocess.TimeoutExpired:return group+'/'+name,'timeout'
    fail={}
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for i,r in enumerate(pool.map(work,records)):
            if r:fail[r[0]]=r[1]
            if (i+1)%2000==0:print('Conversion',i+1,'/',len(records),'failures',len(fail),flush=True)
    (cache/('failures-'+which+'.json')).write_text(json.dumps(fail,indent=2))
    print(len(records),'entries,',len(fail),'failures',list(fail.items())[:2],flush=True)

def external(ps,targets):
    # Leave PC text, loading art and controller prompts in their original HD paths.
    for key,source in (('models/generic/vehicle.txd','models/generic/vehicle.txd'),
                       ('models/particle.txd','models/particle.txd'),
                       ('models/effectspc.txd','models/effects.txd')):
        if key in targets and (ps/source).is_file():yield key,ps/source

def assemble(ps,pc,cache,out,only,skip=()):
    check(not out.exists(),'destination exists')
    targets=pcfiles(pc)
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        folder=Path(tmp)/'ps2'
        (folder/'data').mkdir(parents=True)
        (folder/'models').mkdir()
        table=(ps/'data/timecyc.dat').read_bytes()
        rows=[s.strip() for s in table.splitlines() if s.strip() and not s.lstrip().startswith((b'/',b'#'))]
        check(len(rows)==184 and all(len(s.split()) in (51,52) for s in rows),'timecyc.dat')
        (folder/'data/timecyc.dat').write_bytes(table)
        report={'timecyc_sha256':digest(table),'groups':{},'fallback':{}}
        for group in ('gta3','gta_int','cutscene','player','external'):
            stats=Counter();report['groups'][group]=stats
            path='models/'+group+'.img'
            if group=='external':
                assets={k:(p,targets[k]) for k,p in external(ps,targets)}
                names=assets.keys()
            else:
                a=img(ps/path);b=img(targets[path]);names=[k for k in b if k in a]
                stats['pc_only']=len(b)-len(names);stats['ps2_only']=len(a)-len(names)
            paths=[]
            for name in names:
                target=cache/group/name
                dress=group=='player' and name.endswith('.dff')
                if only!='all' and not name.endswith('.'+only):continue
                try:
                    check(group+'/'+name not in skip,'retained for compatibility')
                    if group=='external':
                        aa,bb=[f.read_bytes() for f in assets[name]]
                    else:
                        with (ps/path).open('rb') as f,targets[path].open('rb') as g:
                            aa=entry(f,a[name]);bb=entry(g,b[name])
                    if dress:
                        if aa==bb:
                            stats['clothing_identical']+=1
                            continue
                        data=clothing(aa,bb)
                    else:
                        check(target.is_file() and Path(str(target)+'.ok').exists(),'conversion unavailable')
                        cc=target.read_bytes()
                        stamp=Path(str(target)+'.ok').read_text().split()
                        check(len(stamp)==2 and stamp[1]==digest(cc),'cached output changed')
                        if name.endswith('.txd'):data=merge_txd(aa,bb,cc,stats)
                        else:data=accept_model(aa,bb,cc)
                    dest=folder/name if group=='external' else Path(tmp)/group/name
                    dest.parent.mkdir(parents=True,exist_ok=True)
                    dest.write_bytes(data)
                    stats[name[-3:]]+=1
                    if group!='external':paths.append((name,dest))
                except (ValueError,struct.error) as error:report['fallback'][group+'/'+name]=str(error)
            if paths:pack(folder/path,paths)
            print(group,dict(stats),flush=True)
        print('Fallback',len(report['fallback']),Counter(report['fallback'].values()).most_common(10),flush=True)
        (folder/'report.json').write_text(json.dumps(report,indent=2))
        folder.rename(out)

def run():
    p=argparse.ArgumentParser(description='Sierra S2 / personal PS2 visual pack builder')
    p.add_argument('--pc',type=Path,required=True,help='PC data root')
    p.add_argument('--source',type=Path,required=True,help='PS2 ISO or extracted disc')
    p.add_argument('--converter',type=Path,required=True)
    p.add_argument('--out',type=Path,required=True,help='new destination, usually editions/ps2')
    p.add_argument('--cache',type=Path)
    p.add_argument('--jobs',type=int,default=4)
    args=p.parse_args()
    check(args.converter.is_file() and 1<=args.jobs<=16,'converter or jobs')
    check(not args.out.exists(),'destination exists')
    with tempfile.TemporaryDirectory() as tmp:
        ps=args.source
        if ps.is_file():
            image=Disc(ps);ps=Path(tmp)/'disc'
            image.extract(ps)
            image.iso.close()
        check((ps/'models/gta3.img').is_file() and (ps/'data/timecyc.dat').is_file(),'PS2 source')
        cache=args.cache or Path(tmp)/'cache'
        convert_folder(ps,args.pc,cache,args.converter.resolve(),args.jobs,'all')
        assemble(ps,args.pc,cache,args.out,'all')
if __name__=='__main__':run()

