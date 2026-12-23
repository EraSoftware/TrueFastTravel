#include <Windows.h>
#include <vise_game.hpp>
#include "regions.hpp"
#include "placement.hpp"
#include "travel.hpp"
#include "version.hpp"
#include "map_close.hpp"
#include "marker_icon.hpp"
#include "marker_labels.hpp"
#include "map_action.hpp"
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <sstream>
#include <iomanip>

namespace {
vise::Host host;
vise::game::NativeInvoker native;
vise_handle_t tickHandle{};
vise_handle_t hudHandle{};
tft::Transition transition;
tft::MapCloser mapCloser;
tft::MapAction mapAction;
tft::Artwork loadingArtwork;
bool artworkStatusLogged=false,canvasStatusLogged=false;
std::filesystem::path statePath;
std::array<bool,tft::regions.size()> unlocked{};
std::array<int32_t,tft::regions.size()> blips{};
std::array<std::optional<vise::Vec3>,tft::regions.size()> safePositions{};
std::array<unsigned,tft::regions.size()> placementAttempts{};
std::array<tft::PlacementState,tft::regions.size()> placementStates{};
std::array<unsigned,tft::regions.size()> candidateWaits{};
std::size_t activeScene=tft::no_region;
unsigned sceneTicks=0;
bool ownsFocus=false;
double placementCooldown=0;
tft::Travel travel;
vise_gameui_api_v1 gameUi{};

void bind_game_ui(){
    if(gameUi.available) return;
    using GetApi=int(VISE_CALL*)(void*,uint32_t);
    const auto module=GetModuleHandleW(L"vise_core.dll");
    if(!module) return;
    const auto get=reinterpret_cast<GetApi>(GetProcAddress(module,"vise_core_get_gameui_api"));
    vise_gameui_api_v1 api{};
    if(get&&get(&api,sizeof(api))&&api.version==VISE_GAMEUI_API_VERSION&&api.available&&
        api.size>=offsetof(vise_gameui_api_v1,page_poll)+sizeof(api.page_poll)){
        gameUi=api;
        host.log(VISE_LOG_INFO,"TrueFastTravel native confirmation UI ready");
    }
}
double elapsed=0;
double mapObservationAge=0;
bool dirty=false;
bool showAllMarkers=true; // Testing build: visibility is independent of discovery.
std::size_t probeIndex=0;
int moduleAnchor=0;
tft::MarkerIcon markerIcon;
tft::MarkerLabels markerLabels;
std::array<bool,tft::regions.size()> customIconApplied{};
std::array<bool,tft::regions.size()> markerLabelApplied{};
std::array<unsigned,tft::regions.size()> markerAttempts{};
bool tickLogged=false;
std::array<std::string,tft::regions.size()> lastPlacementReason{};

std::filesystem::path default_state_path(){
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&moduleAnchor),&module)) return {};
    std::wstring path(32768,L'\0');
    const DWORD n=GetModuleFileNameW(module,path.data(),static_cast<DWORD>(path.size()));
    if(n==0||n>=path.size()) return {};
    path.resize(n);
    return std::filesystem::path(path).parent_path()/L"TrueFastTravel.ini";
}

