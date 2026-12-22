#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace tft {
struct Region { const char* id; const char* name; float x; float y; };
inline constexpr std::array<Region,6> regions{{
    // Sample-extent center estimates: see docs/region-centers.json for provenance.
    {"leonida_keys","Leonida Keys",-3100.f,-6200.f},
    {"vice_city","Vice City",-900.f,200.f},
    {"port_gellhorn","Port Gellhorn",-6600.f,3600.f},
    {"mount_kalaga","Mount Kalaga National Park",-3600.f,6500.f},
    {"grassrivers","Grassrivers",-4500.f,-2700.f},
    {"ambrosia","Ambrosia",-3000.f,4100.f},
}};
inline constexpr std::size_t no_region=regions.size();
// Nearest marker gives the same Voronoi partition as the earlier prototype.
// Bounds come from VISE's bundled Leonida example. Ties use array order.
inline std::size_t region_at(double x,double y) noexcept {
    if(!std::isfinite(x)||!std::isfinite(y)||x < -10156||x > 4712||y < -8574||y > 10742)
        return no_region;
    std::size_t best=no_region;
    double distance=std::numeric_limits<double>::infinity();
    for(std::size_t i=0;i<regions.size();++i){
        const double dx=x-regions[i].x,dy=y-regions[i].y;
        const double d=dx*dx+dy*dy;
        if(d<distance){distance=d;best=i;}
    }
    return best;
}
}
