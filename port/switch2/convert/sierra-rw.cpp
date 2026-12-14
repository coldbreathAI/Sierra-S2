// SPDX-License-Identifier: GPL-3.0-or-later
// Offline, one-resource RenderWare PS2 -> D3D9 converter for Sierra.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
#endif
#include <rw.h>
#include "rwgta.h"

namespace fs = std::filesystem;
using namespace rw;
using Bytes = std::vector<uint8_t>;
constexpr uint32_t limit = 256u << 20;
static void check(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}

struct View {
    const uint8_t* p;
    size_t n;
    uint32_t word(size_t off=0) const {
        check(off <= n && n-off >= 4, "truncated field");
        return uint32_t(p[off]) | uint32_t(p[off+1])<<8 |
               uint32_t(p[off+2])<<16 | uint32_t(p[off+3])<<24;
    }
    View take(uint32_t tag) {
        check(n >= 12 && word() == tag, "unexpected RW chunk");
        const auto sz=word(4);
        check(sz <= n-12, "truncated RW chunk");
        View body{p+12,sz};
        p += sz+12; n -= sz+12;
        return body;
    }
    void end() const { check(!n, "trailing bytes in RW chunk"); }
};
static View view(const Bytes& b) { return {b.data(),b.size()}; }

struct Memory final : rw::Stream {
    View src{};
    uint32_t pos=0;
    Bytes dst;
    Memory()=default;
    explicit Memory(View in):src(in){}
    uint32 read8(void* buf,uint32 size) override {
        check(src.p && pos<=src.n && size<=src.n-pos, "RW read beyond resource");
        if(size) std::memcpy(buf,src.p+pos,size);
        pos+=size;
        return size;
    }
    uint32 write8(const void* buf,uint32 size) override {
        check(!src.p && size<=limit-pos, "RW write beyond resource limit");
        if(dst.size()<pos+size) dst.resize(pos+size);
        if(size) std::memcpy(dst.data()+pos,buf,size);
        pos+=size;
        return size;
    }
    void seek(int32 offset,int32 whence=1) override {
        int64_t len=src.p?src.n:dst.size();
        int64_t next=(whence==0?0:whence==1?pos:len)+int64_t(offset);
        check(next>=0 && next<=len,"RW seek beyond resource");
        pos=uint32_t(next);
    }
    uint32 tell() override { return pos; }
    // librw checks eof() after a successful header read, even the final
    // empty extension. Reads past the end throw immediately in read8().
    bool eof() override { return false; }
    bool done() const { return src.p && pos==src.n; }
    uint32 begin(uint32 tag) {
        auto off=pos;
        writeU32(tag); writeU32(0); writeU32(0x1803ffff);
        return off;
    }
    void closeChunk(uint32 off) {
        auto len=pos-off-12;
        for(int i=0;i<4;i++) dst[off+4+i]=uint8_t(len>>(8*i));
    }
};

static int inspectTXD(View root) {
    auto info=root.take(1);
    check(info.n==4 && ((info.word()>>16)==6 || (info.word()>>16)==0), "expected PS2 texture dictionary");
    int count=info.word()&65535;
    check(count<=4096,"texture count exceeds limit");
    size_t pixels=0;
    for(int i=0;i<count;++i) {
        auto tex=root.take(0x15);
        auto h=tex.take(1);
        check(h.n==8 && h.word()==0x00325350,"expected PS2 native texture");
        for(int j=0;j<2;++j) {
            auto s=tex.take(2);
            check(s.n<=32 && s.n && std::memchr(s.p,0,s.n),"invalid PS2 texture name");
        }
        auto img=tex.take(1), meta=img.take(1), bits=img.take(1);
        check(meta.n==64,"invalid raster descriptor");
        uint32 w=meta.word(),hgt=meta.word(4),d=meta.word(8);
        check(w && hgt && w<=1024 && hgt<=1024 && !(w&(w-1)) && !(hgt&(hgt-1)),"invalid dimensions");
        check(d==4 || d==8 || d==32,"unsupported texture depth");
        check(meta.word(48)<=bits.n && meta.word(52)==bits.n-meta.word(48) &&
              meta.word(48)>=(w*hgt*d+7)/8,"invalid raster size");
        pixels+=w*hgt;
        check(pixels<=limit/6,"texture output exceeds limit");
        img.end(); tex.take(3); tex.end();
    }
    root.take(3); root.end();
    return count;
}

