#include "../src/travel.hpp"
#include "../src/map_close.hpp"
#include "../src/map_action.hpp"
#include <cstdlib>
#include <iostream>
#define CHECK(x) do {if(!(x)){std::cerr<<"Failed: " #x " line "<<__LINE__<<'\n';std::exit(1);}}while(false)

namespace action_mock {
using Click=void(*)(void*,const void*);
using Binding=uint8_t(*)(void*,uint8_t,uint32_t);
using Text=const char*(*)(void*,uint32_t,uint8_t);
Click click=nullptr;Binding binding=nullptr;Text text=nullptr;
int ordinaryClicks=0;
void original_click(void*,const void*){++ordinaryClicks;}
uint8_t original_binding(void* field,uint8_t value,uint32_t){
    auto* byte=static_cast<uint8_t*>(field);const auto changed=static_cast<uint8_t>(*byte^value);*byte=value;return changed;
}
const char* original_text(void* table,uint32_t,uint8_t){return static_cast<const char*>(table);}
uintptr_t original_route(void*,const void*,void*){return 0;}
uintptr_t original_clear(void*,uint32_t,uint32_t,uint32_t){return 0;}
vise_status_t VISE_CALL hook(void*,const vise_hook_desc_v1* desc,vise_handle_t* handle){
    CHECK(desc->expected&&desc->expected_len>0);
    if(desc->target_rva==0x2325400){click=reinterpret_cast<Click>(desc->detour);*desc->original=reinterpret_cast<void*>(&original_click);}
    else if(desc->target_rva==0xB84C30){binding=reinterpret_cast<Binding>(desc->detour);*desc->original=reinterpret_cast<void*>(&original_binding);}
    else if(desc->target_rva==0x375D280){text=reinterpret_cast<Text>(desc->detour);*desc->original=reinterpret_cast<void*>(&original_text);}
    else if(desc->target_rva==0x22E0350) *desc->original=reinterpret_cast<void*>(&original_route);
    else if(desc->target_rva==0x22ADAF0) *desc->original=reinterpret_cast<void*>(&original_clear);
    else CHECK(false);
    *handle={1,1};return VISE_OK;
}
}

