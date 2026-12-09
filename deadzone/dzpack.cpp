#include "dzpack.h"
#include <limits>
namespace dzp {
static void err(std::string* e,const char* s){if(e)*e=s;}
static std::uint64_t rd64(const std::vector<std::uint8_t>& b,std::size_t p){
    std::uint64_t v=0; for(int i=0;i<8;++i)v|=std::uint64_t(b[p+i])<<(8*i); return v;
}
bool decompress(const std::vector<std::uint8_t>& in,std::vector<std::uint8_t>& out,std::string* error){
    out.clear();
    if(in.size()<12||in[0]!='D'||in[1]!='Z'||in[2]!='P'||in[3]!='1'){err(error,"Invalid DZP1 header");return false;}
    auto n64=rd64(in,4);
    if(n64>std::numeric_limits<std::size_t>::max()){err(error,"Resource too large");return false;}
    std::size_t expected=static_cast<std::size_t>(n64),p=12;
    out.reserve(expected);
    while(p<in.size()&&out.size()<expected){
        auto flags=in[p++];
        for(unsigned bit=0;bit<8&&out.size()<expected;++bit){
            if(flags&(1u<<bit)){
                if(p+2>in.size()){err(error,"Truncated reference");out.clear();return false;}
                unsigned token=in[p]|(unsigned(in[p+1])<<8);p+=2;
                std::size_t dist=(token>>4)+1,len=(token&15)+3;
                if(dist>out.size()||len>expected-out.size()){err(error,"Bad reference");out.clear();return false;}
                for(std::size_t i=0;i<len;++i)out.push_back(out[out.size()-dist]);
            }else{
                if(p>=in.size()){err(error,"Truncated literal");out.clear();return false;}
                out.push_back(in[p++]);
            }
        }
    }
    if(out.size()!=expected||p!=in.size()){err(error,"DZP stream mismatch");out.clear();return false;}
    return true;
}
}