// Rebuild mip levels in premultiplied space to avoid fringes on transparent sprites.
static Bytes smaller(const Bytes& src,int w,int h) {
    const int dx=w>1?2:1,dy=h>1?2:1;
    Bytes result(size_t(w/dx)*(h/dy)*4);
    size_t k=0;
    for(int y=0;y<h;y+=dy) for(int x=0;x<w;x+=dx) {
        int a=0,c[3]={};
        for(int u=0;u<dy;++u) for(int v=0;v<dx;++v) {
            auto pixel=&src[((y+u)*w+x+v)*4];
            a+=pixel[3];
            for(int j=0;j<3;++j) c[j]+=pixel[j]*pixel[3];
        }
        for(int j=0;j<3;++j) result[k++]=uint8_t(a?(c[j]+a/2)/a:0);
        result[k++]=uint8_t((a+dx*dy/2)/(dx*dy));
    }
    return result;
}

static void exportTexture(Texture* t,Memory& out,bool mip) {
    auto r=t->raster;
    check(r && r->platform==PLATFORM_PS2,"non-PS2 raster");
    Image* image=r->toImage();
    check(image && image->pixels,"failed to unpack PS2 pixels");
    image->convertTo32();
    int w=image->width,h=image->height;
    check(image->depth==32 && w==r->width && h==r->height && image->stride>=w*4,"bad PS2 pixel layout");
    Bytes bgra(size_t(w)*h*4);
    bool alpha=false;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        auto src=image->pixels+y*image->stride+x*4;
        auto dst=bgra.data()+(y*w+x)*4;
        dst[0]=src[2]; dst[1]=src[1]; dst[2]=src[0]; dst[3]=src[3];
        alpha|=src[3]!=255;
    }
    image->destroy();
    int levels=1;
    if(mip || int(t->getFilter())>2)
        for(int dim=std::max(w,h);dim>1;dim/=2) ++levels;
    auto chunk=out.begin(0x15), data=out.begin(1);
    out.writeU32(9); out.writeU32(t->filterAddressing);
    for(const char* field : {t->name,t->mask}) {
        char label[32]{};
        std::memcpy(label,field,std::min<size_t>(31,std::strlen(field)));
        out.write8(label,32);
    }
    out.writeU32(0x500 | (levels>1?0x8000:0)); out.writeU32(21);
    out.writeU16(w); out.writeU16(h);
    out.writeU8(32); out.writeU8(levels); out.writeU8(4); out.writeU8(alpha?1:0);
    for(int i=0;i<levels;++i) {
        out.writeU32(bgra.size()); out.write8(bgra.data(),bgra.size());
        if(i+1<levels) {
            bgra=smaller(bgra,w,h);
            w=std::max(1,w/2); h=std::max(1,h/2);
        }
    }
    out.closeChunk(data); out.begin(3); out.closeChunk(chunk);
}

