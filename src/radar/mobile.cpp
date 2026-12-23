#include "mobile.h"
#include <zlib.h>
#include <cstring>
#include <cstdio>

namespace radar {
std::string nearestJson(double lat, double lon) {
    const auto sites=nearby(lat,lon);
    if (sites.empty()) return "null";
    // First three fields retain the original station contract. Include distances
    // so the map can keep its current site near an equidistant boundary.
    auto fields=[](Candidate c) {
        return "\"" + std::string(c.site->id) + "\"," + std::to_string(int(c.site->lat*1e6)) +
               "," + std::to_string(int(c.site->lon*1e6));
    };
    std::string result="["+fields(sites.front())+",[";
    for (const auto& c:sites) {
        if (result.back()==']') result+=",";
        result+="["+fields(c)+","+std::to_string(int(c.km*1000))+"]";
    }
    return result+"]]";
}

using Bytes=std::vector<uint8_t>;
static void number(Bytes& out, uint32_t value) {
    for (int shift:{24,16,8,0}) out.push_back(uint8_t(value>>shift));
}
static void chunk(Bytes& out, const char* name, const Bytes& data) {
    number(out,uint32_t(data.size()));
    const size_t start=out.size();
    out.insert(out.end(),name,name+4);
    out.insert(out.end(),data.begin(),data.end());
    number(out,crc32(0,out.data()+start,uInt(data.size()+4)));
}

// Indexed PNG keeps the mobile WebView bridge independent of platform bitmap layouts.
Bytes png(const uint8_t* data, size_t size, const std::string& id, int options) {
    auto* site=lookup(id);
    if (!site || options<0 || options>31) return {};
    const auto image=render(data,size,*site,Product(options&3),options&4,options&8,options&16);
    if (image.indices.empty()) return {};
    Bytes out={137,80,78,71,13,10,26,10}, header, palette;
    number(header,side); number(header,side);
    header.insert(header.end(),{8,3,0,0,0});
    chunk(out,"IHDR",header);
    for (uint32_t color:image.colors)
        for (int shift:{16,8,0}) palette.push_back(uint8_t(color>>shift));
    chunk(out,"PLTE",palette);
    chunk(out,"tRNS",{0});
    Bytes raw((side+1)*side);
    for (int row=0;row<side;++row)
        std::memcpy(raw.data()+row*(side+1)+1,image.indices.data()+row*side,side);
    uLongf length=compressBound(raw.size());
    Bytes compressed(length);
    if (compress2(compressed.data(),&length,raw.data(),raw.size(),1)!=Z_OK) return {};
    compressed.resize(length);
    chunk(out,"IDAT",compressed);
    chunk(out,"IEND",{});
    return out;
}
}
