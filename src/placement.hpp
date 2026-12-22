#pragma once
#include <vise_game.hpp>
#include "regions.hpp"
#include "search_seeds.hpp"
#include <algorithm>

namespace tft {
inline double distance_sq(vise::Vec3 a,vise::Vec3 b) noexcept {
    const double x=static_cast<double>(a.x)-b.x,y=static_cast<double>(a.y)-b.y;
    const double z=static_cast<double>(a.z)-b.z;
    return x*x+y*y+z*z;
}
struct PlacementState {
    std::optional<vise::Vec3> candidate;
};

inline std::optional<vise::Vec3> validate_destination(vise::game::NativeInvoker native,
    vise::Vec3 candidate,const char** reason=nullptr) noexcept {
    auto reject=[&](const char* message)->std::optional<vise::Vec3>{
        if(reason) *reason=message;
        return {};
    };
    if(!vise::game::is_finite(candidate)) return reject("invalid destination");
    const vise::game::World world(native);
    const auto ground=world.get_ground_z_and_normal({candidate.x,candidate.y,candidate.z+3.f});
    if(!ground||!std::isfinite(ground->z)||!vise::game::is_finite(ground->normal)||
        ground->normal.z<0.9f||std::abs(ground->z-candidate.z)>1.25f) return reject("ground missing, steep, or mismatched with navmesh height");
    const vise::Vec3 result{candidate.x,candidate.y,ground->z};
    const vise::Vec3 standing{result.x,result.y,result.z+0.5f};
    const auto interior=native.try_call<int32_t>(vise::natives::INTERIOR::GET_INTERIOR_AT_COORDS,standing);
    const auto outside=native.try_call<bool>(vise::natives::INTERIOR::IS_COLLISION_MARKED_OUTSIDE,standing);
    if(!interior) return reject("interior query unavailable");
    // MLO bounds can include outdoor forecourts. A nonzero interior ID alone
    // does not prove that standing collision is indoors. Require the engine's
    // explicit outside flag, then independently reject roofs and obstructions.
    if(!outside||!*outside) return reject(*interior!=0?"candidate is inside an interior":"candidate collision not marked outside");
    // Distinguish a successful 'no water here' answer from an invocation failure.
    float waterZ=0;
    const auto water=native.try_call<bool>(vise::natives::WATER::GET_WATER_HEIGHT,
        standing,&waterZ);
    if(!water) return reject("water query unavailable");
    if(*water&&(!std::isfinite(waterZ)||result.z<=waterZ+0.5f)) return reject("candidate is in or too near water surface");
    const auto overhead=world.raycast(standing,{result.x,result.y,result.z+5.f},1);
    if(!overhead) return reject("overhead collision query unavailable");
    if(overhead->hit) return reject("overhead roof or obstruction");
    // Clear body space in all four horizontal directions too.
    for(const auto direction:std::array<vise::Vec3,4>{{{.6f,0,0},{-.6f,0,0},{0,.6f,0},{0,-.6f,0}}}){
        const auto clear=world.raycast({result.x,result.y,result.z+1.f},
            {result.x+direction.x,result.y+direction.y,result.z+1.f},1);
        if(!clear||clear->hit) return reject("standing space obstructed or unavailable");
    }
    return result;
}

// Road data is deliberately not consulted in this test release. Keep the
// marker's XY, derive its actual ground height, and retain all physical checks.
inline std::optional<vise::Vec3> ground_destination(vise::game::NativeInvoker native,
    vise::Vec3 marker,const char** reason=nullptr) noexcept {
    if(!vise::game::is_finite(marker)){
        if(reason) *reason="invalid destination";
        return {};
    }
    if(const auto exact=validate_destination(native,marker,reason)) return exact;
    std::optional<vise::Vec3> best;
    double closest=1e30;
    for(const float start:std::array<float,2>{marker.z+3.f,3000.f}){
        float height=start;
        for(unsigned layer=0;layer<16;++layer){
            const auto ground=vise::game::World(native).get_ground_z_and_normal({marker.x,marker.y,height});
            if(!ground||!std::isfinite(ground->z)||ground->z<-1000||ground->z>=height) break;
            const vise::Vec3 candidate{marker.x,marker.y,ground->z};
            const auto safe=validate_destination(native,candidate,reason);
            const double delta=std::abs(static_cast<double>(ground->z)-marker.z);
            if(safe&&delta<closest){best=safe;closest=delta;}
            height=ground->z-.25f;
        }
    }
    return best;
}

inline std::optional<vise::Vec3> resolve_marker(vise::game::NativeInvoker native,
    std::size_t region,unsigned attempt,const char** reason=nullptr,PlacementState* pending=nullptr) noexcept {
    if(region>=regions.size()) return {};
    constexpr std::array<std::array<float,2>,9> offsets{{
        {0,0},{4,0},{-4,0},{0,4},{0,-4},{8,8},{-8,8},{8,-8},{-8,-8}}};
    const auto hint=searchSeeds[region];
    auto offset=offsets[attempt%offsets.size()];
    if(hint.exact){
        offset={0,0};
        if(hint.maxAdjustment>0&&attempt>0){
            const unsigned sample=(attempt-1)%64;
            const float radius=hint.maxAdjustment*static_cast<float>(sample/16+1)/4.f;
            const float angle=static_cast<float>(sample%16)*6.28318530718f/16.f;
            offset={radius*std::cos(angle),radius*std::sin(angle)};
        }
    }
    const vise::Vec3 seed{hint.x+offset[0],hint.y+offset[1],50.f};
    native.invoke_void(vise::natives::STREAMING::REQUEST_COLLISION_AT_COORD,seed);
    const auto candidate=pending&&pending->candidate?pending->candidate:std::optional{seed};
    const auto safe=ground_destination(native,*candidate,reason);
    if(!safe){
        if(reason&&(!*reason||std::string_view(*reason).starts_with("ground missing")))
            *reason="ground missing or unavailable; waiting for streaming";
        return {};
    }
    if(region_at(safe->x,safe->y)!=region){if(reason)*reason="candidate outside region";return {};}
    if(pending&&!pending->candidate){
        pending->candidate=safe;
        if(reason) *reason="candidate retained; waiting for collision on next tick";
        return {};
    }
    return safe;
}
}
