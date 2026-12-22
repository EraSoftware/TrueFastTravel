#include "../src/plugin.cpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#define CHECK(x) do { if(!(x)){std::cerr<<"Failed: " #x " at "<<__LINE__<<'\n';std::exit(1);} } while(false)

namespace {
vise_tick_fn registeredTick=nullptr;
void* registeredUser=nullptr;
vise::Vec3 position{tft::regions[0].x,tft::regions[0].y,5.f};
int creations=0,updates=0,probes=0,unexpectedCalls=0;
int failedCreationsRemaining=0;
bool groundReady=false,switching=false,pauseValue=false,mapWaypoint=false,interiorNearGrass=false;
int mapCloseCalls=0;
vise::Vec3 mapPoint{};
bool roadReady=true,outside=true,waterPresent=false,roofHit=false,waterCallFails=false,navReady=true;
bool fakeScene=false,fakeFocus=false;
int sceneStarts=0;
int interiorId=0;
float waterHeight=100.f,normalZ=1.f,navDistance=4.f;
vise::Vec3 lastRoad{};
vise::Vec3 read_vec(const vise_native_ctx_v1* c,unsigned offset=0){
    vise::NativeCall v;v.ctx.return_count=2;
    v.ctx.returns[0]=c->args[offset];v.ctx.returns[1]=c->args[offset+1];
    return v.return_vec3();
}
vise_status_t VISE_CALL capability(void*,vise_str_view_t name,int32_t* present){
    *present=vise::view(name)=="natives"?1:0;return VISE_OK;
}
vise_status_t VISE_CALL register_tick(void*,vise_tick_fn fn,void* user,vise_handle_t* handle){
    registeredTick=fn;registeredUser=user;*handle={1,1};return VISE_OK;
}
vise_status_t VISE_CALL unregister_tick(void*,vise_handle_t){registeredTick=nullptr;return VISE_OK;}
vise_status_t VISE_CALL invoke(void*,uint64_t hash,vise_native_ctx_v1* c){
    namespace N=vise::natives;
    c->return_count=1;c->returns[0]=0;
    if(hash==N::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS){c->returns[0]=switching;}
    else if(hash==N::MISC::_GET_PAUSE_STATE_FLAGS){c->returns[0]=pauseValue;}
    else if(hash==N::MAP::IS_WAYPOINT_ACTIVE){c->returns[0]=mapWaypoint;}
    else if(hash==N::MAP::_GET_WAYPOINT_COORDS){vise::NativeCall v;CHECK(v.push_vec3(mapPoint));c->return_count=2;c->returns[0]=v.ctx.args[0];c->returns[1]=v.ctx.args[1];}
    else if(hash==N::UIAPPS::_CLOSE_ALL_UIAPPS){++mapCloseCalls;pauseValue=false;c->returns[0]=1;}
    else if(hash==N::PLAYER::PLAYER_PED_ID){CHECK(!pauseValue);c->return_count=2;c->returns[0]=1;c->returns[1]=0;}
    else if(hash==N::ENTITY::GET_ENTITY_COORDS){
        vise::NativeCall result;CHECK(result.push_vec3(position));
        c->return_count=2;c->returns[0]=result.ctx.args[0];c->returns[1]=result.ctx.args[1];
    }else if(hash==N::STREAMING::REQUEST_COLLISION_AT_COORD){}
    else if(hash==N::PATH::GET_CLOSEST_ROAD){
        CHECK(c->arg_count==9&&c->args[4]%16==0&&c->args[5]%16==0);
        const auto v=read_vec(c);lastRoad={v.x,v.y,42.f};
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[4])={v.x,v.y-100,42.f,0};
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[5])={v.x,v.y+100,42.f,0};
        *reinterpret_cast<int32_t*>(c->args[6])=1;
        *reinterpret_cast<int32_t*>(c->args[7])=1;
        *reinterpret_cast<float*>(c->args[8])=4.f;
        c->returns[0]=roadReady;
    }else if(hash==N::STREAMING::IS_LOAD_SCENE_ACTIVE){c->returns[0]=fakeScene;}
    else if(hash==N::STREAMING::_IS_FOCUS_SET){c->returns[0]=fakeFocus;}
    else if(hash==N::STREAMING::SET_FOCUS_POS_AND_VEL){fakeFocus=true;}
    else if(hash==N::STREAMING::CLEAR_FOCUS){fakeFocus=false;}
    else if(hash==N::STREAMING::LOAD_SCENE_START_SPHERE){fakeScene=true;++sceneStarts;c->returns[0]=1;}
    else if(hash==N::STREAMING::LOAD_SCENE_STOP){fakeScene=false;}
    else if(hash==N::PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING){
        CHECK(c->arg_count==5&&c->args[2]%16==0);
        const auto v=read_vec(c);lastRoad={v.x,v.y,42.f};
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[2])={v.x,v.y,42.f,0};
        *reinterpret_cast<float*>(c->args[3])=0;
        c->returns[0]=roadReady;
    }else if(hash==N::PATH::IS_POINT_ON_ROAD){c->returns[0]=roadReady;}
    else if(hash==N::PATH::GET_SAFE_COORD_FOR_PED){
        CHECK(c->arg_count==5&&c->args[3]%16==0);
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[3])={lastRoad.x+navDistance,lastRoad.y,42.f,0};
        c->returns[0]=navReady;
    }else if(hash==N::INTERIOR::GET_INTERIOR_AT_COORDS){const auto v=read_vec(c);const double dx=v.x+4069.625,dy=v.y+2362.625;
        c->returns[0]=interiorNearGrass&&dx*dx+dy*dy<6.25?7:static_cast<uint64_t>(interiorId);}
    else if(hash==N::INTERIOR::IS_COLLISION_MARKED_OUTSIDE){const auto v=read_vec(c);const double dx=v.x+4069.625,dy=v.y+2362.625;c->returns[0]=outside&&!(interiorNearGrass&&dx*dx+dy*dy<6.25);}
    else if(hash==N::WATER::GET_WATER_HEIGHT){
        if(waterCallFails) return VISE_ERR_UNAVAILABLE;
        *reinterpret_cast<float*>(c->args[2])=waterHeight;c->returns[0]=waterPresent;
    }else if(hash==N::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE){c->returns[0]=1;}
    else if(hash==N::SHAPETEST::GET_SHAPE_TEST_RESULT){
        *reinterpret_cast<int32_t*>(c->args[1])=roofHit?1:0;
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[2])={};
        *reinterpret_cast<vise::game::AlignedVec3*>(c->args[3])={};
        *reinterpret_cast<vise::NativeHandle*>(c->args[4])={};
        c->returns[0]=2;
    }else if(hash==N::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD){
        ++probes;CHECK(c->arg_count==4);
        CHECK(c->args[3]%16==0); // normal output must be SIMD-aligned
        if(groundReady){
            *reinterpret_cast<float*>(c->args[2])=42.f;
            *reinterpret_cast<vise::game::AlignedVec3*>(c->args[3])={0,0,normalZ,0};
            c->returns[0]=1;
        }
    }else if(hash==N::MAP::BLIP_ADD_FOR_COORDS){
        CHECK(c->arg_count==3);
        CHECK(c->args[0]==0xFA79D23Fu); // Require a drawable stock map style, not DEBUG_PINK.
        if(failedCreationsRemaining>0){--failedCreationsRemaining;return VISE_OK;}
        ++creations;c->returns[0]=static_cast<uint64_t>(creations);
    }else if(hash==N::MAP::DOES_BLIP_EXIST){c->returns[0]=1;}
    else if(hash==N::MAP::SET_BLIP_COORDS){++updates;}
    else{++unexpectedCalls;return VISE_ERR_NOT_SUPPORTED;}
    return VISE_OK;
}
}
int main(){
    for(std::size_t i=0;i<tft::regions.size();++i)
        CHECK(tft::region_at(tft::regions[i].x,tft::regions[i].y)==i);
    CHECK(tft::region_at(50000,0)==tft::no_region);
    CHECK(tft::region_at(std::numeric_limits<double>::quiet_NaN(),0)==tft::no_region);
    // Every in-bounds grid sample maps to one region.
    for(int x=-10000;x<=4500;x+=650)
        for(int y=-8500;y<=10500;y+=650) CHECK(tft::region_at(x,y)<6);
    vise_host_api_v1 api{};
    api.size=sizeof(api);api.abi_major=1;api.abi_minor=1;
    api.register_tick=register_tick;api.unregister_tick=unregister_tick;
    api.query_capability=capability;api.invoke_native=invoke;
    vise_plugin_info_v1 info{};
    CHECK(vise_plugin_init(nullptr,&info)==VISE_ERR_ABI_MISMATCH);
    CHECK(vise_plugin_init(&api,&info)==VISE_OK);
    CHECK(info.abi_minor==1&&registeredTick!=nullptr);
    CHECK(showAllMarkers); // This build defaults to testing visibility.
    showAllMarkers=false; // Verify the normal discovery mode first.
    statePath=std::filesystem::current_path()/"native-test-progress.ini";
    unlocked.fill(false);
    registeredTick(registeredUser,.5);
    CHECK(unlocked[0]&&creations==0&&!safePositions[0]&&probes>0);
    groundReady=true;
    for(int i=0;i<6;++i) registeredTick(registeredUser,.5);
    CHECK(safePositions[0]&&safePositions[0]->z==42.f&&creations==1);
    // Physical checks remain mandatory; road and navmesh data are irrelevant.
    auto resolve=[&](){return tft::resolve_marker(native,0,0);};
    CHECK(resolve());
    waterPresent=true;CHECK(!resolve());waterPresent=false;
    interiorId=99;outside=false;CHECK(!resolve());outside=true;CHECK(resolve());interiorId=0;
    outside=false;CHECK(!resolve());outside=true;
    roofHit=true;CHECK(!resolve());roofHit=false;
    normalZ=.5f;CHECK(!resolve());normalZ=1.f;
    waterCallFails=true;CHECK(!resolve());waterCallFails=false;
    navReady=false;roadReady=false;CHECK(resolve());navReady=true;roadReady=true;
    unlocked.fill(false);load_state();CHECK(unlocked[0]&&!unlocked[1]);
    switching=true;position={tft::regions[1].x,tft::regions[1].y,5};
    registeredTick(registeredUser,.5);CHECK(!unlocked[1]);
    switching=false;for(int i=0;i<12;++i) registeredTick(registeredUser,.5);CHECK(unlocked[1]&&creations==2);
    // Testing mode exposes all six without marking the other regions discovered.
    showAllMarkers=true;
    dirty=true;
    position={50000,50000,5};
    for(int i=0;i<12;++i) registeredTick(registeredUser,.5);
    CHECK(creations==6);
    for(std::size_t i=2;i<unlocked.size();++i) CHECK(!unlocked[i]);
    registeredTick(registeredUser,.5);CHECK(creations==6); // No duplicate markers.
    showAllMarkers=false;unlocked.fill(false);load_state();
    CHECK(showAllMarkers&&unlocked[0]&&unlocked[1]&&!unlocked[2]);
    // A transient zero handle must retry without duplicating the other five.
    blips.fill(0);failedCreationsRemaining=1;
    registeredTick(registeredUser,.5);CHECK(creations==11&&blips[0]==0);
    registeredTick(registeredUser,.5);CHECK(creations==12&&blips[0]!=0);
    registeredTick(registeredUser,.5);CHECK(creations==12);
    // Remote area loading restores focus and does not hijack someone else's focus.
    sceneStarts=0;
    safePositions[0].reset();placementStates[0]={};probeIndex=0;
    showAllMarkers=false;unlocked.fill(false);unlocked[0]=true;
    groundReady=false;registeredTick(registeredUser,.5);
    CHECK(activeScene==0&&fakeScene&&fakeFocus&&ownsFocus&&sceneStarts==1);
    groundReady=true;registeredTick(registeredUser,.5);registeredTick(registeredUser,.5);
    CHECK(safePositions[0]&&activeScene==tft::no_region&&!fakeFocus&&!fakeScene&&!ownsFocus);
    safePositions[0].reset();placementStates[0]={};probeIndex=0;
    groundReady=false;fakeFocus=true;registeredTick(registeredUser,.5);
    CHECK(activeScene==tft::no_region&&sceneStarts==1&&fakeFocus&&!ownsFocus);
    fakeFocus=false;groundReady=true;
    // Persisted positions restore markers without streaming six remote regions again.
    safePositions[0]=tft::resolve_marker(native,0,0);CHECK(safePositions[0]);CHECK(save_state());
    safePositions.fill(std::nullopt);load_state();
    for(const auto& p:safePositions) CHECK(p.has_value());
    showAllMarkers=true;roadReady=false;sceneStarts=0;placementCooldown=0;
    for(int i=0;i<6;++i) registeredTick(registeredUser,.5);
    CHECK(sceneStarts==0);
    // A fixed Grassrivers coordinate overrides stale caches, including valid
    // old positions; the other five positions and discovery flags survive.
    const auto grassOld=*safePositions[4];
    safePositions[4]=vise::Vec3{-4101.79199f,-2265.50537f,31.9658833f};CHECK(save_state());
    safePositions.fill(std::nullopt);load_state();CHECK(!safePositions[4]);
    for(size_t i=0;i<6;++i) if(i!=4) CHECK(safePositions[i]);
    const auto newGrass=tft::resolve_marker(native,4,0);CHECK(newGrass);
    CHECK(newGrass->x==-4069.625f&&newGrass->y==-2362.625f);
    safePositions[4]=*newGrass;CHECK(save_state());safePositions.fill(std::nullopt);load_state();
    CHECK(safePositions[4]&&safePositions[4]->x==-4069.625f&&safePositions[4]->y==-2362.625f);
    (void)grassOld;
    // A blocked anchor may move only within the user-approved 8m radius.
    interiorNearGrass=true;CHECK(!tft::resolve_marker(native,4,0));
    const auto nearby=tft::resolve_marker(native,4,17);CHECK(nearby);
    CHECK(tft::distance_sq(*nearby,{-4069.625f,-2362.625f,nearby->z})<=64.001);
    safePositions[4]=nearby;CHECK(save_state());safePositions.fill(std::nullopt);load_state();CHECK(safePositions[4]);
    interiorNearGrass=false;
    // Map selection must be processed before player queries while paused.
    pauseValue=true;mapWaypoint=true;mapPoint=*safePositions[0];
    registeredTick(registeredUser,.5);CHECK(mapCloseCalls==1&&!pauseValue);
    travel=tft::Travel{};travel.bind(host,&transition);mapWaypoint=false;
    CHECK(unexpectedCalls==0);
    vise_plugin_shutdown(&api);CHECK(registeredTick==nullptr);
    std::cout<<"Passed native region, ABI, persistence, ground/water/interior/roof validation, markers and shutdown checks\n";
}


