from pathlib import Path
import struct,os,shutil
class Disc:
 def __init__(self,path):
  self.iso=open(path,'rb')
  self.size=os.fstat(self.iso.fileno()).st_size
  self.paths={}
  self.dirs=set()
  for i in range(16,65):
   b=self.read(2048*i,2048)
   if b[:7]==b'\1CD001\1':
    self.visit(b[156:190],'',0)
    return
  raise ValueError('Missing ISO 9660 primary volume descriptor')
 def read(self,off,n):
  if off<0 or n<0 or off+n>self.size: raise ValueError('Sector outside the disc image')
  self.iso.seek(off);data=self.iso.read(n)
  if len(data)!=n:raise OSError('Incomplete disc read')
  return data
 def visit(self,rec,name,depth):
  if len(rec)<34: raise ValueError('Invalid ISO record')
  off=struct.unpack_from('<I',rec,2)[0]*2048
  size=struct.unpack_from('<I',rec,10)[0]
  if off+size>self.size: raise ValueError('Truncated ISO file')
  if not (rec[25]&2):
   self.paths[name.lower()]=(off,size)
   return
  if off in self.dirs:return
  if depth>16 or size>16*1024*1024 or len(self.dirs)>10000:raise ValueError('Invalid ISO directory')
  self.dirs.add(off)
  b=self.read(off,size);p=0
  while p<len(b):
   n=b[p]
   if n==0:p=(p//2048+1)*2048;continue
   x=b[p:p+n];p+=n
   if len(x)<34 or len(x)!=n:raise ValueError('Truncated ISO directory')
   nm=x[33:33+x[32]]
   if nm in (b'\0',b'\1'):continue
   nm=nm.decode('ascii').split(';')[0]
   if not nm or nm in ('.','..') or any(c in nm for c in '/\\:'):raise ValueError('Invalid filename in ISO')
   self.visit(x,name+'/'+nm if name else nm,depth+1)
 def extract(self,root):
  for key,(off,n) in self.paths.items():
   if key not in ('data/timecyc.dat','data/timecycp.dat','models/gta3.img','models/gta_int.img','models/player.img','models/cutscene.img','system.cnf') and not (key.startswith('models/') and key.endswith('.txd')):continue
   if n>2147483648:raise ValueError('Invalid file size in ISO')
   dst=Path(root)/key
   dst.parent.mkdir(exist_ok=True,parents=True)
   with dst.open('xb') as f:
    for i in range(0,n,16777216):f.write(self.read(off+i,min(16777216,n-i)))

