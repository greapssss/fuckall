#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
class DZResourceStore {
public:
 using Bytes=std::vector<std::uint8_t>;
 using Resource=std::shared_ptr<const Bytes>;
 Resource loadPacked(const std::string& path,std::string* error=nullptr);
private:
 std::unordered_map<std::string,Resource> cache_;
};