static void txd(View body,Memory& out) {
    int count=inspectTXD(body);
    auto root=out.begin(0x16), info=out.begin(1);
    out.writeU16(count); out.writeU16(2); out.closeChunk(info);
    body.take(1);
    for(int i=0;i<count;++i) {
        auto parts=body.take(0x15);
        auto h=parts.take(1),name=parts.take(2),mask=parts.take(2);
        auto img=parts.take(1),meta=img.take(1),bits=img.take(1);
        unsigned w=meta.word(),height=meta.word(4),depth=meta.word(8);
        unsigned fmt=meta.word(12)&65535,psize=meta.word(48),csize=meta.word(52);
        check((meta.word(12)>>16)==2 &&
              ((depth==4 && (fmt==0x4504 || fmt==0xd504 || fmt==0x4104)) ||
               (depth==8 && (fmt==0x2504 || fmt==0xb504)) ||
               (depth==32 && (fmt==0x504 || fmt==0x9504))),"unsupported PS2 raster format");
        // Decode the base GIF transfer, not PS2 GPU addresses or DMA chains.
        // Old exporters may assign the palette a different GS location.
        unsigned base=(bits.word(64)&32767)*16;
        check(psize>=80 && base<=psize-80 && base>=w*height*depth/8,
              "bad PS2 pixel transfer");
        unsigned colors=depth==4?16:depth==8?256:0;
        bool shortCLUT=fmt==0x4104;
        check(csize==(colors==0?0:shortCLUT?128:colors==16?176:1104),"bad PS2 palette size");
        auto r=Raster::create(w,height,depth,shortCLUT?0x4504:(fmt&~0x8000),PLATFORM_PS2);
        check(r && r->pixels,"PS2 raster allocation failed");
        auto ext=GETPS2RASTEREXT(r);
        check((ext->flags&ps2::Ps2Raster::NEWSTYLE) && ext->pixelSize==base+80,
              "bad PS2 base level size");
        std::memcpy(r->pixels,bits.p+80,base);
        if(colors) {
            check(r->palette && ext->paletteSize>=80+colors*4,"bad PS2 palette allocation");
            auto clut=bits.p+psize+80;
            if(shortCLUT) {
                for(unsigned j=0;j<colors;++j) {
                    unsigned c=clut[2*j]+256u*clut[2*j+1];
                    for(int k=0;k<3;++k) r->palette[4*j+k]=uint8_t(((c>>(5*k))&31)*255/31);
                    r->palette[4*j+3]=(c&0x8000)?128:0;
                }
            } else std::memcpy(r->palette,clut,colors*4);
        }
        // Saturate alpha above the GS opaque value before librw expands it.
        auto rgba=colors?r->palette:r->pixels;
        for(unsigned j=0;j<(colors?colors:w*height);++j)
            if(rgba[4*j+3]>128) rgba[4*j+3]=128;
        auto t=Texture::create(r);
        check(t,"PS2 texture allocation failed");
        std::memcpy(t->name,name.p,name.n);
        std::memcpy(t->mask,mask.p,mask.n);
        t->filterAddressing=h.word(4);
        exportTexture(t,out,(fmt&0x8000)!=0);
        t->destroy();
    }
    out.begin(3); out.closeChunk(root);
    int seen=count;
    rw::platform=PLATFORM_D3D9;
    Memory in2(view(out.dst).take(0x16));
    auto pc=TexDictionary::streamRead(&in2);
    check(pc && in2.done(),"D3D9 dictionary readback failed");
    FORLIST(link,pc->textures) {
        auto r=Texture::fromDict(link)->raster;
        check(r && r->platform==PLATFORM_D3D9 && r->depth==32,"D3D9 raster readback failed");
        --seen;
    }
    check(!seen,"D3D9 texture count mismatch");
    pc->destroy();
}

// A PS2 mesh count and each inline packet must describe the exact 0x510
// payload. The SA serializer overstates only its inner tag by 436 B/mesh.
static void inspectNative(View blob,View mesh,uint32_t materials) {
    auto count=mesh.word(4);
    check(count && count<=65535 && mesh.n==12+8*count,"invalid PS2 mesh list");
    auto inner=blob.word(4);
    check(inner==blob.n-12 || inner==blob.n-12+436*count,"bad PS2 native header");
    size_t off=16, indices=0;
    for(uint32_t i=0;i<count;++i) {
        uint32_t size=blob.word(off);
        check(blob.word(off+4)<=1 && size>=16 && size<=blob.n-off-8,"invalid mesh packet");
        off+=8+size;
        auto n=mesh.word(12+8*i);
        check(n && n<=1000000 && mesh.word(16+8*i)<materials,"invalid PS2 mesh");
        indices+=n;
    }
    check(off==blob.n && indices==mesh.word(8) && indices<=1000000,"invalid total mesh size");
}

