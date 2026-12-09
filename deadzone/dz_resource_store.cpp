#include "dz_resource_store.h"
#include "dzpack.h"
#include <fstream>
#include <iterator>
DZResourceStore::Resource DZResourceStore::loadPacked(const std::string& path,std::string* error){
 auto it=cache_.find(path); if(it!=cache_.end())return it->second;
 std::ifstream f(path,std::ios::binary);
 if(!f){if(error)*error="Cannot open "+path;return {};}
 Bytes packed((std::istreambuf_iterator<char>(f)),{ }),decoded;
 if(!dzp::decompress(packed,decoded,error))return {};
 auto r=std::make_shared<const Bytes>(std::move(decoded));cache_[path]=r;return r;
}
