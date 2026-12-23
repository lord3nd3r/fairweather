#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace radar {
struct Station { const char* id; double lat, lon; };
struct Candidate { const Station* site; double km; };
std::vector<Candidate> nearby(double lat, double lon);
const Station* nearest(double lat, double lon);
const Station* lookup(const std::string& id);
enum Product { Reflectivity, Velocity, Correlation, Differential };
constexpr int side = 2048;
// Centered square in EPSG:3857, spanning about 512 km at the station.
double halfWidth(double latitude);
struct Image {
    std::vector<uint8_t> indices;
    uint32_t colors[256]{}; // unpremultiplied ARGB, zero is missing
};
Image render(const uint8_t* bytes, size_t size, const Station& station,
             Product product, bool enhanced, bool smooth, bool filter);
}