static unsigned inspectDFF(View body,bool requirePC) {
    auto info=body.take(1);
    check(info.n==12 && info.word()<=16384, "invalid clump count");
    auto frames=body.take(0xe);
    auto fl=frames.take(1);
    check(fl.word() && fl.word()<=65535 && fl.n==4+56*fl.word(),"invalid frame list");
    for(uint32_t i=0;i<fl.word();++i) {
        auto parent=fl.word(4+56*i+48);
        check(i?parent<i:parent==0xffffffffu,"invalid frame hierarchy");
    }
    auto list=body.take(0x1a);
    auto count=list.take(1).word();
    check(count<=16384,"invalid geometry count");
    unsigned natives=0;
    for(uint32_t i=0;i<count;++i) {
        auto geom=list.take(0xf), meta=geom.take(1);
        bool native=(meta.word()&Geometry::NATIVE)!=0;
        check(meta.word(4)<=1000000 && meta.word(8)<=65535 && meta.word(12)==1 &&
              ((meta.word()>>16)&255)<=8,"invalid geometry size");
        auto materials=geom.take(8).take(1);
        check(materials.word()<=65535 && materials.n==4+4*materials.word(),"invalid material table");
        if(native) check(meta.n==40 && !meta.word(32) && !meta.word(36),"invalid native vertex layout");
        View meshes{};
        auto ext=geom.take(3);
        geom.end();
        bool found=false;
        while(ext.n) {
            auto tag=ext.word();
            auto plugin=ext.take(tag);
            if(tag==0x50e) meshes=plugin;
            if(tag==0x510) {
                // In the PS2 exporter the inner size can include extra padding.
                check(!requirePC && !found && plugin.word()==1 && plugin.word(12)==4,
                      "expected PS2 native geometry");
                inspectNative(plugin,meshes,materials.word());
                found=true;
            }
        }
        check(found==native,"geometry platform flag mismatch");
        natives+=native;
    }
    list.end();
    for(unsigned i=0;i<info.word();++i) {
        auto atom=body.take(0x14);
        auto data=atom.take(1);
        check(data.n==16 && data.word()<fl.word() && data.word(4)<count,"invalid atomic reference");
    }
    check(info.word(4)<=65535 && info.word(8)==0,"unsupported scene data");
    for(unsigned i=0;i<info.word(4);++i) {
        check(body.take(1).word()<fl.word(),"invalid light reference");
        body.take(0x12);
    }
    body.take(3); body.end();
    return natives;
}

static void checkClump(Clump* c) {
    FORLIST(link,c->atomics) {
        auto g=Atomic::fromClump(link)->geometry;
        check(g && !(g->flags&Geometry::NATIVE) && !g->instData &&
              g->numVertices>=0 && g->numVertices<=65535 && g->numTriangles>=0 &&
              g->numMorphTargets==1 && g->morphTargets,"invalid converted geometry");
        auto vertices=g->morphTargets[0].vertices;
        check((!g->numVertices || vertices) && (!g->numTriangles || g->triangles),"missing geometry data");
        for(int i=0;i<g->numVertices;++i) {
            auto v=vertices[i];
            check(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z),"invalid vertex");
            for(int j=0;j<g->numTexCoordSets;++j) {
                auto uv=g->texCoords[j][i];
                check(std::isfinite(uv.u) && std::isfinite(uv.v),"invalid UV coordinates");
            }
        }
        for(int i=0;i<g->numTriangles;++i) {
            auto& tri=g->triangles[i];
            check(tri.matId<g->matList.numMaterials,"invalid material");
            for(auto index:tri.v) check(index<g->numVertices,"invalid triangle index");
        }
    }
}

// Some PS2 float pipelines leave non-finite UVs on individual vertices.
// Use the texture origin for those vertices only. Never change positions.
static unsigned repairUV(Geometry* g) {
    unsigned repairs=0;
    for(int j=0;j<g->numTexCoordSets;++j) {
        check(g->texCoords[j] || !g->numVertices,"missing UV data");
        for(int i=0;i<g->numVertices;++i) {
            auto& uv=g->texCoords[j][i];
            if(!std::isfinite(uv.u) || !std::isfinite(uv.v)) {
                uv={0,0};
                ++repairs;
            }
        }
    }
    return repairs;
}

