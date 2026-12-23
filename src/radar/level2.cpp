#include "level2.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <bzlib.h>

namespace radar {
namespace {
constexpr Station stations[] = {
#include "stations.inc"
};
constexpr double rad = 3.141592653589793 / 180;
constexpr double earth = 6371000;
constexpr int bins = 720;
using Byte = uint8_t;
unsigned u16(const Byte* p) { return unsigned(p[0])*256 + p[1]; }
uint32_t u32(const Byte* p) { return (u16(p)<<16) | u16(p+2); }
float real(const Byte* p) {
    const auto bits = u32(p);
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}

struct Ray {
    int start = 0, step = 0;
    std::vector<float> values;
    float at(double distance) const {
        if (!step) return NAN;
        int i = int(std::floor((distance-start)/step + 0.5));
        return i >= 0 && size_t(i) < values.size() ? values[i] : NAN;
    }
};

struct Sweep {
    Ray rays[bins];
    int elevation = 0, count = 0;
    // Archive II message 31. Block pointers are relative to the radial header.
    void read(const Byte* p, size_t len, Product product) {
        if (len < 32 || !p[22] || (elevation && p[22] != elevation)) return;
        const double az = real(p+12);
        const unsigned blocks = u16(p+30);
        if (!(az >= 0 && az <= 360) || blocks > 10 || len < 32 + blocks*4) return;
        const char* names[] = {"DREF","DVEL","DRHO","DZDR"};
        for (unsigned i=0; i<blocks; ++i) {
            const size_t off = u32(p+32+i*4);
            if (off > len-28 || std::memcmp(p+off, names[product], 4)) continue;
            const Byte* b = p+off;
            const unsigned n = u16(b+8), bits = b[19];
            const float scale = real(b+20), offset = real(b+24);
            if (!n || n > 2048 || (bits!=8 && bits!=16) || !u16(b+12) ||
                n*(bits/8) > len-off-28 || !(scale>0 && scale<=10000) || !std::isfinite(offset)) return;
            elevation = p[22];
            Ray ray;
            ray.start = int16_t(u16(b+10));
            ray.step = u16(b+12);
            ray.values.reserve(n);
            for (unsigned j=0; j<n; ++j) {
                unsigned raw = bits==8 ? b[28+j] : u16(b+28+2*j);
                ray.values.push_back(raw<2 ? NAN : (raw-offset)/scale);
            }
            const int bin = int(az*2)%bins;
            if (rays[bin].values.empty()) ++count;
            rays[bin] = std::move(ray);
            if (p[20]==2) rays[bin^1] = rays[bin]; // one-degree azimuth spacing
            return;
        }
    }

