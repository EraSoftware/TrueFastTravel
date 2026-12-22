#pragma once
#include <Windows.h>
#include <vise.hpp>
#include <optional>
#include <string_view>

namespace tft {
// Read-only 1.0.2.1 HUD visibility snapshot, matching VISE game_ui.cpp
// pause_visibility_thunk (MIT, pinned SDK revision). No game memory is written.
template<class T> inline bool menu_read(uintptr_t address,T& value) noexcept {
    SIZE_T bytes=0;
    return address&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),
        &value,sizeof(value),&bytes)&&bytes==sizeof(value);
}
inline std::optional<bool> pause_menu_open(vise::Host host) noexcept {
    vise_target_image_info_v1 image{};image.size=sizeof(image);
    if(host.target_image(&image)!=VISE_OK||!image.build.data||
        std::string_view(image.build.data,image.build.len).find("1.0.2.1")==std::string_view::npos||
        image.image_size<0x0999ABE0u) return {};
    uintptr_t manager=0,entries=0;uint16_t count=0;
    if(!menu_read(static_cast<uintptr_t>(image.base_address)+0x0999ABD8u,manager)||!manager||
        !menu_read(manager+0x20u,entries)||!menu_read(manager+0x28u,count)||!entries||count>512) return {};
    bool found=false;
    for(uint16_t i=0;i<count;++i){
        const auto entry=entries+static_cast<uintptr_t>(i)*16;
        uint32_t hash=0;if(!menu_read(entry,hash)) return {};
        if(hash!=0x01C46AD2u&&hash!=0x8646B488u) continue;
        found=true;
        uintptr_t component=0;uint32_t visibility=0;uint16_t hidden=0;uint8_t state=0;
        if(!menu_read(entry+8,component)||!component||!menu_read(component+0x34,visibility)||
            !menu_read(component+0x38,hidden)||!menu_read(component+0x3A,state)) return {};
        if(state==2&&hidden==0&&((visibility&2)!=0||(visibility&1)==0)) return true;
    }
    return found?std::optional<bool>{false}:std::nullopt;
}
}