struct Fake {
    bool waypoint=false,paused=false,vehicle=false,dead=false,frozen=false,focus=false,scene=false;
    bool loaded=true,collision=true,water=false,roof=false,outside=true,pageReady=true;
    int interior=0,answer=0,moves=0,pages=0,unfreezeFailures=0;
    int roadMisses=0,roadCalls=0;
    bool zeroHeightRoadOnly=false,noRoad=false;
    float roadShift=0;
    bool surfaceRoad=false,stackedRoads=false;
    float roadQueryOnly=-9999;
    int blockedControls=0,mapCloseCalls=0;
    bool mapCloseWorks=true,mapCloseStalls=false;
    std::array<uint8_t,64> hud{},manager{};
    struct Entry {uint32_t hash=0x8646B488u,pad=0;uintptr_t component=0;} menuEntry;
    uintptr_t managerPointer=0;
    vise::Vec3 point{},destination{tft::regions[0].x+4,tft::regions[0].y,42},arrived{};
    tft::Positions positions{};
    std::array<int32_t,6> markers{};
    std::array<bool,6> discovered{};
    vise_host_api_v1 api{};
    vise_gameui_api_v1 ui{};
    tft::Transition cover;
    tft::Travel travel;
    bool autoPresent=true;
    int coverFrames=0;
    Fake(){
        positions[0]=destination;markers[0]=1;discovered[0]=true;
        api.size=sizeof(api);api.abi_major=1;api.abi_minor=1;api.ctx=this;
        api.query_capability=[](void*,vise_str_view_t,int32_t* p){*p=1;return VISE_OK;};
        api.invoke_native=call;
        ui.size=sizeof(ui);ui.version=1;ui.available=1;ui.ctx=this;
        ui.notice_show=[](void*,int32_t,const char*,const char*,uint64_t,float,const char*const*,uint32_t,uint32_t*){return VISE_OK;};
        ui.page_show=[](void* c,const char*,const char*,const char*const* buttons,uint32_t count,uint32_t,uint32_t,uint64_t* h){
            auto& f=*static_cast<Fake*>(c);CHECK(count==2&&std::string_view(buttons[0])=="Confirm");
            if(!f.pageReady)return VISE_ERR_NOT_SUPPORTED;
            ++f.pages;*h=99;return VISE_OK;};
        ui.page_poll=[](void* c,uint64_t,int32_t* slot){auto& f=*static_cast<Fake*>(c);*slot=f.answer;f.answer=0;return VISE_OK;};
        ui.page_close=[](void*,uint64_t){return VISE_OK;};
        cover.available.store(true);travel.bind(vise::Host(&api),&cover);tick(); // Snapshot the current waypoint; no automatic travel on load.
    }
    void tick(double dt=.5,bool testing=false,std::size_t requested=tft::no_region){
        cover.tick(vise::game::NativeInvoker(vise::Host(&api)),&ui,vise::Host(&api));
        travel.tick(dt,{1,0},{0,0,0},positions,markers,discovered,testing,&ui,false,requested);
        if(autoPresent){
            vise_draw_api_v1 draw{};draw.size=sizeof(draw);draw.ctx=this;
            draw.viewport_width=1920;draw.viewport_height=1080;
            draw.draw_rect=[](void* p,float,float,float,float,float,float,float,float a,float){
                CHECK(a==1.f);++static_cast<Fake*>(p)->coverFrames;
            };
            tft::Transition::draw(&cover,&draw);
        }
    }
    void untilMove(){for(int i=0;i<240&&moves==0&&travel.busy();++i)tick(.05);}
    void untilIdle(){for(int i=0;i<700&&travel.busy();++i)tick(.05);}
    void select(){waypoint=true;point=destination;tick();}
    void confirm(){CHECK(cover.confirmation.visible.load());answer=1;tick();tick();tick();CHECK(travel.phase()==tft::Travel::Phase::loading&&travel.blocks_map_close()&&!cover.confirmation.visible.load());}
    static vise::Vec3 vec(const vise_native_ctx_v1* c){
        vise::NativeCall n;n.ctx.return_count=2;n.ctx.returns[0]=c->args[0];n.ctx.returns[1]=c->args[1];return n.return_vec3();
    }
    static vise_status_t call(void* context,uint64_t hash,vise_native_ctx_v1* c){
        auto& f=*static_cast<Fake*>(context);namespace N=vise::natives;
        c->return_count=1;c->returns[0]=0;
        auto retVec=[&](vise::Vec3 v){vise::NativeCall n;CHECK(n.push_vec3(v));c->return_count=2;c->returns[0]=n.ctx.args[0];c->returns[1]=n.ctx.args[1];};
        if(hash==N::MAP::IS_WAYPOINT_ACTIVE)c->returns[0]=f.waypoint;
        else if(hash==N::MAP::_GET_WAYPOINT_COORDS)retVec(f.point);
        else if(hash==N::MISC::_GET_PAUSE_STATE_FLAGS)c->returns[0]=f.paused;
        else if(hash==N::UIAPPS::_CLOSE_ALL_UIAPPS){
            CHECK(c->arg_count==0);++f.mapCloseCalls;c->returns[0]=f.mapCloseWorks;
            if(f.mapCloseWorks&&!f.mapCloseStalls){f.paused=false;f.hud[0x3A]=1;}
        }
        else if(hash==N::ENTITY::IS_ENTITY_DEAD)c->returns[0]=f.dead;
        else if(hash==N::PED::GET_VEHICLE_PED_IS_USING){c->return_count=2;c->returns[0]=f.vehicle?2:0;c->returns[1]=0;}
        else if(hash==N::ENTITY::_IS_ENTITY_FROZEN)c->returns[0]=f.frozen;
        else if(hash==N::STREAMING::IS_LOAD_SCENE_ACTIVE)c->returns[0]=f.scene;
        else if(hash==N::STREAMING::_IS_FOCUS_SET)c->returns[0]=f.focus;
        else if(hash==N::ENTITY::FREEZE_ENTITY_POSITION){
            CHECK(c->arg_count==3);
            if(c->args[2]==0&&f.unfreezeFailures>0){--f.unfreezeFailures;return VISE_ERR_UNAVAILABLE;}
            f.frozen=c->args[2]!=0;
        }
        else if(hash==N::STREAMING::SET_FOCUS_POS_AND_VEL)f.focus=true;
        else if(hash==N::STREAMING::CLEAR_FOCUS)f.focus=false;
        else if(hash==N::STREAMING::LOAD_SCENE_START_SPHERE){f.scene=true;c->returns[0]=1;}
        else if(hash==N::STREAMING::LOAD_SCENE_STOP)f.scene=false;
        else if(hash==N::STREAMING::REQUEST_COLLISION_AT_COORD){}
        else if(hash==N::STREAMING::IS_LOAD_SCENE_LOADED)c->returns[0]=f.loaded;
        else if(hash==N::ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION)c->returns[0]=f.collision;
        else if(hash==N::PATH::GET_CLOSEST_ROAD){
            ++f.roadCalls;
            if(f.noRoad||(f.zeroHeightRoadOnly&&vec(c).z!=0)||(f.roadQueryOnly!=-9999&&vec(c).z!=f.roadQueryOnly))return VISE_OK;
            if(f.roadMisses>0){--f.roadMisses;return VISE_OK;}
            auto p=f.destination;p.x+=f.roadShift;
            p.z=f.stackedRoads?(vec(c).z>=100?100.f:42.f):42.f;
            CHECK(c->args[4]%16==0&&c->args[5]%16==0);
            *reinterpret_cast<vise::game::AlignedVec3*>(c->args[4])={p.x-4,p.y-100,p.z,0};
            *reinterpret_cast<vise::game::AlignedVec3*>(c->args[5])={p.x-4,p.y+100,p.z,0};
            *reinterpret_cast<int32_t*>(c->args[6])=1;*reinterpret_cast<int32_t*>(c->args[7])=1;
            *reinterpret_cast<float*>(c->args[8])=4;c->returns[0]=1;
        }
        else if(hash==N::PATH::IS_POINT_ON_ROAD)c->returns[0]=f.surfaceRoad||(!f.noRoad&&std::abs(vec(c).x-(f.destination.x+f.roadShift-4))<.1f);
        else if(hash==N::PAD::DISABLE_CONTROL_ACTION){
            CHECK(c->arg_count==3&&c->args[0]==0&&c->args[2]==0);++f.blockedControls;
        }
        else if(hash==N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD){
            const float ground=f.stackedRoads&&vec(c).z>=100?100.f:42.f;
            if(vec(c).z<ground)return VISE_OK;
            *reinterpret_cast<float*>(c->args[2])=ground;
            CHECK(c->args[3]%16==0);*reinterpret_cast<vise::game::AlignedVec3*>(c->args[3])={0,0,1,0};c->returns[0]=1;
        }
        else if(hash==N::INTERIOR::GET_INTERIOR_AT_COORDS)c->returns[0]=static_cast<uint64_t>(f.interior);
        else if(hash==N::INTERIOR::IS_COLLISION_MARKED_OUTSIDE)c->returns[0]=f.outside;
        else if(hash==N::WATER::GET_WATER_HEIGHT){*reinterpret_cast<float*>(c->args[2])=100;c->returns[0]=f.water;}
        else if(hash==N::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE)c->returns[0]=1;
        else if(hash==N::SHAPETEST::GET_SHAPE_TEST_RESULT){
            *reinterpret_cast<int32_t*>(c->args[1])=f.roof?1:0;
            *reinterpret_cast<vise::game::AlignedVec3*>(c->args[2])={};
            *reinterpret_cast<vise::game::AlignedVec3*>(c->args[3])={};
            *reinterpret_cast<vise::NativeHandle*>(c->args[4])={};c->returns[0]=2;
        }
        else if(hash==N::ENTITY::SET_ENTITY_COORDS_NO_OFFSET){
            CHECK(c->arg_count==8);vise_native_ctx_v1 position=*c;position.args[0]=c->args[2];position.args[1]=c->args[3];
            f.arrived=vec(&position);++f.moves;
        }
        else if(hash==N::ENTITY::SET_ENTITY_VELOCITY){}
        else if(hash==N::MAP::SET_WAYPOINT_OFF)f.waypoint=false;
        else{std::cerr<<"Unexpected travel native: "<<std::hex<<hash<<'\n';std::exit(1);}
        return VISE_OK;
    }
};

