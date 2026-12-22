#pragma once
#include <Windows.h>
#include <vise_game_ui.hpp>
#include <game_draw_bridge.hpp>
#include <atomic>
#include <mutex>
#include <string>
#include <cstring>
#include <algorithm>

namespace tft {
struct Confirmation {
    std::atomic<bool> visible{false};
    std::atomic<int> choice{0};
    std::atomic<const vise_gameui_atlas*> atlas{nullptr};
    GameDrawBridge bridge{};
    bool bridgeBound=false,mouseDown=false,enterDown=false,escapeDown=false;
    uint64_t nextAttempt=0;
    std::mutex mutex;
    std::string message;
    void prepare(const vise_gameui_api_v1* ui){
        if(atlas.load()||GetTickCount64()<nextAttempt) return;
        nextAttempt=GetTickCount64()+500;
        if(!bridgeBound){
            using Get=int(VISE_CALL*)(void*,uint32_t);
            const auto module=GetModuleHandleW(L"vise_core.dll");
            const auto get=module?reinterpret_cast<Get>(GetProcAddress(module,"vise_core_get_ui_bridge")):nullptr;
            if(get&&get(&bridge,sizeof(bridge))&&bridge.size>=offsetof(GameDrawBridge,draw_game_atlas)+sizeof(bridge.draw_game_atlas))
                bridgeBound=bridge.draw_game_atlas!=nullptr;
        }
        if(!bridgeBound||!ui||ui->size<offsetof(vise_gameui_api_v1,game_atlas)+sizeof(ui->game_atlas)||!ui->game_atlas) return;
        const vise_gameui_atlas* result=nullptr;const char* why=nullptr;
        if(ui->game_atlas(ui->ctx,&result,&why)==VISE_OK&&result&&result->width&&result->height)
            atlas.store(result);
    }
    void show(const char* region){
        {std::lock_guard<std::mutex> lock(mutex);message=std::string("Fast Traveling to ")+region;}
        choice.store(0);mouseDown=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
        enterDown=(GetAsyncKeyState(VK_RETURN)&0x8000)!=0;escapeDown=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
        visible.store(true);
    }
    void hide(){visible.store(false);choice.store(0);}
    const vise_gameui_glyph* glyph(const vise_gameui_atlas_font& font,unsigned char c) const {
        for(uint32_t i=0;i<font.glyph_count;++i)if(font.glyphs[i].code==c)return &font.glyphs[i];
        return nullptr;
    }
    float measure(const vise_gameui_atlas_font& font,const std::string& text,float scale) const {
        float width=0;for(const unsigned char c:text)if(const auto* g=glyph(font,c))width+=g->advance*scale;return width;
    }
    void text(const vise_draw_api_v1* api,const std::string& value,float x,float cy,float pixels,bool centered,bool bold=false){
        const auto* a=atlas.load();const vise_gameui_atlas_font* font=nullptr;
        if(a&&bridgeBound){
            for(uint32_t i=0;i<a->font_count;++i){const auto& f=a->fonts[i];
                if(f.face&&std::strcmp(f.face,bold?"bold":"plain")==0&&(!font||f.size>font->size))font=&f;}
        }
        if(font&&font->size){
            const float scale=pixels/static_cast<float>(font->size);
            float pen=x-(centered?measure(*font,value,scale)*.5f:0.f);
            const float y=cy-(static_cast<float>(font->cap_top)+static_cast<float>(font->cap)*.5f)*scale;
            for(const unsigned char c:value)if(const auto* g=glyph(*font,c)){
                if(g->w&&g->h)bridge.draw_game_atlas(bridge.ctx,pen+g->xoff*scale,y,
                    g->w*scale,g->h*scale,static_cast<float>(g->x)/a->width,static_cast<float>(g->y)/a->height,
                    static_cast<float>(g->x+g->w)/a->width,static_cast<float>(g->y+g->h)/a->height,1,1,1,1);
                pen+=g->advance*scale;
            }
        }else if(api->draw_text){
            api->draw_text(api->ctx,x,cy,{value.data(),value.size()},pixels/24.f,1,1,1,1,centered?VISE_TEXT_ALIGN_CENTER:VISE_TEXT_ALIGN_LEFT);
        }
    }
    void draw(const vise_draw_api_v1* api){
        if(!visible.load()||!api||!api->draw_rect||api->viewport_width<=0||api->viewport_height<=0)return;
        const float w=api->viewport_width,h=api->viewport_height,scale=h/1080.f;
        api->draw_rect(api->ctx,0,0,w,h,0,0,0,1,0);
        std::string title;{std::lock_guard<std::mutex> lock(mutex);title=message;}
        text(api,title,w*.5f,h*.5f,std::min(44.f*scale,w/28.f),true,true);
        const float bx=w-530.f*scale,by=h-76.f*scale,bw=250.f*scale,bh=48.f*scale;
        text(api,"[A / Enter] Confirm",bx,by,28.f*scale,false);
        text(api,"[B / Esc] Deny",bx+bw+25.f*scale,by,28.f*scale,false);
        DWORD pid=0;const auto window=GetForegroundWindow();GetWindowThreadProcessId(window,&pid);
        if(pid!=GetCurrentProcessId())return;
        const bool enter=(GetAsyncKeyState(VK_RETURN)&0x8000)!=0,escape=(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0;
        if(enter&&!enterDown)choice.store(1);if(escape&&!escapeDown)choice.store(2);
        enterDown=enter;escapeDown=escape;
        const bool down=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
        if(down&&!mouseDown){POINT p{};RECT client{};
            if(GetCursorPos(&p)&&ScreenToClient(window,&p)&&GetClientRect(window,&client)&&client.right>0&&client.bottom>0){
                const float mx=static_cast<float>(p.x)*w/static_cast<float>(client.right),my=static_cast<float>(p.y)*h/static_cast<float>(client.bottom);
                if(my>=by-bh*.5f&&my<=by+bh*.5f){if(mx>=bx&&mx<=bx+bw)choice.store(1);else if(mx>=bx+bw+25.f*scale&&mx<=w-25.f*scale)choice.store(2);}
            }
        }
        mouseDown=down;
    }
};
}