    bool decode(const Byte* data, size_t size, const Station& site, Product product) {
        if (size<28 || size>32*1024*1024 || std::memcmp(data,"AR2V",4) ||
            std::memcmp(data+20,site.id,4)) return false;
        std::vector<char> unpacked(4*1024*1024);
        size_t total = 0;
        for (size_t i=24; i+4<=size && total<96*1024*1024;) {
            uint32_t length = u32(data+i);
            if (length & 0x80000000u) length = 0u-length;
            i+=4;
            if (!length || length>size-i) return false;
            unsigned out = unsigned(unpacked.size());
            if (BZ2_bzBuffToBuffDecompress(unpacked.data(), &out,
                const_cast<char*>(reinterpret_cast<const char*>(data+i)), length, 0, 0)!=BZ_OK) return false;
            i+=length;
            total+=out;
            const auto* chunk = reinterpret_cast<const Byte*>(unpacked.data());
            for (size_t j=0; j+28<=out;) {
                const auto* msg = chunk+j;
                if (msg[15]!=31) { j+=2432; continue; }
                const size_t bytes = 12+u16(msg+12)*2;
                if (bytes<60 || bytes>out-j) return false;
                const auto* p = msg+28;
                if (std::memcmp(p,site.id,4)) return false;
                if (elevation && p[22]!=elevation) return count>=300;
                read(p,bytes-28,product);
                j+=bytes;
            }
        }
        return count>=300;
    }
};

struct Scale { float low, high; const uint32_t* stops; int n; };
Scale palette(Product product, bool enhanced) {
    static const uint32_t standard[] = {0x8089a8,0x39cafa,0x0877fa,0x0044bc,0x00da52,0x00a439,0x00762e,0xffea00,0xffb800,0xff7800,0xff2828,0xc70000,0x990000,0xff43e1,0xb262ff,0xffffff};
    static const uint32_t vivid[] = {0x354576,0x4585cd,0x56c8ff,0x40eee2,0x16e893,0x07b059,0x609c23,0xf4ed35,0xffbd28,0xff7b25,0xf53022,0xcb0035,0xfc38a0,0xb571ff,0x72e0ff,0xffffff};
    static const uint32_t vel[] = {0x93edff,0x00ee9a,0x009a52,0x545768,0xb42032,0xff5140,0xffdd85};
    static const uint32_t rho[] = {0x445ac5,0x25bcee,0x1bb67a,0xe1de35,0xff822c,0xf02d4c,0xf3adff};
    static const uint32_t zdr[] = {0x7548cf,0x288ada,0x9ba4ad,0x1db986,0xbedd39,0xffb724,0xdf421e};
    if (product==Velocity) return {-30,30,vel,7};
    if (product==Correlation) return {0.70f,1.0f,rho,7};
    if (product==Differential) return {-4,8,zdr,7};
    return {-5,70,enhanced?vivid:standard,16};
}
}

const Station* lookup(const std::string& id) {
    for (auto& s:stations) if (id==s.id) return &s;
    return nullptr;
}
std::vector<Candidate> nearby(double lat, double lon) {
    std::vector<Candidate> result;
    if (!(std::abs(lat)<=90 && std::abs(lon)<=180)) return result;
    const double limit = std::cos(245000/earth);
    for (const auto& s:stations) {
        const double dot = std::sin(lat*rad)*std::sin(s.lat*rad) +
            std::cos(lat*rad)*std::cos(s.lat*rad)*std::cos((lon-s.lon)*rad);
        if (dot>=limit) result.push_back({&s, earth*std::acos(std::min(1.,dot))/1000});
    }
    std::sort(result.begin(),result.end(),[](auto a,auto b){return a.km<b.km;});
    return result;
}
const Station* nearest(double lat, double lon) {
    const auto sites=nearby(lat,lon);
    return sites.empty()?nullptr:sites.front().site;
}
double halfWidth(double lat) { return 256000/earth/std::cos(lat*rad); }

Image render(const Byte* bytes, size_t size, const Station& site,
             Product product, bool enhanced, bool smooth, bool filter) {
    Image result;
    Sweep sweep;
    if (unsigned(product)>3 || !sweep.decode(bytes,size,site,product)) return result;
    const auto scale = palette(product,enhanced);
    // Range kernel in each product's physical units. Never fill missing gates.
    constexpr float edge[] = {8.f, 5.f, 0.04f, 1.f};
    for (int i=1;i<256;++i) {
        double t = (i-1)*(scale.n-1)/254.0;
        int a=int(t), b=std::min(a+1,scale.n-1);
        uint32_t color=0xff000000u;
        for (int shift:{0,8,16}) {
            int v=(scale.stops[a]>>shift)&255, w=(scale.stops[b]>>shift)&255;
            color |= uint32_t(v+(w-v)*(t-a)+0.5)<<shift;
        }
        result.colors[i]=color;
    }
    result.indices.resize(side*side);
    const double phi=site.lat*rad, y0=std::asinh(std::tan(phi));
    const double step=2*halfWidth(site.lat)/side;
    const double sp=std::sin(phi), cp=std::cos(phi);
    double sx[side], cx[side];
    for (int x=0;x<side;++x) {
        const double dx=(x+0.5-side/2)*step;
        sx[x]=std::sin(dx); cx[x]=std::cos(dx);
    }
    for (int y=0;y<side;++y) {
        double lat = std::atan(std::sinh(y0+(side/2-y-0.5)*step));
        double sl=std::sin(lat), cl=std::cos(lat);
        for (int x=0;x<side;++x) {
            // Inverse spherical geodesic from each projected pixel to the antenna.
            double east=cl*sx[x], north=cp*sl-sp*cl*cx[x];
            double r2=east*east+north*north;
            if (r2>0.00165) continue;
            double distance=earth*std::asin(std::sqrt(r2));
            const double azimuth=std::atan2(east,north)*2/rad+bins;
            const int bin=int(azimuth)%bins;
            const auto& ray=sweep.rays[bin];
            float v=ray.at(distance);
            if (!std::isfinite(v) || (product==Reflectivity && v<(filter?10:-5))) continue;
            if (smooth) {
                // Interpolate between actual neighboring polar samples. Reduce
                // the weight near sharp gradients and never cross velocity zero.
                const double dr=(distance-ray.start)/ray.step;
                const double da=azimuth-std::floor(azimuth)-0.5;
                const float fr=float(dr-std::round(dr));
                const int next=(bin+(da<0?bins-1:1))%bins;
                const double adjacent=distance+(fr<0?-ray.step:ray.step);
                float sum=0, weight=0;
                auto add=[&](float other,float spatial) {
                    if (!std::isfinite(other) || (product==Velocity && v*other<0) ||
                        (product==Reflectivity && other<(filter?10:-5))) return;
                    const float delta=std::abs(other-v)/edge[product];
                    if (delta>=1) return;
                    const float w=spatial*(1-delta*delta);
                    sum+=w*other;
                    weight+=w;
                };
                const float a=float(std::abs(da)), r=std::abs(fr);
                add(v,(1-a)*(1-r));
                add(ray.at(adjacent),(1-a)*r);
                add(sweep.rays[next].at(distance),a*(1-r));
                add(sweep.rays[next].at(adjacent),a*r);
                v=sum/weight;
            }
            result.indices[y*side+x]=Byte(1+std::round(254*std::clamp((v-scale.low)/(scale.high-scale.low),0.f,1.f)));
        }
    }
    return result;
}
}