void load_state(){
    std::ifstream file(statePath);
    std::string line;
    bool cacheVersion=false,cacheBuild=false;
    tft::Positions cached{};
    while(std::getline(file,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line=="show_all_markers=0") showAllMarkers=false;
        if(line=="show_all_markers=1") showAllMarkers=true;
        if(line=="cache_version=1") cacheVersion=true;
        if(line=="cache_build=1.0.2.1") cacheBuild=true;
        for(std::size_t i=0;i<tft::regions.size();++i)
            if(line==std::string(tft::regions[i].id)+"=1") unlocked[i]=true;
        for(std::size_t i=0;i<tft::regions.size();++i){
            const auto key=std::string(tft::regions[i].id)+".position=";
            if(!line.starts_with(key)) continue;
            std::istringstream parser(line.substr(key.size()));
            vise::Vec3 p{};
            if(parser>>p.x>>p.y>>p.z){
                parser>>std::ws;
                const auto& r=tft::regions[i];
                if(parser.eof()&&vise::game::is_finite(p)&&p.z>=-1000&&p.z<=3000&&
                    tft::region_at(p.x,p.y)==i&&tft::distance_sq(p,{r.x,r.y,p.z})<=2000.*2000.) cached[i]=p;
            }
        }
    }
    if(cacheVersion&&cacheBuild){
        for(std::size_t i=0;i<cached.size();++i) if(cached[i]){
            const auto hint=tft::searchSeeds[i];
            if(hint.exact&&tft::distance_sq(*cached[i],{hint.x,hint.y,cached[i]->z})>
                static_cast<double>(hint.maxAdjustment)*hint.maxAdjustment+.001){dirty=true;continue;}
            safePositions[i]=cached[i];
            host.log(VISE_LOG_INFO,std::string("TrueFastTravel restored validated marker cache: ")+tft::regions[i].name);
        }
    }
}

