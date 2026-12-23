#pragma once
#include "pause_menu.hpp"
#include "travel.hpp"
#include <mutex>
#include <cstring>

namespace tft {
// Read-only equivalent of the verified 1.0.2.1 waypoint getter path:
// 044BE440 -> 044F6450 -> 00D8A760 -> 022ADAB0 -> coordinate vtable+28.
// Never execute a game getter on the render thread. Only accept the exact
// simple load/store getter shape; unknown/transformed layouts fail closed.
inline std::optional<vise::Vec3> render_waypoint(vise::Host host) noexcept {
    vise_target_image_info_v1 image{};image.size=sizeof(image);
    if(host.target_image(&image)!=VISE_OK||!image.build.data||image.image_size<0x074FC270u||
        std::string_view(image.build.data,image.build.len).find("1.0.2.1")==std::string_view::npos) return {};
    uintptr_t singleton=0,blip=0,coordinate=0,vtable=0,getter=0;
    if(!menu_read(static_cast<uintptr_t>(image.base_address)+0x074FC268u,singleton)||!singleton||
        !menu_read(singleton+8,blip)||!blip||!menu_read(blip+0xB0,coordinate)||!coordinate||
        !menu_read(coordinate,vtable)||!vtable||!menu_read(vtable+0x28,getter)) return {};
    if(getter<image.base_address||getter-image.base_address>=image.image_size) return {};
    std::array<uint8_t,16> code{};if(!menu_read(getter,code)) return {};
    // vmov[au]ps xmm0,[rcx+disp8]; mov rax,rdx;
    // vmov[au]ps [rdx],xmm0; ret
    if(code[0]!=0xC5||code[1]!=0xF8||(code[2]!=0x10&&code[2]!=0x28)||code[3]!=0x41||code[4]>0x70) return {};
    auto storeAt=[&](size_t at){return code[at]==0xC5&&code[at+1]==0xF8&&
        (code[at+2]==0x11||code[at+2]==0x29)&&code[at+3]==0x02;};
    const bool returnsPointer=code[5]==0x48&&code[6]==0x8B&&code[7]==0xC2&&storeAt(8)&&code[12]==0xC3;
    const bool returnsVoid=storeAt(5)&&code[9]==0xC3;
    const bool returnsAfterStore=storeAt(5)&&code[9]==0x48&&code[10]==0x8B&&code[11]==0xC2&&code[12]==0xC3;
    const bool returnsSuccess=code[5]==0xB0&&code[6]==0x01&&storeAt(7)&&code[11]==0xC3;
    if(!returnsPointer&&!returnsVoid&&!returnsAfterStore&&!returnsSuccess) return {};
    vise::Vec3 point{};
    return menu_read(coordinate+code[4],point)&&vise::game::is_finite(point)?std::optional{point}:std::nullopt;
}
struct MapCloseDecision {
    bool observed=false,lastActive=false,pending=false,lastExplicit=false;
    vise::Vec3 last{};
    unsigned pulses=0;
    uint64_t next=0;
    bool update(bool open,std::optional<vise::Vec3> point,bool eligible,uint64_t now,bool explicitRequest=false) noexcept {
        const bool pressed=explicitRequest&&!lastExplicit;lastExplicit=explicitRequest;
        const bool active=point.has_value();
        const double dx=active?static_cast<double>(point->x)-last.x:0;
        const double dy=active?static_cast<double>(point->y)-last.y:0;
        const bool changed=observed&&(active!=lastActive||(active&&dx*dx+dy*dy>.25));
        observed=true;lastActive=active;if(active)last=*point;
        if(!open||(!eligible&&!explicitRequest)){pending=false;pulses=0;return false;}
        if(changed||pressed){pending=true;pulses=0;next=now;}
        if(!pending||pulses>=3||now<next)return false;
        ++pulses;next=now+450;return true;
    }
};
struct MapCloser {
    std::mutex mutex;
    Positions points{};
    std::array<bool,6> eligible{};
    bool busy=false;
    MapCloseDecision decision;
    bool keyHeld=false;
    uint64_t releaseAt=0;
    void publish(const Positions& p,const std::array<int32_t,6>& blips,
        const std::array<bool,6>& unlocked,bool testing,bool active){
        std::lock_guard<std::mutex> lock(mutex);points=p;busy=active;
        for(size_t i=0;i<6;++i)eligible[i]=blips[i]!=0&&(testing||unlocked[i]);
    }
    void frame(vise::Host host,bool explicitRequest=false){
        const auto now=GetTickCount64();
        if(keyHeld&&now>=releaseAt){
            INPUT input{};input.type=INPUT_KEYBOARD;input.ki.wVk=VK_ESCAPE;input.ki.dwFlags=KEYEVENTF_KEYUP;
            SendInput(1,&input,sizeof(input));keyHeld=false;
        }
        const auto menu=pause_menu_open(host);
        const auto point=render_waypoint(host);
        bool match=false;
        {std::lock_guard<std::mutex> lock(mutex);
            if(!busy&&point)for(size_t i=0;i<6;++i)if(eligible[i]&&points[i]){
                const double dx=static_cast<double>(point->x)-points[i]->x,dy=static_cast<double>(point->y)-points[i]->y;
                if(dx*dx+dy*dy<=64){match=true;break;}
            }
        }
        if(!decision.update(menu&&*menu,point,match,now,explicitRequest)||keyHeld)return;
        DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        if(pid!=GetCurrentProcessId()||(GetAsyncKeyState(VK_ESCAPE)&0x8000))return;
        INPUT input{};input.type=INPUT_KEYBOARD;input.ki.wVk=VK_ESCAPE;
        if(SendInput(1,&input,sizeof(input))==1){
            keyHeld=true;releaseAt=now+70;
            host.log(VISE_LOG_INFO,"TrueFastTravel render watcher: selected travel waypoint; sending map Back");
        }
    }
    void stop(){if(keyHeld){INPUT input{};input.type=INPUT_KEYBOARD;input.ki.wVk=VK_ESCAPE;input.ki.dwFlags=KEYEVENTF_KEYUP;SendInput(1,&input,sizeof(input));keyHeld=false;}}
};
}
