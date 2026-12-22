#import "Bridge.h"
#include "mobile.h"

NSData *FWStation(double lat, double lon) {
    const auto result = radar::nearestJson(lat, lon);
    return [NSData dataWithBytes:result.data() length:result.size()];
}

NSData *FWImage(NSData *scan, NSString *site, int options) {
    const auto data = radar::png(static_cast<const uint8_t*>(scan.bytes), scan.length, site.UTF8String, options);
    if (data.empty()) return nil;
    return [NSData dataWithBytes:data.data() length:data.size()];
}
