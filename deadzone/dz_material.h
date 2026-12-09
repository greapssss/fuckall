#pragma once
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

struct DZMaterial {
    std::string type="concrete";
    int color[3]={101,103,101};
    int noise=55, grime=45, roughness=85, scale=4;
    std::uint32_t seed=7319;
};
inline DZMaterial dzLoadMaterial(const char* path) {
    DZMaterial m; std::ifstream f(path); std::string line;
    if(!f) return m;
    std::getline(f,line); if(line!="DZMAT1") return m;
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
        } catch(...) {}
    }
    m.noise=std::clamp(m.noise,0,100); m.grime=std::clamp(m.grime,0,100);
    m.roughness=std::clamp(m.roughness,0,100); m.scale=std::clamp(m.scale,1,32);
    return m;
}
inline std::uint32_t dzHash(int x,int y,std::uint32_t seed) {
    std::uint32_t n=std::uint32_t(x)*374761393u+std::uint32_t(y)*668265263u+seed*1442695041u;
    n=(n^(n>>13))*1274126177u; return n^(n>>16);
}
inline std::vector<unsigned char> dzGenerateTexture(const DZMaterial& m,int w=256,int h=256) {
    std::vector<unsigned char> out(std::size_t(w)*h*3);
    const float noise=m.noise/100.f, grime=m.grime/100.f;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        float n=float(dzHash(x,y,m.seed)&65535u)/65535.f-.5f;
        float c=float(dzHash(x/m.scale,y/m.scale,m.seed+19)&65535u)/65535.f-.5f;
        float stain=float(dzHash(x/19,y/17,m.seed+83)&65535u)/65535.f;
        float v=n*noise*105.f+c*noise*85.f-(stain>1.f-grime*.34f?grime*75.f:0.f);
        if(m.type=="rust") v+=(dzHash(x/4,y/4,m.seed+7)%100>72?grime*42.f:-grime*12.f);
        if(m.type=="floor") v+=(dzHash(x/8,y/8,m.seed+3)%100>86?18.f:-12.f);
        if(m.type=="paint" && dzHash(x/2,y/2,m.seed+9)%100>88) v-=grime*95.f;
        float rgb[3]={float(m.color[0])+v,float(m.color[1])+v,float(m.color[2])+v};
        if(m.type=="rust"){rgb[0]+=grime*25.f;rgb[1]-=grime*9.f;rgb[2]-=grime*20.f;}
        if(m.type=="floor"){rgb[0]-=8;rgb[1]-=5;rgb[2]-=3;}
        if(m.type=="paint"){rgb[0]+=4;rgb[1]+=3;rgb[2]+=2;}
        float factor=1.f-m.roughness*.0008f;
        std::size_t i=(std::size_t(y)*w+x)*3;
        for(int k=0;k<3;k++) out[i+k]=static_cast<unsigned char>(std::clamp(rgb[k]*factor,0.f,255.f));
    }
    return out;
}
