#pragma once

#include <cstdint>
#include <span>

#include "display/display_model.hpp"

namespace remote::zones {
void load(const char* path);
std::span<const display::Zone> zones(int64_t utc_s);
const char* at(double latitude, double longitude);
display::Clock local(const char* zone, int64_t utc_s);
}