bool save_state(){
    if(statePath.empty()) return false;
    auto temp=statePath;temp+=L".tmp";
    {
        std::ofstream file(temp,std::ios::binary|std::ios::trunc);
        if(!file) return false;
        file<<"; TrueFastTravel settings and visited-region progress\n[testing]\n"
            <<"show_all_markers="<<(showAllMarkers?1:0)<<"\n\n[unlocked]\n";
        for(std::size_t i=0;i<tft::regions.size();++i)
            file<<tft::regions[i].id<<'='<<(unlocked[i]?1:0)<<'\n';
        file<<"\n[positions]\ncache_version=1\ncache_build=1.0.2.1\n"<<std::setprecision(9);
        for(std::size_t i=0;i<safePositions.size();++i) if(safePositions[i]){
            const auto p=*safePositions[i];
            file<<tft::regions[i].id<<".position="<<p.x<<' '<<p.y<<' '<<p.z<<'\n';
        }
        file.flush();
        if(!file) return false;
    }
    return MoveFileExW(temp.c_str(),statePath.c_str(),
        MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
}

void update_markers(vise::Vec3 player){
    (void)player;
    const auto i=activeScene!=tft::no_region?activeScene:probeIndex++%tft::regions.size();
    const auto& r=tft::regions[i];
    if((showAllMarkers||unlocked[i])&&!safePositions[i]){
        const char* reason="unspecified";
        safePositions[i]=tft::resolve_marker(native,i,placementAttempts[i]++,&reason,&placementStates[i]);
        if(!safePositions[i]){
            const std::string_view why(reason);
            if(placementStates[i].candidate){
                const bool waiting=why.starts_with("candidate retained")||why.starts_with("ground missing")||
                    why.find("unavailable")!=std::string_view::npos;
                if(!waiting||++candidateWaits[i]>6){placementStates[i]={};candidateWaits[i]=0;}
            }
            // Resolve remote terrain in a bounded scene. Do not replace another
            // owner's explicit scene/focus. Restore player focus after our batch.
            if(activeScene==tft::no_region&&why.find("unavailable")!=std::string_view::npos){
                const auto busy=native.try_call<bool>(vise::natives::STREAMING::IS_LOAD_SCENE_ACTIVE);
                const auto focused=native.try_call<bool>(vise::natives::STREAMING::_IS_FOCUS_SET);
                if(busy&&!*busy&&focused&&!*focused){
                    const auto hint=tft::searchSeeds[i];
                    const auto streaming=vise::game::Streaming(native);
                    if(streaming.set_focus_pos_and_vel({hint.x,hint.y,50.f})){
                        ownsFocus=true;
                    }
                    if(ownsFocus&&streaming.load_scene_start_sphere({hint.x,hint.y,50.f},400.f)){
                        activeScene=i;sceneTicks=0;
                        host.log(VISE_LOG_INFO,std::string("TrueFastTravel loading terrain validation area: ")+r.name);
                    }else if(ownsFocus){
                        streaming.clear_focus();ownsFocus=false;
                    }
                }
            }
        }
        if(safePositions[i]){
            dirty=true;
            const auto p=*safePositions[i];
            host.log(VISE_LOG_INFO,std::string("TrueFastTravel outdoor ground position: ")+r.name+
                " x="+std::to_string(p.x)+" y="+std::to_string(p.y)+" z="+std::to_string(p.z));
        }else if(lastPlacementReason[i]!=reason||placementAttempts[i]%20==0){
            lastPlacementReason[i]=reason;
            host.log(VISE_LOG_INFO,std::string("TrueFastTravel placement pending: ")+r.name+
                "; rejected: "+lastPlacementReason[i]+"; requires dry outdoor ground; road requirement disabled");
        }
    }
    if(activeScene!=tft::no_region&&(safePositions[activeScene]||++sceneTicks>=16)){
        vise::game::Streaming(native).load_scene_stop();activeScene=tft::no_region;sceneTicks=0;
        if(ownsFocus){vise::game::Streaming(native).clear_focus();ownsFocus=false;}
    }
    vise::game::Map map(native);
    for(std::size_t index=0;index<tft::regions.size();++index){
        if(!showAllMarkers&&!unlocked[index]) continue;
        if(!safePositions[index]) continue; // Never show an unvalidated center-point fallback.
        if(blips[index]!=0){
            const auto exists=native.try_call<bool>(vise::natives::MAP::DOES_BLIP_EXIST,blips[index]);
            if(!exists) continue; // A failed query is not evidence that a marker was deleted.
            if(*exists){
                if(markerIcon.ready()&&!customIconApplied[index]){
                    customIconApplied[index]=map.set_blip_sprite(blips[index],markerIcon.sprite(),false);
                }
                if(!markerLabelApplied[index])
                    markerLabelApplied[index]=markerLabels.apply(native,index,blips[index]);
                continue;
            }
        }
        const auto& point=tft::regions[index];
        const auto created=native.try_call<int32_t>(vise::natives::MAP::BLIP_ADD_FOR_COORDS,
            markerIcon.style(),*safePositions[index]);
        ++markerAttempts[index];
        blips[index]=created.value_or(0);
        if(blips[index]!=0){
            customIconApplied[index]=markerIcon.ready();
            markerLabelApplied[index]=markerLabels.apply(native,index,blips[index]);
            host.log(VISE_LOG_INFO,std::string("TrueFastTravel marker created: ")+tft::markerNames[index]+" ("+point.name+")"+
                " handle="+std::to_string(blips[index])+" style="+
                (markerIcon.ready()?"TrueFastTravel.RoadSign":"BLIP_STYLE_SAFEHOUSE")+
                " x="+std::to_string(safePositions[index]->x)+" y="+std::to_string(safePositions[index]->y));
        }else if(markerAttempts[index]==1||markerAttempts[index]%20==0){
            host.log(VISE_LOG_WARN,std::string("TrueFastTravel marker pending: ")+point.name+
                (created?" (native returned handle 0)":" (native invocation failed)")+
                " attempts="+std::to_string(markerAttempts[index]));
        }
    }
}

void VISE_CALL on_hud(void*,const vise_draw_api_v1* api){
    try{mapCloser.frame(host,mapAction.pending());mapAction.report();}catch(...){}
    tft::Transition::draw(&transition,api);
    transition.confirmation.draw(api);
}

void VISE_CALL on_tick(void*,double dt){
    try{
        if(!std::isfinite(dt)||dt<0) return;
        transition.tick(native,gameUi.available?&gameUi:nullptr,host);
        transition.confirmation.prepare(gameUi.available?&gameUi:nullptr);
        if(!artworkStatusLogged&&loadingArtwork.state.load()>=tft::Artwork::ready){
            artworkStatusLogged=true;
            host.log(VISE_LOG_INFO,loadingArtwork.state.load()==tft::Artwork::ready?
                "TrueFastTravel artwork ready: "+std::to_string(loadingArtwork.images.size())+" clean images; "+
                    std::to_string(loadingArtwork.upscaled)+" upscaled in memory":
                "TrueFastTravel artwork fallback: "+loadingArtwork.reason);
        }
        if(!canvasStatusLogged&&transition.canvasState.load()!=0){
            canvasStatusLogged=true;
            host.log(VISE_LOG_INFO,transition.canvasState.load()>0?
                "TrueFastTravel loading artwork uploaded and drawn over opaque cover":
                "TrueFastTravel artwork canvas failed; opaque cover retained");
        }
        elapsed+=dt;
        if(!mapAction.pending()&&elapsed<(travel.busy()?0.05:0.5)) return;
        const double step=elapsed;
        elapsed=0;
        if(!native.ready()) return;
        // Pause-menu scripts can have no player resource container. Observe map
        // waypoints before asking for a player entity, so those checks cannot
        // prevent automatic map close. Confirmation still validates the player
        // after the actual pause state clears.
        auto mapPaused=tft::pause_menu_open(host);
        if(!mapPaused) mapPaused=native.try_call<bool>(vise::natives::MISC::_GET_PAUSE_STATE_FLAGS);
        if(mapPaused&&*mapPaused&&(travel.phase()==tft::Travel::Phase::idle||travel.phase()==tft::Travel::Phase::close_map)){
            mapObservationAge+=step;
            if(mapObservationAge>=3){
                mapObservationAge=0;
                const auto waypointActive=native.try_call<bool>(vise::natives::MAP::IS_WAYPOINT_ACTIVE);
                host.log(VISE_LOG_INFO,std::string("TrueFastTravel pause-map observer: waypoint ")+                    (!waypointActive?"query unavailable":(*waypointActive?"active":"inactive")));
            }
            bind_game_ui();
            travel.tick(step,{}, {},safePositions,blips,unlocked,showAllMarkers,
                gameUi.available?&gameUi:nullptr,activeScene!=tft::no_region,mapAction.take());
            mapAction.publish(blips,unlocked,showAllMarkers,travel.busy(),travel.needs_direct_map_close());
            return;
        }
        const auto switching=native.try_call<bool>(vise::natives::STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS);
        if(!switching||*switching){
            if(travel.busy()) travel.cancel(gameUi.available?&gameUi:nullptr,"Fast travel cancelled: player switch");
            if(activeScene!=tft::no_region){
                vise::game::Streaming(native).load_scene_stop();activeScene=tft::no_region;sceneTicks=0;
                if(ownsFocus){vise::game::Streaming(native).clear_focus();ownsFocus=false;}
            }
            return;
        }
        const auto ped=native.try_call<vise::NativeHandle>(vise::natives::PLAYER::PLAYER_PED_ID);
        if(!ped||!ped->valid()){
            if(travel.busy()) travel.cancel(gameUi.available?&gameUi:nullptr,"Fast travel cancelled: player unavailable");
            return;
        }
        const auto pos=native.try_call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_COORDS,*ped,true);
        if(!pos||!vise::game::is_finite(*pos)){
            if(travel.busy()) travel.cancel(gameUi.available?&gameUi:nullptr,"Fast travel cancelled: player position unavailable");
            return;
        }
        if(!tickLogged){
            tickLogged=true;
            host.log(VISE_LOG_INFO,"TrueFastTravel gameplay tick active: x="+
                std::to_string(pos->x)+" y="+std::to_string(pos->y)+
                (showAllMarkers?"; testing visibility ON":"; discovery visibility ON"));
        }
        const auto region=tft::region_at(pos->x,pos->y);
        if(region!=tft::no_region&&!unlocked[region]){
            unlocked[region]=true;dirty=true;
            host.log(VISE_LOG_INFO,std::string("TrueFastTravel unlocked: ")+tft::regions[region].name);
        }
        if(dirty){
            if(save_state()) dirty=false;
            else host.log(VISE_LOG_WARN,"TrueFastTravel: progress save failed; will retry");
        }
        bind_game_ui();
        markerIcon.prepare(gameUi.available?&gameUi:nullptr,host,step);
        markerLabels.prepare(gameUi.available?&gameUi:nullptr,step,host);
        mapAction.prepare(host,gameUi.available?&gameUi:nullptr,step);
        const bool wasTravelling=travel.busy();
        travel.tick(step,*ped,*pos,safePositions,blips,unlocked,showAllMarkers,
            gameUi.available?&gameUi:nullptr,activeScene!=tft::no_region,mapAction.take());
        mapAction.publish(blips,unlocked,showAllMarkers,travel.busy(),travel.needs_direct_map_close());
        mapCloser.publish(safePositions,blips,unlocked,showAllMarkers,travel.blocks_map_close());
        if(travel.busy()){
            // Stop only our background validation scene before travel takes ownership.
            if(activeScene!=tft::no_region){
                vise::game::Streaming(native).load_scene_stop();activeScene=tft::no_region;sceneTicks=0;
                if(ownsFocus){vise::game::Streaming(native).clear_focus();ownsFocus=false;}
            }
            return;
        }
        if(wasTravelling) placementCooldown=15.;
        else placementCooldown=std::max(0.,placementCooldown-step);
        if(placementCooldown<=0) update_markers(*pos);
        mapAction.publish(blips,unlocked,showAllMarkers,travel.busy(),travel.needs_direct_map_close());
    }catch(...){host.log(VISE_LOG_ERROR,"TrueFastTravel: tick failed; will retry");}
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api,vise_plugin_info_v1* info){
    // We only use the ABI 1.1 prefix, even though the pinned SDK has newer slots.
    constexpr auto required=offsetof(vise_host_api_v1,resolve_native_name)+
        sizeof(vise_host_api_v1::resolve_native_name);
    if(!api||!info||api->abi_major!=1||api->abi_minor<1||api->size<required)
        return VISE_ERR_ABI_MISMATCH;
    if(!api->register_tick||!api->unregister_tick||!api->invoke_native||!api->query_capability)
        return VISE_ERR_NOT_SUPPORTED;
    *info={sizeof(*info),1,1,vise::view("TrueFastTravel"),vise::view(tft::version),vise::view("EraSoftware")};
    try{
        host=vise::Host(api);native.bind(api);
        transition.hide();transition.available.store(false);
        hudHandle={};
        travel=tft::Travel{};travel.bind(host,&transition);gameUi={};
        unlocked.fill(false);blips.fill(0);safePositions.fill(std::nullopt);placementAttempts.fill(0);
        elapsed=0;mapObservationAge=0;probeIndex=0;dirty=false;showAllMarkers=true;
        markerAttempts.fill(0);tickLogged=false;lastPlacementReason.fill({});
        markerIcon=tft::MarkerIcon{};customIconApplied.fill(false);
        markerLabels=tft::MarkerLabels{};markerLabelApplied.fill(false);
        placementStates.fill({});candidateWaits.fill(0);activeScene=tft::no_region;sceneTicks=0;ownsFocus=false;placementCooldown=0;
        statePath=default_state_path();load_state();
        transition.artwork=&loadingArtwork;artworkStatusLogged=false;canvasStatusLogged=false;
        const auto status=host.register_tick(on_tick,nullptr,&tickHandle);
        if(status!=VISE_OK) return status;
        if(host.register_hud(on_hud,nullptr,&hudHandle)==VISE_OK){
            transition.available.store(true);
            if(!statePath.empty()) loadingArtwork.start(statePath.parent_path());
        }else host.log(VISE_LOG_WARN,"TrueFastTravel: loading-screen overlay unavailable; travel will stay disabled");
        host.log(VISE_LOG_INFO,showAllMarkers?
            "TrueFastTravel 0.2.0 loaded: testing visibility; opaque loading cover; road requirement disabled":
            "TrueFastTravel 0.2.0 loaded: discovery visibility; opaque loading cover; road requirement disabled");
        return VISE_OK;
    }catch(...){return VISE_ERR_INTERNAL;}
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*){
    // Shutdown is not a game script tick: do not invoke game natives here.
    if(tickHandle.id!=0){host.unregister_tick(tickHandle);tickHandle={};}
    mapAction.stop(host);
    transition.hide();
    if(hudHandle.id!=0){host.unregister_hud(hudHandle);hudHandle={};}
    mapCloser.stop();
    loadingArtwork.stop();
    if(dirty){try{save_state();}catch(...){}}
}
