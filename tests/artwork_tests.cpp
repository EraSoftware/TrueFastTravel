#include "../src/transition.hpp"
#include <cstdlib>
#include <array>
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: " #x " line "<<__LINE__<<'\n';std::exit(1);}}while(false)

struct Renderer {
    int covers=0,uploads=0,pictures=0,destroyed=0,order=0;
    bool uploadWorks=true,drawWorks=true;
    vise_draw_api_v1 api{};
    Renderer(){
        api.size=sizeof(api);api.ctx=this;api.viewport_width=2560;api.viewport_height=1080;
        api.draw_rect=[](void* c,float,float,float w,float h,float,float,float,float a,float){
            auto& r=*static_cast<Renderer*>(c);CHECK(w==2560&&h==1080&&a==1);++r.covers;r.order=1;};
        api.create_canvas=[](void*,uint32_t w,uint32_t h){CHECK(w==2&&h==1);return uint32_t{9};};
        api.update_canvas=[](void* c,uint32_t,const uint8_t*,size_t n,uint32_t stride){
            auto& r=*static_cast<Renderer*>(c);CHECK(n==8&&stride==8);++r.uploads;return r.uploadWorks?1:0;};
        api.draw_canvas=[](void* c,uint32_t,float x,float y,float w,float h,float,float,float,float){
            auto& r=*static_cast<Renderer*>(c);CHECK(r.order==1&&x==200&&y==0&&w==2160&&h==1080);
            ++r.pictures;r.order=2;return r.drawWorks?1:0;};
        api.destroy_canvas=[](void* c,uint32_t){++static_cast<Renderer*>(c)->destroyed;};
    }
};
int main(int argc,char** argv){
    tft::Artwork art;art.images.push_back({{255,0,0,255,0,255,0,255},2,1});art.state.store(tft::Artwork::ready);
    tft::Transition cover;cover.artwork=&art;cover.available.store(true);
    Renderer r;CHECK(cover.show());
    tft::Transition::draw(&cover,&r.api);CHECK(r.covers==1&&r.pictures==1&&cover.presented.load());
    tft::Transition::draw(&cover,&r.api);CHECK(r.uploads==1&&r.covers==2&&r.pictures==2);
    cover.hide();tft::Transition::draw(&cover,&r.api);CHECK(r.destroyed==1&&cover.canvas==0);
    r.uploadWorks=false;CHECK(cover.show());tft::Transition::draw(&cover,&r.api);
    CHECK(r.covers==3&&r.pictures==2&&r.destroyed==2&&cover.canvasState.load()==-1);
    cover.hide();tft::Transition::draw(&cover,&r.api);
    // An older host or an unfinished decode always retains the black cover.
    Renderer old;old.api.size=offsetof(vise_draw_api_v1,create_canvas);CHECK(cover.show());
    tft::Transition::draw(&cover,&old.api);CHECK(old.covers==1&&old.pictures==0);
    art.state.store(tft::Artwork::loading);tft::Transition::draw(&cover,&r.api);CHECK(r.covers==4&&r.pictures==2);
    // Shuffle bags cover the full pool with no consecutive repeat at boundaries.
    art.images.resize(24,art.images[0]);art.state.store(tft::Artwork::ready);
    tft::Transition variety;variety.artwork=&art;variety.available.store(true);
    for(int cycle=0,last=-1;cycle<4;++cycle){
        std::array<bool,24> seen{};
        for(int i=0;i<24;++i){CHECK(variety.show());const int picked=variety.selected.load();
            CHECK(picked>=0&&picked<24&&!seen[static_cast<size_t>(picked)]&&picked!=last);
            seen[static_cast<size_t>(picked)]=true;last=picked;variety.hide();}
    }
    // The custom confirmation has an opaque black backing, centered game-atlas
    // text, and choices at the lower right; no font or artwork file is bundled.
    {tft::Confirmation panel;Renderer screen;
        std::array<vise_gameui_glyph,128> glyphs{};
        for(unsigned i=0;i<128;++i)glyphs[i]={i,0,0,12,24,0,12};
        std::array<vise_gameui_atlas_font,2> fonts{};
        for(auto& f:fonts){f.size=60;f.cap_top=0;f.cap=24;f.glyph_count=128;f.glyphs=glyphs.data();}
        fonts[0].face="plain";fonts[1].face="bold";
        vise_gameui_atlas atlas{};atlas.width=2048;atlas.height=1024;atlas.font_count=2;atlas.fonts=fonts.data();
        struct Calls {int middle=0,corner=0;float firstX=0;} calls;
        panel.bridgeBound=true;panel.bridge.ctx=&calls;
        panel.bridge.draw_game_atlas=[](void* p,float x,float y,float,float,float,float,float,float,float,float,float,float){
            auto& c=*static_cast<Calls*>(p);if(y<700){if(c.middle==0)c.firstX=x;++c.middle;}else{CHECK(x>1900);++c.corner;}return 1;};
        panel.atlas.store(&atlas);panel.show("Vice City");
        CHECK(panel.message=="Fast Traveling to Vice City");
        panel.draw(&screen.api);CHECK(screen.covers==1&&calls.middle==static_cast<int>(panel.message.size())&&calls.corner>0);
        const float textWidth=static_cast<float>(panel.message.size())*12.f*44.f/60.f;
        CHECK(std::abs(calls.firstX+textWidth*.5f-1280.f)<.1f);
        panel.hide();panel.draw(&screen.api);CHECK(screen.covers==1);
    }
    if(argc>=2){
        tft::Artwork installed;installed.start(std::filesystem::path(argv[1]));installed.stop();
        if(installed.state.load()!=tft::Artwork::ready){std::cerr<<installed.reason<<'\n';return 1;}
        CHECK(installed.images.size()==17&&installed.upscaled==17);
        struct Tiles {int creates=0,uploads=0,draws=0,destroys=0;} tiles;
        tft::Transition tiled;tiled.artwork=&installed;tiled.available.store(true);
        vise_draw_api_v1 api{};api.size=sizeof(api);api.ctx=&tiles;
        api.viewport_width=1920;api.viewport_height=1080;
        api.draw_rect=[](void*,float,float,float,float,float,float,float,float,float){};
        api.create_canvas=[](void* p,uint32_t w,uint32_t h){CHECK(w<=1024&&h<=1024);return static_cast<uint32_t>(++static_cast<Tiles*>(p)->creates);};
        api.update_canvas=[](void* p,uint32_t,const uint8_t*,size_t n,uint32_t stride){CHECK(stride==8192&&n>=8384512);++static_cast<Tiles*>(p)->uploads;return 1;};
        api.draw_canvas=[](void* p,uint32_t,float,float,float w,float h,float,float,float,float){CHECK(w==960&&h==960);++static_cast<Tiles*>(p)->draws;return 1;};
        api.destroy_canvas=[](void* p,uint32_t){++static_cast<Tiles*>(p)->destroys;};
        CHECK(tiled.show());tft::Transition::draw(&tiled,&api);
        CHECK(tiles.creates==2&&tiles.uploads==2&&tiles.draws==2&&tiled.canvasState.load()==1);
        tiled.hide();tft::Transition::draw(&tiled,&api);CHECK(tiles.destroys==2);
        for(const auto& image:installed.images){
            size_t opaque=0;for(size_t i=3;i<image.rgba.size();i+=4) opaque+=image.rgba[i]==255;
            CHECK(opaque>image.rgba.size()/8&&image.width==2048&&image.height==1024);
        }
        std::cout<<"Decoded all installed scenic images\n";
        if(argc==3){
            const std::filesystem::path folder(argv[2]);std::filesystem::create_directories(folder);
            size_t index=0;
            for(const auto& image:installed.images){
                std::ofstream out(folder/(std::to_string(index++)+".ppm"),std::ios::binary);
                out<<"P6\n"<<image.width<<" "<<image.height<<"\n255\n";
                for(size_t i=0;i<image.rgba.size();i+=4)out.write(reinterpret_cast<const char*>(image.rgba.data()+i),3);
            }
        }
    }
    std::cout<<"Passed canvas layering, image upload, fallback, cleanup and aspect checks\n";
}

