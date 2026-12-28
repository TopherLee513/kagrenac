#pragma once

#include "sunder/kf_converter.hpp"

#include <string>
#include <vector>

namespace sunder {

bool parse_tes4plus_kf(const std::vector<uint8_t>& data, KFInfo& info, std::string& error);

} // namespace sunder
