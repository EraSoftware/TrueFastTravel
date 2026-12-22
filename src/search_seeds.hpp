#pragma once
#include <array>
namespace tft {
struct SearchSeed {float x,y;bool exact=false;float maxAdjustment=0;};
inline constexpr std::array<SearchSeed,6> searchSeeds{{
    {-2432.616084f,-5708.488623f}, // L2936: Parking Lot, Key Lento
    {-1056.712500f,202.562250f}, // L2576: RON Gas Station, Little Cuba, Vice City
    {-6342.607981f,3515.346761f}, // L1541: Arrow Gas Station, I-404, Port Gellhorn
    {-3143.951360f,6979.863900f}, // L4794: Redshaw's Gas Station, Forest Mill Rd, Lummox County
    {-4069.625000f,-2362.625000f,true,8.f}, // User-selected Grassrivers location; anchor with up to 8m outdoor adjustment
    {-2667.237933f,4148.835678f}, // L406: Xero Gas Station, US-35, Ambrosia
}};
}
