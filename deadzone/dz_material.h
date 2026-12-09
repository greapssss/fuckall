#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct DZMatNode {
    std::string type="fbm";
    float amount=0.5f;
    float scale=8.0f;
    std::uint32_t seed=1;
    bool enabled=true;
};
struct DZMaterial {
    std::string type="concrete";
    int color[3]={101,103,101};
    int noise=55, grime=45, roughness=85, scale=4;
    std::uint32_t seed=7319;
    std::vector<DZMatNode> nodes;
};
inline DZMaterial dzLoadMaterial(const char* path) {
    DZMaterial m; std::ifstream f(path); std::string line;
    if(!f) return m;
    std::getline(f,line);
    if(line!="DZMAT1" && line!="DZMAT2") return m;
    const bool v2=line=="DZMAT2";
    while(std::getline(f,line)) {
        auto p=line.find('='); if(p==std::string::npos) continue;
        std::string k=line.substr(0,p),v=line.substr(p+1);
        try {
            if(k=="type") m.type=v;
            else if(k=="color" && v.size()==6) for(int i=0;i<3;i++) m.color[i]=std::stoi(v.substr(i*2,2),nullptr,16);
            else if(k=="noise") m.noise=std::stoi(v);
            else if(k=="grime") m.grime=std::stoi(v);
            else if(k=="roughness") m.roughness=std::stoi(v);
            else if(k=="scale") m.scale=std::stoi(v);
            else if(k=="seed") m.seed=static_cast<std::uint32_t>(std::stoul(v));
            else if(v2 && k=="node") {
                std::stringstream ss(v); std::string type,amount,scale,seed,enabled;
                std::getline(ss,type,','); std::getline(ss,amount,','); std::getline(ss,scale,',');
                std::getline(ss,seed,','); std::getline(ss,enabled,',');
                DZMatNode n; n.type=type;
                if(!amount.empty()) n.amount=std::stof(amount);
                if(!scale.empty()) n.scale=std::stof(scale);
                if(!seed.empty()) n.seed=static_cast<std::uint32_t>(std::stoul(seed));
                n.enabled=enabled!="0"; m.nodes.push_back(n);
            }
        } catch(...) {}
    }
    m.noise=std::clamp(m.noise,0,100); m.grime=std::clamp(m.grime,0,100);
    m.roughness=std::clamp(m.roughness,0,100); m.scale=std::clamp(m.scale,1,32);
    if(m.nodes.empty()) {
        m.nodes={{"fbm",m.noise/100.f,float(m.scale),m.seed,true},
                 {"dirt",m.grime/100.f,18.f,m.seed+83,true}};
        if(m.type=="rust") m.nodes.push_back({"rust",.65f,5.f,m.seed+7,true});
        if(m.type=="floor") m.nodes.push_back({"aggregate",.55f,8.f,m.seed+3,true});
        if(m.type=="paint") m.nodes.push_back({"chips",.55f,2.f,m.seed+9,true});
    }
    return m;
}
inline std::uint32_t dzHash(int x,int y,std::uint32_t seed) {
    std::uint32_t n=std::uint32_t(x)*374761393u+std::uint32_t(y)*668265263u+seed*1442695041u;
    n=(n^(n>>13))*1274126177u; return n^(n>>16);
}
inline float dzNoise(int x,int y,std::uint32_t seed) {
    return float(dzHash(x,y,seed)&65535u)/32767.5f-1.f;
}
struct DZTextureSet {
    int width=256,height=256;
    std::vector<unsigned char> albedo,normal,roughness,ao;
};
inline DZTextureSet dzGenerateMaterial(const DZMaterial& m,int w=256,int h=256) {
    DZTextureSet out; out.width=w; out.height=h;
    const std::size_t count=std::size_t(w)*h;
    out.albedo.resize(count*3); out.normal.resize(count*3); out.roughness.resize(count); out.ao.resize(count);
    std::vector<float> height(count,0.f), dirt(count,0.f);
    for(const auto& node:m.nodes) if(node.enabled) {
        const int scale=std::max(1,int(node.scale));
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            const std::size_t i=std::size_t(y)*w+x;
            const float n=dzNoise(x/scale,y/scale,node.seed);
            const float fine=dzNoise(x,y,node.seed+11);
            const float cellular=std::abs(dzNoise(x/scale,y/scale,node.seed+31));
            float v=0;
            if(node.type=="fbm") v=(n*.65f+fine*.35f)*node.amount*.35f;
            else if(node.type=="voronoi") v=(.45f-cellular)*node.amount*.65f;
            else if(node.type=="scratches") {
                const float line=std::abs(dzNoise(x/scale,y/2,node.seed+5));
                v=(line<.10f?-.9f:0.f)*node.amount;
            } else if(node.type=="cracks") {
                const float line=std::abs(dzNoise(x/scale,y/scale,node.seed+71));
                v=(line<.055f?-.8f:0.f)*node.amount;
            } else if(node.type=="dirt") {
                const float stain=dzNoise(x/scale,y/scale,node.seed+83);
                dirt[i]=std::max(dirt[i],std::max(0.f,stain)*node.amount);
            } else if(node.type=="rust") {
                const float patches=std::max(0.f,dzNoise(x/scale,y/scale,node.seed+7));
                dirt[i]=std::max(dirt[i],patches*node.amount);
            } else if(node.type=="chips") {
                const float chip=dzNoise(x/scale,y/scale,node.seed+9);
                v=chip>0.72f?-node.amount*.8f:0.f;
            } else if(node.type=="aggregate") {
                v=(fine*.25f+n*.75f)*node.amount*.22f;
            } else if(node.type=="height") v=n*node.amount*.5f;
            height[i]+=v;
        }
    }
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        const std::size_t i=std::size_t(y)*w+x;
        float hval=height[i]-dirt[i]*.32f;
        float rgb[3]={float(m.color[0]),float(m.color[1]),float(m.color[2])};
        rgb[0]+=hval*105.f+dirt[i]*24.f;
        rgb[1]+=hval*105.f-dirt[i]*8.f;
        rgb[2]+=hval*105.f-dirt[i]*19.f;
        if(m.type=="rust"){rgb[0]+=dirt[i]*18.f;rgb[1]-=dirt[i]*5.f;rgb[2]-=dirt[i]*14.f;}
        for(int c=0;c<3;c++) out.albedo[i*3+c]=static_cast<unsigned char>(std::clamp(rgb[c],0.f,255.f));
        const int xl=(x+w-1)%w,xr=(x+1)%w,yd=(y+h-1)%h,yu=(y+1)%h;
        const float dx=height[std::size_t(y)*w+xr]-height[std::size_t(y)*w+xl];
        const float dy=height[std::size_t(yu)*w+x]-height[std::size_t(yd)*w+x];
        float nx=-dx*2.f,ny=-dy*2.f,nz=1.f;
        const float inv=1.f/std::sqrt(nx*nx+ny*ny+nz*nz); nx*=inv;ny*=inv;nz*=inv;
        out.normal[i*3]=static_cast<unsigned char>((nx*.5f+.5f)*255.f);
        out.normal[i*3+1]=static_cast<unsigned char>((ny*.5f+.5f)*255.f);
        out.normal[i*3+2]=static_cast<unsigned char>((nz*.5f+.5f)*255.f);
        out.roughness[i]=static_cast<unsigned char>(std::clamp(m.roughness+dirt[i]*25.f,0.f,100.f)*2.55f);
        out.ao[i]=static_cast<unsigned char>(std::clamp(220.f-dirt[i]*75.f,0.f,255.f));
    }
    return out;
}
inline std::vector<unsigned char> dzGenerateTexture(const DZMaterial& m,int w=256,int h=256) {
    return dzGenerateMaterial(m,w,h).albedo;
}