int main(){
    // Reader fixture reproduces the verified waypoint memory chain without
    // invoking any game function. Reject changed code and absent waypoints.
    {
        struct Memory {uintptr_t base;std::array<uint8_t,16> singleton{};
            std::array<uint8_t,192> blip{};std::array<uint8_t,32> coordinate{};
            std::array<uint8_t,48> vtable{};} m{};
        void* reserved=VirtualAlloc(nullptr,0x0999C000u,MEM_RESERVE,PAGE_NOACCESS);CHECK(reserved);
        m.base=reinterpret_cast<uintptr_t>(reserved);
        CHECK(VirtualAlloc(reinterpret_cast<void*>(m.base+0x074FC000u),4096,MEM_COMMIT,PAGE_READWRITE));
        CHECK(VirtualAlloc(reinterpret_cast<void*>(m.base+4096),4096,MEM_COMMIT,PAGE_READWRITE));
        auto put=[](void* p,uintptr_t value){std::memcpy(p,&value,sizeof(value));};
        put(reinterpret_cast<void*>(m.base+0x074FC268u),reinterpret_cast<uintptr_t>(m.singleton.data()));
        put(m.singleton.data()+8,reinterpret_cast<uintptr_t>(m.blip.data()));
        put(m.blip.data()+0xB0,reinterpret_cast<uintptr_t>(m.coordinate.data()));
        put(m.coordinate.data(),reinterpret_cast<uintptr_t>(m.vtable.data()));
        put(m.vtable.data()+0x28,m.base+4096);
        const uint8_t code[]={0xC5,0xF8,0x10,0x41,0x10,0x48,0x8B,0xC2,0xC5,0xF8,0x11,0x02,0xC3};
        std::memcpy(reinterpret_cast<void*>(m.base+4096),code,sizeof(code));
        const vise::Vec3 point{-1060.34375f,102.101562f,2.012497f};
        std::memcpy(m.coordinate.data()+16,&point,sizeof(point));
        vise_host_api_v1 api{};api.size=sizeof(api);api.ctx=&m;
        api.target_image=[](void* p,vise_target_image_info_v1* image){image->base_address=static_cast<Memory*>(p)->base;
            image->image_size=0x0999C000u;image->build=vise::view("1.0.2.1");return VISE_OK;};
        const auto found=tft::render_waypoint(vise::Host(&api));CHECK(found&&found->x==point.x&&found->y==point.y);
        const uint8_t liveGetter[]={0xC5,0xF8,0x28,0x41,0x10,0xB0,0x01,0xC5,0xF8,0x29,0x02,0xC3};
        std::memcpy(reinterpret_cast<void*>(m.base+4096),liveGetter,sizeof(liveGetter));
        const auto live=tft::render_waypoint(vise::Host(&api));CHECK(live&&live->x==point.x&&live->y==point.y);
        *reinterpret_cast<uint8_t*>(m.base+4096)=0xC3;CHECK(!tft::render_waypoint(vise::Host(&api)));
        put(m.singleton.data()+8,0);CHECK(!tft::render_waypoint(vise::Host(&api)));
        VirtualFree(reserved,0,MEM_RELEASE);
    }
    // Render decisions run independently of script ticks. Ignore stale/ordinary
    // waypoints, close only a newly selected eligible point, and bound retries.
    {tft::MapCloseDecision d;const vise::Vec3 a{1,2,3},b{100,200,3};
        CHECK(!d.update(false,a,true,0));CHECK(!d.update(true,a,true,100));
        CHECK(!d.update(true,b,false,200));CHECK(d.update(true,a,true,300));
        CHECK(!d.update(true,a,true,350));CHECK(d.update(true,a,true,800));
        CHECK(d.update(true,a,true,1300));CHECK(!d.update(true,a,true,1800));
        CHECK(!d.update(false,a,true,1900));}
    // Direct actions close the map without a waypoint or coordinate change.
    {Fake f;tft::MapAction action;
        f.menuEntry.component=reinterpret_cast<uintptr_t>(f.hud.data());
        f.managerPointer=reinterpret_cast<uintptr_t>(f.manager.data());
        const uintptr_t entries=reinterpret_cast<uintptr_t>(&f.menuEntry);const uint16_t count=1;
        std::memcpy(f.manager.data()+0x20,&entries,sizeof(entries));
        std::memcpy(f.manager.data()+0x28,&count,sizeof(count));f.hud[0x3A]=2;
        f.api.target_image=[](void* p,vise_target_image_info_v1* image){auto& fixture=*static_cast<Fake*>(p);
            image->base_address=reinterpret_cast<uintptr_t>(&fixture.managerPointer)-0x0999ABD8u;
            image->image_size=0x0B06D000u;image->build=vise::view("1.0.2.1");return VISE_OK;};
        f.api.register_hook=action_mock::hook;
        f.api.unregister_hook=[](void*,vise_handle_t){return VISE_OK;};
        action.publish(f.markers,f.discovered,false,false);
        action.prepare(vise::Host(&f.api),&f.ui,.5);
        CHECK(action_mock::click&&action_mock::binding&&action_mock::text);
        std::array<uint8_t,0x200> controller{};
        const auto imageBase=reinterpret_cast<uintptr_t>(&f.managerPointer)-0x0999ABD8u;
        const auto vtable=imageBase+tft::MapAction::modelVtable;
        std::memcpy(controller.data(),&vtable,sizeof(vtable));
        const auto caller=imageBase+tft::MapAction::enabledBindingReturn;
        std::array<char,64> words{};std::memcpy(words.data(),"Set Destination",16);
        int32_t selected=99;std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        const auto early=imageBase+tft::MapAction::earlyBindingReturn;
        // A same-value setter is a no-op, even if the selection changed.
        // Only fetch text when the original setter actually changes state.
        const auto dest=imageBase+tft::MapAction::destinationBindingReturn;
        std::array<char,64> remove{};std::memcpy(remove.data(),"Remove Destination",19);
        std::string_view cached="Set Destination";
        auto highlight=[&](int32_t handle,bool expectChange,std::string_view expected){
            std::memcpy(controller.data()+0x7C,&handle,sizeof(handle));
            auto* field=controller.data()+0x156;
            CHECK(action.binding_value(field,0,dest+1)==0);
            const auto value=action.binding_value(field,0,dest);
            const bool changed=action_mock::original_binding(field,value,0)!=0;
            CHECK(changed==expectChange);
            if(changed) cached=action_mock::text(value?remove.data():words.data(),0,0);
            CHECK(action.binding_value(controller.data()+0x150,1,caller)==1);
            CHECK(cached==expected&&f.pages==0&&!f.waypoint&&!action.pending());
        };
        highlight(99,false,"Set Destination");
        highlight(f.markers[0],true,"Fast Travel");
        highlight(f.markers[0],false,"Fast Travel");
        highlight(99,true,"Set Destination");
        highlight(99,false,"Set Destination");
        CHECK(action.binding_value(controller.data()+0x156,1,dest)==1);
        // No callback for an unrecognized translation. Restore on the next update.
        selected=f.markers[0];std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(action.binding_value(controller.data()+0x156,0,dest)==1);
        CHECK(action.binding_value(controller.data()+0x156,0,dest)==0);
        selected=99;std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(action.binding_value(controller.data()+0x156,0,dest)==0);
        CHECK(action.binding_value(controller.data()+0x152,0,early)==0);
        selected=f.markers[0];std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(std::string_view(action_mock::text(words.data(),0,0))=="Fast Travel");
        selected=99;std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(action.binding_value(controller.data()+0x150,0,caller)==0);
        CHECK(action_mock::text(words.data(),0,0)==words.data());
        action_mock::click(controller.data(),nullptr);CHECK(action_mock::ordinaryClicks==1&&!action.pending());
        selected=f.markers[0];std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(action.binding_value(controller.data()+0x150,0,caller)==1);
        CHECK(action.binding_value(controller.data()+0x150,0,caller+1)==0); // Other boolean callers untouched.
        CHECK(action.binding_value(controller.data()+0x151,0,caller)==0); // Other model properties untouched.
        CHECK(std::string_view(action_mock::text(words.data(),0,0))=="Fast Travel");
        selected=99;std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        CHECK(action_mock::text(words.data(),0,0)==words.data());
        selected=f.markers[0];std::memcpy(controller.data()+0x7C,&selected,sizeof(selected));
        for(int attempt=1;attempt<=2;++attempt){
            f.hud[0x3A]=2;
            action_mock::click(controller.data(),nullptr);
            const auto request=action.take();
            CHECK(request==0&&action_mock::ordinaryClicks==1);
            action_mock::click(controller.data(),nullptr);
            CHECK(!action.pending()&&action_mock::ordinaryClicks==1);
            f.tick(.05,false,request);
            CHECK(f.travel.needs_direct_map_close());
            action.publish(f.markers,f.discovered,false,f.travel.busy(),true);
            action_mock::click(controller.data(),nullptr);
            CHECK(action.take()==tft::no_region&&action_mock::ordinaryClicks==1);
            f.hud[0x3A]=1;
            f.tick();CHECK(f.pages==attempt&&!f.waypoint);
            f.answer=2;f.tick();CHECK(!f.travel.busy());
            action.publish(f.markers,f.discovered,false,f.travel.busy());
        }
        CHECK(action.binding_value(controller.data()+0x150,0,caller)==0);
        CHECK(action_mock::text(words.data(),0,0)==words.data());
        action_mock::click(controller.data(),nullptr);CHECK(action_mock::ordinaryClicks==2);
        const auto dispatch=imageBase+tft::MapAction::destinationReturn;
        CHECK(!action.consume_click(controller.data(),dispatch));
        controller[0xB0]=controller[0xB1]=1;
        CHECK(!action.consume_click(controller.data(),dispatch+1));
        CHECK(action.consume_click(controller.data(),dispatch)&&action.take()==0);
        action.stop(vise::Host(&f.api));}
    {tft::MapCloseDecision d;
        CHECK(!d.update(true,{},false,0));
        CHECK(d.update(true,{},false,10,true));
        CHECK(!d.update(true,{},false,100,true));
        CHECK(d.update(true,{},false,500,true));
        CHECK(d.update(true,{},false,1000,true));
        CHECK(!d.update(true,{},false,1500,true));
        CHECK(!d.update(false,{},false,1600,false));
        CHECK(d.update(true,{},false,1700,true));}
    {Fake f;f.tick(.5,false,0);CHECK(f.pages==1&&!f.waypoint);
        f.answer=2;f.tick();CHECK(!f.travel.busy()&&f.moves==0);
        f.tick(.5,false,0);CHECK(f.pages==2); // Repeated click: no route reset required.
        f.confirm();f.untilMove();f.untilIdle();CHECK(f.moves==1&&!f.frozen);}
    {Fake f;f.paused=true;f.tick(.5,false,0);
        CHECK(f.travel.needs_direct_map_close()&&f.mapCloseCalls==0&&f.pages==0);
        f.paused=false;f.tick();CHECK(f.pages==1&&!f.travel.needs_direct_map_close());}
    {Fake f;f.discovered[0]=false;f.tick(.5,false,0);CHECK(f.pages==0&&!f.travel.busy());}
    {Fake f;f.markers[0]=0;f.tick(.5,false,0);CHECK(f.pages==0&&!f.travel.busy());}
    {Fake f;f.vehicle=true;f.tick(.5,false,0);CHECK(f.pages==0&&!f.travel.busy());}
    {Fake f;f.waypoint=true;f.point={10000,10000,5};f.tick(.5,false,0);
        CHECK(f.pages==1);f.confirm();f.untilMove();f.untilIdle();
        CHECK(f.moves==1&&f.waypoint); // Do not clear an unrelated existing route.
    }
    // Full-screen map component observed live (distinct from pause-menu list).
    // Actual menu visible while the generic game-pause native says false.
    // Read the HUD snapshot, request close, then wait for visibility to clear.
    {Fake f;f.api.abi_minor=2;
        f.menuEntry.component=reinterpret_cast<uintptr_t>(f.hud.data());
        f.managerPointer=reinterpret_cast<uintptr_t>(f.manager.data());
        const uintptr_t entries=reinterpret_cast<uintptr_t>(&f.menuEntry);const uint16_t count=1;
        std::memcpy(f.manager.data()+0x20,&entries,sizeof(entries));
        std::memcpy(f.manager.data()+0x28,&count,sizeof(count));f.hud[0x3A]=2;
        f.api.target_image=[](void* p,vise_target_image_info_v1* image){auto& f=*static_cast<Fake*>(p);
            image->base_address=reinterpret_cast<uintptr_t>(&f.managerPointer)-0x0999ABD8u;
            image->image_size=0x0999ABE0u;image->build=vise::view("1.0.2.1");return VISE_OK;};
        f.select();CHECK(!f.paused&&f.mapCloseCalls==1&&f.pages==0);
        f.tick();CHECK(f.pages==1&&!f.travel.blocks_map_close());f.confirm();f.untilMove();CHECK(f.moves==1);
    }
    // Reproduce Kalaga: missing road data must not block valid terrain.
    {Fake f;f.noRoad=true;f.select();f.confirm();f.untilMove();
        CHECK(f.moves==1&&f.roadCalls==0&&f.arrived.x==f.destination.x&&f.arrived.y==f.destination.y);}
    {Fake f;f.stackedRoads=true;f.destination.z=120;f.positions[0]=f.destination;
        f.select();f.confirm();f.untilMove();CHECK(f.moves==1&&std::abs(f.arrived.z-100.4f)<.01f);}
    // Every visible loading frame must draw an opaque rectangle. No sprite
    // invocation or texture-loaded status is allowed to bypass that draw.
    {Fake f;CHECK(f.cover.show());const auto start=f.coverFrames;
        for(int i=0;i<4;++i)f.tick(.01);
        CHECK(f.coverFrames==start+4&&f.cover.presented.load()&&f.blockedControls==40);
        f.cover.hide();f.tick(.01);CHECK(f.coverFrames==start+4&&f.blockedControls==40);}
    // Exercise all six regions including Mount Kalaga with road APIs absent.
    for(std::size_t region=0;region<tft::regions.size();++region){
        Fake f;f.noRoad=true;f.positions.fill(std::nullopt);f.markers.fill(0);f.discovered.fill(false);
        f.destination={tft::searchSeeds[region].x,tft::searchSeeds[region].y,42};
        f.positions[region]=f.destination;f.markers[region]=1;f.discovered[region]=true;
        f.select();f.confirm();f.untilMove();CHECK(f.moves==1&&f.roadCalls==0);
    }
    {Fake f;f.autoPresent=false;f.select();f.answer=1;f.tick();f.tick();
        CHECK(f.travel.phase()==tft::Travel::Phase::cover&&!f.focus&&!f.scene&&!f.frozen&&f.moves==0);
        for(int i=0;i<7;++i)f.tick();CHECK(!f.travel.busy()&&!f.cover.visible.load()&&f.moves==0);}
    {Fake f;f.cover.available.store(false);f.select();f.answer=1;f.tick();f.tick();
        CHECK(!f.travel.busy()&&!f.focus&&!f.frozen&&f.moves==0);}

    {Fake f;f.point={50000,50000,0};f.waypoint=true;f.tick();CHECK(f.pages==0&&f.moves==0&&!f.travel.busy());}
    {Fake f;f.discovered[0]=false;f.select();CHECK(f.pages==0&&!f.travel.busy());}
    {Fake f;f.discovered[0]=false;f.waypoint=true;f.point=f.destination;f.tick(.5,true);CHECK(f.pages==1);}
    {Fake f;f.markers[0]=0;f.select();CHECK(f.pages==0);}
    {Fake f;f.waypoint=true;f.point=f.destination;f.travel=tft::Travel{};f.travel.bind(vise::Host(&f.api));
        f.tick();CHECK(!f.travel.busy()&&f.pages==0);}
    {Fake f;f.pageReady=false;f.select();CHECK(!f.travel.busy()&&f.moves==0);}
    {Fake f;f.select();for(int i=0;i<5;++i)f.tick();CHECK(f.moves==0&&!f.frozen);}
    {Fake f;f.paused=true;f.select();CHECK(f.pages==0&&f.mapCloseCalls==1&&!f.paused&&!f.focus&&!f.frozen);
        f.tick();CHECK(f.pages==1&&!f.travel.blocks_map_close());f.confirm();f.untilMove();CHECK(f.moves==1);}
    {Fake f;f.paused=true;f.mapCloseWorks=false;f.select();CHECK(!f.travel.busy()&&f.mapCloseCalls==1&&f.moves==0);}
    {Fake f;f.paused=true;f.mapCloseStalls=true;f.select();for(int i=0;i<7;++i)f.tick();
        CHECK(!f.travel.busy()&&f.mapCloseCalls==1&&!f.focus&&!f.frozen&&f.moves==0);}
    {Fake f;f.paused=true;f.waypoint=true;f.point={50000,50000,0};f.tick();CHECK(f.mapCloseCalls==0&&f.pages==0);}
    {Fake f;f.paused=true;f.discovered[0]=false;f.select();CHECK(f.mapCloseCalls==0&&f.pages==0);}
    {Fake f;f.paused=true;f.vehicle=true;f.select();CHECK(f.mapCloseCalls==1);f.tick();CHECK(f.pages==0&&f.moves==0);}
    {Fake f;f.select();f.answer=2;f.tick();CHECK(!f.travel.busy()&&!f.frozen&&f.moves==0);}
    {Fake f;f.select();f.point={10000,10000,0};f.tick();CHECK(!f.travel.busy()&&f.moves==0);}
    {Fake f;f.vehicle=true;f.select();CHECK(f.pages==0&&!f.travel.busy());}
    {Fake f;f.select();f.confirm();CHECK(f.frozen&&f.focus&&f.scene&&f.moves==0);
        f.tick();f.tick();CHECK(f.moves==0);f.untilMove();CHECK(f.moves==1);
        CHECK(f.arrived.x==f.destination.x&&f.arrived.y==f.destination.y&&std::abs(f.arrived.z-42.4f)<.01f);
        CHECK(!f.focus&&f.cover.visible.load());
        for(int i=0;i<6;++i)f.tick();
        CHECK(!f.frozen&&!f.focus&&!f.scene&&!f.waypoint&&!f.travel.busy()&&!f.cover.visible.load());}
    {Fake f;f.select();f.confirm();f.loaded=false;
        for(int i=0;i<8;++i)f.tick();CHECK(f.moves==0);
        f.untilMove();CHECK(f.moves==1&&f.cover.visible.load());
        f.loaded=true;for(int i=0;i<6;++i)f.tick();CHECK(!f.cover.visible.load()&&!f.frozen);}
    {Fake f;f.select();f.confirm();f.loaded=false;f.collision=false;
        for(int i=0;i<65;++i)f.tick();CHECK(f.moves==0&&!f.travel.busy()&&!f.frozen&&!f.focus);}
    {Fake f;f.select();f.confirm();f.collision=false;for(int i=0;i<65;++i)f.tick();CHECK(f.moves==0&&!f.frozen);}
    {Fake f;f.select();f.confirm();f.untilMove();CHECK(f.moves==1&&!f.focus);
        f.loaded=false;for(int i=0;i<8;++i)f.tick();CHECK(f.cover.visible.load()&&f.frozen&&f.scene);
        f.loaded=true;f.tick();f.tick();CHECK(f.cover.visible.load());f.tick();
        CHECK(!f.cover.visible.load()&&!f.frozen&&!f.scene&&!f.travel.busy());}
    for(int hazard=0;hazard<3;++hazard){Fake f;f.select();f.confirm();
        if(hazard==0)f.water=true;if(hazard==1){f.interior=1;f.outside=false;}if(hazard==2)f.roof=true;
        f.untilIdle();CHECK(f.moves==0&&!f.frozen&&!f.focus&&!f.scene);}
    {Fake f;f.select();f.confirm();f.unfreezeFailures=1;f.travel.cancel(&f.ui,"cancel");
        CHECK(f.travel.busy()&&f.frozen);f.tick();CHECK(!f.travel.busy()&&!f.frozen&&f.moves==0);}
    {Fake f;f.select();f.confirm();f.discovered[0]=false;f.tick();CHECK(f.moves==0&&!f.frozen&&!f.travel.busy());}
    {Fake f;f.select();f.confirm();f.dead=true;f.tick();CHECK(f.moves==0&&!f.frozen&&!f.travel.busy());}
    {Fake f;f.select();f.confirm();f.travel.cancel(&f.ui,"player switch");CHECK(f.moves==0&&!f.frozen&&!f.focus&&!f.scene);}
    {Fake f;f.select();f.confirm();f.travel.tick(.5,{2,0},{0,0,0},f.positions,f.markers,f.discovered,false,&f.ui,false);
        CHECK(f.moves==0&&!f.frozen&&!f.focus&&!f.scene&&!f.travel.busy());}
    {Fake f;f.select();f.focus=true;f.answer=1;f.tick();f.tick();CHECK(f.moves==0&&!f.travel.busy()&&f.focus);}
    std::cout<<"Passed marker selection, confirmation, collision streaming, travel, rejection and cleanup scenarios\n";
}
