#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// DZMAT3 stores an executable recipe, never a baked image.
// Nodes are evaluated in order into a compact procedural surface.
struct DZMatNode {
    std::string type="noise";
    float amount=0.25f, scale=12.0f;
    std::uint32_t seed=1;
    bool enabled=true;
    float x=0.5f,y=0.5f,w=0.5f,h=0.5f;
    int color[3]={190,190,190};
    std::string text;
};
struct DZMaterial {
    std::string type="concrete";
    int color[3]={101,103,101};
    int noise=55, grime=45, roughness=85, scale=4;
    std::uint32_t seed=7319;
    std::vector<DZMatNode> nodes;
};
inline std::vector<std::string> dzSplit(const std::string& s,char delim) {
    std::vector<std::string> out; std::stringstream ss(s); std::string v;
    while(std::getline(ss,v,delim)) out.push_back(v);
    return out;
}
inline DZMaterial dzLoadMaterial(const char* path) {
    DZMaterial m; std::ifstream f(path); std::string line;
    if(!f) return m;
    std::getline(f,line); const bool v3=line=="DZMAT3",v2=line=="DZMAT2";
    if(!v3&&!v2&&line!="DZMAT1") return m;
    while(std::getline(f,line)) {
        auto p=line.find('='); if(p==std::string::npos) continue;
        std::string k=line.substr(0,p),v=line.substr(p+1);
        try {
            if(k=="type") m.type=v;
            else if(k=="color"&&v.size()==6) for(int i=0;i<3;i++) m.color[i]=std::stoi(v.substr(i*2,2),nullptr,16);
            else if(k=="noise") m.noise=std::stoi(v);
            else if(k=="grime") m.grime=std::stoi(v);
            else if(k=="roughness") m.roughness=std::stoi(v);
            else if(k=="scale") m.scale=std::stoi(v);
            else if(k=="seed") m.seed=static_cast<std::uint32_t>(std::stoul(v));
            else if(k=="node") {
                auto a=dzSplit(v,','); if(a.empty()) continue;
                DZMatNode n; n.type=a[0];
                if(a.size()>1&&!a[1].empty()) n.amount=std::stof(a[1]);
                if(a.size()>2&&!a[2].empty()) n.scale=std::stof(a[2]);
                if(a.size()>3&&!a[3].empty()) n.seed=static_cast<std::uint32_t>(std::stoul(a[3]));
                if(a.size()>4) n.enabled=a[4]!="0";
                if(v3) {
                    if(a.size()>5) n.x=std::stof(a[5]);
                    if(a.size()>6) n.y=std::stof(a[6]);
                    if(a.size()>7) n.w=std::stof(a[7]);
                    if(a.size()>8) n.h=std::stof(a[8]);
                    if(a.size()>9&&a[9].size()==6) for(int i=0;i<3;i++) n.color[i]=std::stoi(a[9].substr(i*2,2),nullptr,16);
                    if(a.size()>10) n.text=a[10];
                }
                m.nodes.push_back(n);
            }
        } catch(...) {}
    }
    m.noise=std::clamp(m.noise,0,100); m.grime=std::clamp(m.grime,0,100);
    m.roughness=std::clamp(m.roughness,0,100); m.scale=std::clamp(m.scale,1,32);
    if(m.nodes.empty()) {
        m.nodes={{"noise",m.noise/100.f,float(m.scale),m.seed,true},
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
inline const std::array<unsigned char,7>& dzGlyph(char c) {
    static const std::array<unsigned char,7> blank{};
    // 5x7 bitmap glyphs; text is rasterized at generation time, not stored as pixels.
    static const std::array<std::array<unsigned char,7>,36> glyphs={{
      {{14,17,19,21,25,17,14}},{{4,12,4,4,4,4,14}},{{14,17,1,2,4,8,31}},{{30,1,1,14,1,1,30}},
      {{2,6,10,18,31,2,2}},{{31,16,16,30,1,1,30}},{{14,16,16,30,17,17,14}},{{31,1,2,4,8,8,8}},
      {{14,17,17,14,17,17,14}},{{14,17,17,15,1,1,14}},
      {{14,17,17,31,17,17,17}},{{30,17,17,30,17,17,30}},{{14,17,16,16,16,17,14}},{{30,17,17,17,17,17,30}},
      {{31,16,16,30,16,16,31}},{{31,16,16,30,16,16,16}},{{14,17,16,23,17,17,15}},{{17,17,17,31,17,17,17}},
      {{14,4,4,4,4,4,14}},{{7,2,2,2,18,18,12}},{{17,18,20,24,20,18,17}},{{16,16,16,16,16,16,31}},
      {{17,27,21,21,17,17,17}},{{17,25,21,19,17,17,17}},{{14,17,17,17,17,17,14}},{{30,17,17,30,16,16,16}},
      {{14,17,17,17,21,18,13}},{{30,17,17,30,20,18,17}},{{15,16,16,14,1,1,30}},{{31,4,4,4,4,4,4}},
      {{17,17,17,17,17,17,14}},{{17,17,17,17,17,10,4}},{{17,17,17,21,21,21,10}},{{17,17,10,4,10,17,17}},
      {{17,17,10,4,4,4,4}},{{31,1,2,4,8,16,31}}
    }};
    if(c>='0'&&c<='9') return glyphs[static_cast<std::size_t>(c-'0')];
    if(c>='A'&&c<='Z') return glyphs[static_cast<std::size_t>(10+c-'A')];
    return blank;
}
struct DZTextureSet {
    int width=256,height=256;
    std::vector<unsigned char> albedo,normal,roughness,ao;
};
inline DZTextureSet dzGenerateMaterial(const DZMaterial& m,int w=256,int h=256) {
    DZTextureSet out; out.width=w; out.height=h;
    const std::size_t count=std::size_t(w)*h;
    out.albedo.resize(count*3); out.normal.resize(count*3); out.roughness.resize(count); out.ao.resize(count);
    std::vector<float> height(count,0.f),dirt(count,0.f);
    std::vector<std::array<float,3>> pigment(count);
    for(std::size_t i=0;i<count;i++) for(int c=0;c<3;c++) pigment[i][c]=float(m.color[c]);
    for(const auto& n:m.nodes) if(n.enabled) {
        const int scale=std::max(1,int(n.scale));
        const int x0=std::clamp(int((n.x-n.w*.5f)*w),0,w),x1=std::clamp(int((n.x+n.w*.5f)*w),0,w);
        const int y0=std::clamp(int((n.y-n.h*.5f)*h),0,h),y1=std::clamp(int((n.y+n.h*.5f)*h),0,h);
        for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
            const std::size_t i=std::size_t(y)*w+x;
            const float u=float(x)/float(w),v=float(y)/float(h);
            const float a=dzNoise(x/scale,y/scale,n.seed),fine=dzNoise(x,y,n.seed+11);
            float mask=0.f,delta=0.f;
            if(n.type=="noise"||n.type=="fbm") delta=(a*.65f+fine*.35f)*n.amount*.35f;
            else if(n.type=="voronoi") delta=(.45f-std::abs(dzNoise(x/scale,y/scale,n.seed+31)))*n.amount*.65f;
            else if(n.type=="grain"||n.type=="aggregate") delta=(fine*.25f+a*.75f)*n.amount*.22f;
            else if(n.type=="dirt"||n.type=="rust") { float q=std::max(0.f,a)*n.amount; dirt[i]=std::max(dirt[i],q); if(n.type=="rust"){pigment[i][0]+=q*48.f;pigment[i][1]-=q*22.f;pigment[i][2]-=q*38.f;} }
            else if(n.type=="scratches") { if(std::abs(dzNoise(x/scale,y/2,n.seed+5))<.10f) delta=-n.amount*.7f; }
            else if(n.type=="cracks") { if(std::abs(dzNoise(x/scale,y/scale,n.seed+71))<.055f) delta=-n.amount*.8f; }
            else if(n.type=="chips") { if(a>.72f) { for(int c=0;c<3;c++) pigment[i][c]=float(n.color[c]); } }
            else if(n.type=="rect"||n.type=="border") {
                bool inside=u>=n.x-n.w*.5f&&u<=n.x+n.w*.5f&&v>=n.y-n.h*.5f&&v<=n.y+n.h*.5f;
                bool edge=inside&&(u<n.x-n.w*.5f+.012f||u>n.x+n.w*.5f-.012f||v<n.y-n.h*.5f+.012f||v>n.y+n.h*.5f-.012f);
                mask=(n.type=="border"?edge:inside)?1.f:0.f;
            } else if(n.type=="circle") {
                float dx=(u-n.x)/std::max(.001f,n.w*.5f),dy=(v-n.y)/std::max(.001f,n.h*.5f);
                float r=std::sqrt(dx*dx+dy*dy); mask=r<=1.f?1.f:0.f;
                if(n.amount<.99f) mask*=r>=std::max(0.f,1.f-n.amount*.12f)?1.f:0.f;
            } else if(n.type=="line") {
                float d=std::abs(v-n.y); mask=(u>=n.x-n.w*.5f&&u<=n.x+n.w*.5f&&d<std::max(.001f,n.h*.5f))?1.f:0.f;
            } else if(n.type=="grid") {
                float gx=std::abs(std::fmod(u*std::max(1.f,n.scale),1.f)-.5f),gy=std::abs(std::fmod(v*std::max(1.f,n.scale),1.f)-.5f);
                mask=(gx<.025f||gy<.025f)?1.f:0.f;
            } else if(n.type=="text") {
                const float cell=std::max(1.f,n.scale);
                int cw=std::max(1,int(n.w*w/(std::max<std::size_t>(1,n.text.size())*6))),ch=std::max(1,int(n.h*h/8.f));
                int tx=int((u-(n.x-n.w*.5f))*w/cw),ty=int((v-(n.y-n.h*.5f))*h/ch);
                if(tx>=0&&ty>=0&&tx<int(n.text.size())*6&&ty<7) {
                    char c=n.text[std::size_t(tx/6)]; if(c>='a'&&c<='z')c=char(c-'a'+'A');
                    const auto& g=dzGlyph(c); int col=tx%6;
                    mask=(col<5&&((g[std::size_t(ty)]>>(4-col))&1u))?1.f:0.f;
                }
                (void)cell;
            }
            if(mask>0.f) for(int c=0;c<3;c++) pigment[i][c]=pigment[i][c]*(1.f-mask*n.amount)+float(n.color[c])*mask*n.amount;
            height[i]+=delta;
        }
    }
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        const std::size_t i=std::size_t(y)*w+x;
        const float hv=height[i]-dirt[i]*.32f;
        for(int c=0;c<3;c++) {
            float value=pigment[i][c]+hv*105.f;
            if(c==0)value+=dirt[i]*24.f; else value-=dirt[i]*(c==1?8.f:19.f);
            out.albedo[i*3+c]=static_cast<unsigned char>(std::clamp(value,0.f,255.f));
        }
        const int xl=(x+w-1)%w,xr=(x+1)%w,yd=(y+h-1)%h,yu=(y+1)%h;
        const float dx=height[std::size_t(y)*w+xr]-height[std::size_t(y)*w+xl];
        const float dy=height[std::size_t(yu)*w+x]-height[std::size_t(yd)*w+x];
        float nx=-dx*2.f,ny=-dy*2.f,nz=1.f; const float inv=1.f/std::sqrt(nx*nx+ny*ny+nz*nz);
        nx*=inv;ny*=inv;nz*=inv;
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
