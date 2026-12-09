#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace dzp {
bool decompress(const std::vector<std::uint8_t>& in,
                std::vector<std::uint8_t>& out, std::string* error=nullptr);
}
