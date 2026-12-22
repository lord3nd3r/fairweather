#pragma once
#include "level2.h"

namespace radar {
// Platform URL handlers expose only these two operations to the bundled map.
std::string nearestJson(double latitude, double longitude);
std::vector<uint8_t> png(const uint8_t* data, size_t size, const std::string& id, int options);
}
