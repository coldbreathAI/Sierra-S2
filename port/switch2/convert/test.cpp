// SPDX-License-Identifier: GPL-3.0-or-later
// Generate original tiny PS2 resources in the private build directory.
#define SIERRA_RW_TEST
#include "sierra-rw.cpp"

static void save(const char* path,const Bytes& data) {
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),data.size());
    check(bool(out),"fixture write failed");
}

static void triangle() {
    rw::platform=PLATFORM_PS2;
    auto c=Clump::create();
    auto f=Frame::create();
    c->setFrame(f);
    auto a=Atomic::create();
    auto g=Geometry::create(3,1,Geometry::POSITIONS|Geometry::PRELIT|Geometry::TEXTURED);
    auto mat=Material::create();
    g->matList.appendMaterial(mat);
    mat->destroy();
    auto vertices=g->morphTargets[0].vertices;
    vertices[0]={0,0,0}; vertices[1]={1,0,0}; vertices[2]={0,1,0};
    g->triangles[0]={{0,1,2},0};
    for(int i=0;i<3;++i) {
        g->colors[i]={uint8_t(i*32),128,192,255};
        g->texCoords[0][i]={vertices[i].x,vertices[i].y};
    }
    g->calculateBoundingSphere();
    g->buildMeshes();
    a->setFrame(f);
    a->setGeometry(g,0);
    g->destroy();
    c->addAtomic(a);
    a->instance();
    Memory ps;
    check(c->streamWrite(&ps),"native triangle write failed");
    c->destroy();
    auto src=view(ps.dst);
    check(inspectDFF(src.take(0x10),false)==1,"triangle not native");
    save("triangle.dff",ps.dst);
    Memory converted;
    src=view(ps.dst);
    dff(src,converted);
    auto output=view(converted.dst);
    Memory verify(output.take(0x10));
    auto pc=Clump::streamRead(&verify);
    check(pc && pc->countAtomics()==1,"triangle missing");
    FORLIST(link,pc->atomics) {
        auto geom=Atomic::fromClump(link)->geometry;
        check(geom->numTriangles==1 && geom->numVertices==3,"triangle count changed");
        unsigned seen=0;
        for(int i=0;i<3;++i) {
            auto v=geom->morphTargets[0].vertices[i];
            int x=int(v.x),y=int(v.y),code=x+y*2;
            check(v.x==x && v.y==y && v.z==0 && code>=0 && code<=2 &&
                  geom->colors[i].red==code*32 &&
                  geom->texCoords[0][i].u==v.x && geom->texCoords[0][i].v==v.y,
                  "position, color or UV changed");
            seen|=1u<<code;
        }
        check(seen==7,"missing triangle vertex");
        auto uv=geom->texCoords[0];
        auto keep=uv[0];
        uv[1].v=std::nanf("");
        check(repairUV(geom)==1 && uv[1].u==0 && uv[1].v==0 &&
              uv[0].u==keep.u && uv[0].v==keep.v,"UV repair regression");
    }
    pc->destroy();
}

static void pixels() {
    rw::platform=PLATFORM_PS2;
    auto dict=TexDictionary::create();
    for(int depth:{4,8,32}) {
        auto image=Image::create(32,16,depth);
        image->allocate();
        if(depth<32) {
            for(int i=0;i<(1<<depth);++i) {
                image->palette[i*4]=uint8_t(i);
                image->palette[i*4+1]=80;
                image->palette[i*4+2]=240;
                image->palette[i*4+3]=i%2?255:0;
            }
        }
        for(int y=0;y<16;++y) for(int x=0;x<32;++x) {
            auto p=image->pixels+y*image->stride+x*image->bpp;
            p[0]=uint8_t((y*32+x)&(depth==4?15:255));
            if(depth==32) { p[1]=80; p[2]=240; p[3]=p[0]%2?255:0; }
        }
        auto r=Raster::createFromImage(image,PLATFORM_PS2);
        image->destroy();
        check(r,"synthetic PS2 raster failed");
        auto t=Texture::create(r);
        std::snprintf(t->name,32,"pattern%d",depth);
        t->filterAddressing=0x1106;
        dict->add(t);
    }
    Memory ps;
    dict->streamWrite(&ps);
    dict->destroy();
    save("pattern.txd",ps.dst);
    Memory out;
    txd(view(ps.dst).take(0x16),out);
    auto body=view(out.dst).take(0x16);
    check(body.take(1).word()==0x20003,"incorrect D3D9 dictionary header");
    for(int depth:{4,8,32}) {
        auto data=body.take(0x15).take(1);
        check(data.word()==9 && data.word(72)==0x8500 && data.word(76)==21 &&
              data.p[85]==6 && data.word(88)==32*16*4,"bad D3D9 texture header");
        for(int i=0;i<512;++i) {
            auto px=data.p+92+i*4;
            check(px[0]==240 && px[1]==80 && px[2]==(i&(depth==4?15:255)) &&
                  px[3]==(i%2?255:0),"BGRA pixel mismatch");
        }
    }
    auto small=smaller({255,0,0,0, 0,0,255,255},2,1);
    check(small==Bytes({0,0,255,128}),"mip transparency regression");
}

int main() try {
    initialize();
    pixels();
    triangle();
    std::puts("OK: PS2 4, 8, 32 bpp, alpha, mip, triangle, colors, UV");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"test: %s\n",e.what());
    return 1;
}