static void pcPipe(Atomic* a) {
    if(a->pipeline && a->pipeline->pluginID==ID_PDS) {
        auto id=a->pipeline->pluginData;
        a->pipeline=nullptr;
        switch(id) {
        case gta::PDS_PS2_CustomBuilding_AtmPipeID:
        case gta::PDS_PS2_CustomBuildingEnvMap_AtmPipeID:
        case gta::PDS_PS2_CustomBuildingUVA_AtmPipeID:
            gta::setPipelineID(a,gta::RSPIPE_PC_CustomBuilding_PipeID); break;
        case gta::PDS_PS2_CustomBuildingDN_AtmPipeID:
        case gta::PDS_PS2_CustomBuildingDNEnvMap_AtmPipeID:
        case gta::PDS_PS2_CustomBuildingDNUVA_AtmPipeID:
            gta::setPipelineID(a,gta::RSPIPE_PC_CustomBuildingDN_PipeID); break;
        case gta::PDS_PS2_CustomCar_AtmPipeID:
        case gta::PDS_PS2_CustomCarEnvMap_AtmPipeID:
            gta::setPipelineID(a,gta::RSPIPE_PC_CustomCarEnvMap_PipeID); break;
        case 0x1100d: case 0x1100e: // RW MatFX UV1/UV2
            a->pipeline=matFXGlobals.pipelines[PLATFORM_D3D9]; break;
        case 0x11002: // RW skin
        case gta::PDS_PS2_CustomSkinPed_AtmPipeID:
            a->pipeline=skinGlobals.pipelines[PLATFORM_D3D9]; break;
        default: check(false,"unrecognized PS2 pipeline");
        }
    }
    auto& mats=a->geometry->matList;
    for(int i=0;i<mats.numMaterials;++i) {
        auto m=mats.materials[i];
        if(m->pipeline && m->pipeline->pluginID==ID_PDS) m->pipeline=nullptr;
    }
}

static void dff(View& file,Memory& out) {
    if(file.word()==0x2b) {
        Memory uv(file.take(0x2b));
        currentUVAnimDictionary=UVAnimDictionary::streamRead(&uv);
        check(currentUVAnimDictionary && uv.done(),"invalid UV dictionary");
        check(currentUVAnimDictionary->streamWrite(&out),"could not write UV dictionary");
    }
    do {
        rw::platform=PLATFORM_PS2;
        auto body=file.take(0x10);
        auto natives=inspectDFF(body,false);
        bool generic=!natives;
        Memory src(body);
        auto c=Clump::streamRead(&src);
        check(c && src.done(),"invalid PS2 clump");
        FORLIST(link,c->atomics)
            gta::attachCustomPipelines(Atomic::fromClump(link));
        switchPipes(c,PLATFORM_PS2);
        FORLIST(link,c->atomics) {
            Atomic* a=Atomic::fromClump(link);
            Geometry* g=a->geometry;
            if(g->flags&Geometry::NATIVE) {
                check(g->instData && g->instData->platform==PLATFORM_PS2,"non-PS2 geometry");
                a->uninstance();
                ps2::unconvertADC(g);
                if(unsigned count=repairUV(g))
                    std::fprintf(stderr,"sierra-rw: reset %u non-finite UV pair(s) to zero\n",count);
                --natives;
            }
        }
        check(!natives,"unreferenced native geometry");
        FORLIST(link,c->atomics)
            pcPipe(Atomic::fromClump(link));
        rw::platform=PLATFORM_D3D9;
        switchPipes(c,PLATFORM_D3D9);
        checkClump(c);
        auto pos=out.tell();
        if(generic)
            out.write8(body.p-12,body.n+12);
        else
            check(c->streamWrite(&out),"could not write PC clump");
        c->destroy();
        View result{out.dst.data()+pos,out.dst.size()-pos};
        auto exported=result.take(0x10);
        result.end();
        inspectDFF(exported,true);
        Memory verify(exported);
        auto reread=Clump::streamRead(&verify);
        check(reread && verify.done(),"PC clump readback failed");
        checkClump(reread);
        reread->destroy();
    } while(file.n>=12 && file.word()==0x10);
    if(currentUVAnimDictionary) currentUVAnimDictionary->destroy();
}

