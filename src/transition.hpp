#pragma once
#include <vise_game.hpp>
#include <vise_game_ui.hpp>
#include <atomic>
#include "artwork.hpp"
#include "confirmation.hpp"
#include <random>
#include <numeric>

namespace tft {
struct Transition {
    std::atomic<bool> available{false},visible{false},presented{false};
    Artwork* artwork=nullptr;
    Confirmation confirmation;
    uint32_t canvas=0,canvasRight=0; // Render-thread only.
    std::atomic<int> canvasState{0}; // 0 waiting, 1 uploaded, -1 failed.
    std::atomic<int> selected{-1};
    std::vector<int> order;
    size_t next=0;
    int previous=-1;
    std::mt19937 random{static_cast<uint32_t>(GetTickCount64())^GetCurrentProcessId()};
    void choose() {
        if(!artwork||artwork->state.load()!=Artwork::ready||artwork->images.empty()) return;
        const auto count=artwork->images.size();
        if(order.size()!=count||next>=order.size()){
            order.resize(count);std::iota(order.begin(),order.end(),0);
            std::shuffle(order.begin(),order.end(),random);next=0;
            if(count>1&&order[0]==previous) std::swap(order[0],order[1]);
        }
        previous=order[next++];selected.store(previous);
    }
    // VISE's UI kit uses this verified i32,u32,bool layout and false for
    // frame-scoped suppression. No persistent player-control state is changed.
    void tick(vise::game::NativeInvoker native,const vise_gameui_api_v1*,vise::Host) {
        if(!visible.load()) return;
        if(selected.load()<0) choose();
        constexpr uint32_t controls[]={0x4D8FB4C1u,0xFDA83190u, // movement axes
            0xD9D0E1C0u,0x8FFC75D6u,0xCEFD9220u,0x07CE1E61u,
            0xF84FA74Fu,0xB2F377E8u,0xDE794E3Eu,0xDB096B85u};
        for(const auto control:controls)
            native.invoke_void(vise::natives::PAD::DISABLE_CONTROL_ACTION,int32_t{0},control,false);
    }
    bool show() {
        if(!available.load()) return false;
        selected.store(-1);choose();
        presented.store(false);visible.store(true);return true;
    }
    void hide() noexcept {visible.store(false);presented.store(false);}
    static void VISE_CALL draw(void* user,const vise_draw_api_v1* api){
        auto& state=*static_cast<Transition*>(user);
        if(!api) return;
        const bool canvasApi=api->size>=offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(api->destroy_canvas)&&
            api->create_canvas&&api->update_canvas&&api->draw_canvas&&api->destroy_canvas;
        if(!state.visible.load()){
            if(canvasApi){
                if(state.canvas) api->destroy_canvas(api->ctx,state.canvas);
                if(state.canvasRight) api->destroy_canvas(api->ctx,state.canvasRight);
                state.canvas=0;state.canvasRight=0;
            }
            state.canvasState.store(0);
            return;
        }
        if(api->size<offsetof(vise_draw_api_v1,draw_rect)+sizeof(api->draw_rect)||
            !api->draw_rect||api->viewport_width<=0||api->viewport_height<=0) return;
        // Always draw the cover FIRST. Failed or transparent art cannot reveal
        // the world. Both layers use the same renderer and the same draw order.
        api->draw_rect(api->ctx,0,0,api->viewport_width,api->viewport_height,0,0,0,1,0);
        auto* art=state.artwork;
        const int selected=state.selected.load();
        if(canvasApi&&art&&art->state.load()==Artwork::ready&&selected>=0&&
            static_cast<size_t>(selected)<art->images.size()&&state.canvasState.load()>=0){
            const auto& image=art->images[static_cast<size_t>(selected)];
            const uint32_t leftWidth=std::min(image.width,uint32_t{1024});
            const uint32_t rightWidth=image.width-leftWidth;
            if(!state.canvas){
                // VISE live canvases have a 1024px side limit. Keep the 2x image
                // and upload two adjacent tiles, with the original row stride.
                bool uploaded=image.height<=1024&&rightWidth<=1024;
                if(uploaded){
                    state.canvas=api->create_canvas(api->ctx,leftWidth,image.height);
                    uploaded=state.canvas&&api->update_canvas(api->ctx,state.canvas,
                        image.rgba.data(),image.rgba.size(),image.width*4);
                }
                if(uploaded&&rightWidth){
                    state.canvasRight=api->create_canvas(api->ctx,rightWidth,image.height);
                    const size_t offset=static_cast<size_t>(leftWidth)*4;
                    uploaded=state.canvasRight&&api->update_canvas(api->ctx,state.canvasRight,
                        image.rgba.data()+offset,image.rgba.size()-offset,image.width*4);
                }
                if(!uploaded){
                    if(state.canvas) api->destroy_canvas(api->ctx,state.canvas);
                    if(state.canvasRight) api->destroy_canvas(api->ctx,state.canvasRight);
                    state.canvas=0;state.canvasRight=0;state.canvasState.store(-1);
                }
            }
            if(state.canvas){
                const float scale=std::min(api->viewport_width/static_cast<float>(image.width),
                    api->viewport_height/static_cast<float>(image.height));
                const float w=static_cast<float>(image.width)*scale,h=static_cast<float>(image.height)*scale;
                const float x=(api->viewport_width-w)*.5f,y=(api->viewport_height-h)*.5f;
                const float left=static_cast<float>(leftWidth)*scale;
                bool drawn=api->draw_canvas(api->ctx,state.canvas,x,y,left,h,1,1,1,1)!=0;
                if(state.canvasRight) drawn=(api->draw_canvas(api->ctx,state.canvasRight,x+left,y,w-left,h,1,1,1,1)!=0)&&drawn;
                state.canvasState.store(drawn?1:-1);
            }
        }
        constexpr char text[]="Fast travel - loading destination...";
        if(api->size>=offsetof(vise_draw_api_v1,draw_text)+sizeof(api->draw_text)&&api->draw_text)
            api->draw_text(api->ctx,api->viewport_width*.5f,api->viewport_height*.85f,
                {text,sizeof(text)-1},1.2f,1,1,1,1,VISE_TEXT_ALIGN_CENTER);
        state.presented.store(true);
    }
};
}