// A material can omit UV2 even when another mesh in the same geometry
// supplies it. Zero unwritten attributes and padding for reproducible DFFs.
struct alignas(16) Block { size_t bytes; };
static void* allocate(size_t n,uint32) {
    check(n<=limit,"RW allocation exceeds limit");
    if(!n) return nullptr;
    auto b=static_cast<Block*>(std::calloc(1,sizeof(Block)+n));
    check(b,"RW allocation failed");
    b->bytes=n;
    return b+1;
}
static void release(void* p) {
    if(p) std::free(static_cast<Block*>(p)-1);
}
static void* resizeBlock(void* p,size_t n,uint32 hint) {
    auto next=allocate(n,hint);
    if(p && next) std::memcpy(next,p,std::min(n,(static_cast<Block*>(p)-1)->bytes));
    release(p);
    return next;
}

static void initialize() {
    MemoryFunctions mem{allocate,resizeBlock,release,nullptr,nullptr};
    rw::version=0x36003;
    rw::build=0xffff;
    rw::platform=PLATFORM_PS2;
    check(Engine::init(&mem),"RW initialization failed");
    gta::attachPlugins();
    check(Engine::open(nil) && Engine::start(),"RW startup failed");
    Texture::setCreateDummies(true);
    Texture::setLoadTextures(false);
    currentUVAnimDictionary=nullptr;
}

static Bytes convert(const Bytes& data,bool texture) {
    initialize();
    Memory out;
    auto file=view(data);
    if(texture) txd(file.take(0x16),out);
    else dff(file,out);
    check(!file.n || (file.n<2048 && data.size()%2048==0),"unexpected bytes after asset");
    return std::move(out.dst);
}

static std::string extension(const fs::path& path) {
    auto s=path.extension().string();
    for(auto& c:s) if(c>='A' && c<='Z') c+='a'-'A';
    return s;
}

#ifndef SIERRA_RW_TEST
#ifdef _WIN32
int wmain(int argc,wchar_t** argv)
#else
int main(int argc,char** argv)
#endif
try {
    check(argc==3,"usage: sierra-rw input.{txd,dff} output.{txd,dff}");
    fs::path src=argv[1],dst=argv[2];
    auto ext=extension(src);
    check((ext==".txd" || ext==".dff") && ext==extension(dst),"extension mismatch");
    check(!fs::exists(dst),"output already exists");
    std::ifstream input(src,std::ios::binary|std::ios::ate);
    auto len=input.tellg();
    check(len>=12 && len<=limit,"missing input or invalid input length");
    Bytes data(static_cast<size_t>(len));
    input.seekg(0);
    check(bool(input.read(reinterpret_cast<char*>(data.data()),len)),"failed to read input");
    auto result=convert(data,ext==".txd");
#ifdef _WIN32
    int fd=_wsopen(dst.c_str(),_O_CREAT|_O_EXCL|_O_WRONLY|_O_BINARY,
                   _SH_DENYRW,_S_IREAD|_S_IWRITE);
    check(fd!=-1,"could not create output");
    FILE* fp=_fdopen(fd,"wb");
    if(!fp) {
        _close(fd);
        std::error_code ec;
        fs::remove(dst,ec);
    }
#else
    FILE* fp=std::fopen(dst.c_str(),"wbx");
#endif
    check(fp,"could not create output");
    bool ok=std::fwrite(result.data(),1,result.size(),fp)==result.size();
    if(std::fclose(fp)!=0 || !ok) {
        std::error_code ec;
        fs::remove(dst,ec);
        throw std::runtime_error("could not write output");
    }
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"sierra-rw: %s\n",e.what());
    return 1;
}
#endif

