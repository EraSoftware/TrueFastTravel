#pragma once
#include <vise_game_ui.hpp>
#include <vise_builtins.hpp>
#include "placement.hpp"
#include "transition.hpp"
#include "pause_menu.hpp"
#include <string>

namespace tft {
using Positions=std::array<std::optional<vise::Vec3>,regions.size()>;
class Travel {
public:
    enum class Phase {idle,close_map,confirm,resume,cover,loading,settling,cleanup};
    void bind(vise::Host host,Transition* transition=nullptr) noexcept {host_=host;native_.bind(host);transition_=transition;}
    bool busy() const noexcept {return phase_!=Phase::idle;}
    bool blocks_map_close() const noexcept {return phase_==Phase::cover||phase_==Phase::loading||phase_==Phase::settling||phase_==Phase::cleanup;}
    Phase phase() const noexcept {return phase_;}
    bool needs_direct_map_close() const noexcept {return direct_&&phase_==Phase::close_map;}
    void cancel(const vise_gameui_api_v1* ui,const char* reason){
        if(page_&&ui&&ui->page_close&&ui->page_close(ui->ctx,page_)==VISE_OK) page_=0;
        if(!page_&&transition_) transition_->confirmation.hide();
        if(scene_&&native_.invoke_void(vise::natives::STREAMING::LOAD_SCENE_STOP)) scene_=false;
        if(focus_&&native_.invoke_void(vise::natives::STREAMING::CLEAR_FOCUS)) focus_=false;
        if(frozen_&&native_.invoke_void(vise::natives::ENTITY::FREEZE_ENTITY_POSITION,ped_,false)) frozen_=false;
        phase_=page_||scene_||focus_||frozen_?Phase::cleanup:Phase::idle;age_=0;ready_=0;
        direct_=false;
        if(phase_==Phase::idle&&transition_) transition_->hide();
        if(reason&&*reason) message(ui,reason);
    }
    void tick(double dt,vise::NativeHandle player,vise::Vec3 current,const Positions& positions,
        const std::array<int32_t,regions.size()>& markers,const std::array<bool,regions.size()>& unlocked,
        bool testing,const vise_gameui_api_v1* ui,bool placementActive,std::size_t requested=no_region){
        using namespace vise;
        namespace N=vise::natives;
        if(!std::isfinite(dt)||dt<0) return;
        age_+=dt;
        if(phase_==Phase::cleanup){cancel(ui,"");return;}
        if(phase_==Phase::cover||phase_==Phase::loading||phase_==Phase::settling){
            if(!positions[index_]||markers[index_]==0||(!testing&&!unlocked[index_])){
                cancel(ui,"Fast travel cancelled: marker unavailable");return;
            }
            if(player!=ped_){cancel(ui,"Fast travel cancelled: player changed");return;}
            const auto dead=native_.try_call<bool>(N::ENTITY::IS_ENTITY_DEAD,player);
            if(!dead||*dead){cancel(ui,"Fast travel cancelled: player unavailable");return;}
            if(phase_==Phase::cover){
                if(age_>=3){cancel(ui,"Fast travel cancelled: loading screen unavailable");return;}
                if(!transition_||!transition_->presented.load()) return;
                host_.log(VISE_LOG_INFO,"TrueFastTravel loading screen presented before streaming change");
                // The origin remains untouched until a loading frame has actually drawn.
                const auto scene=native_.try_call<bool>(N::STREAMING::IS_LOAD_SCENE_ACTIVE);
                const auto focus=native_.try_call<bool>(N::STREAMING::_IS_FOCUS_SET);
                if(!scene||*scene||!focus||*focus){cancel(ui,"Fast travel unavailable while another scene is loading");return;}
                if(!native_.invoke_void(N::ENTITY::FREEZE_ENTITY_POSITION,ped_,true)){cancel(ui,"Could not prepare fast travel");return;}
                frozen_=true;
                const vise::game::Streaming streaming(native_);
                if(!streaming.set_focus_pos_and_vel(destination_)){cancel(ui,"Could not load fast travel destination");return;}
                focus_=true;
                if(!streaming.load_scene_start_sphere(destination_,350.f)){cancel(ui,"Could not stream fast travel destination");return;}
                scene_=true;phase_=Phase::loading;age_=0;ready_=0;destinationReason_.clear();sceneReadyLogged_=false;
                native_.invoke_void(N::STREAMING::REQUEST_COLLISION_AT_COORD,destination_);
                message(ui,(std::string("Travelling to ")+regions[index_].name).c_str());return;
            }
            if(phase_==Phase::settling){
                native_.invoke_void(N::STREAMING::REQUEST_COLLISION_AT_COORD,destination_);
                const auto loaded=native_.try_call<bool>(N::STREAMING::IS_LOAD_SCENE_LOADED);
                const auto collision=native_.try_call<bool>(N::ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION,destination_);
                ready_=loaded&&*loaded&&collision&&*collision?ready_+1:0;
                if((age_>=3.&&ready_>=3)||age_>=20.){
                    host_.log(VISE_LOG_INFO,"TrueFastTravel arrival warm-up finished after "+std::to_string(age_)+" seconds");
                    const bool clearWaypoint=!direct_;
                    cancel(ui,"");if(clearWaypoint) native_.invoke_void(N::MAP::SET_WAYPOINT_OFF);
                    message(ui,(std::string("Arrived in ")+regions[index_].name).c_str());
                }
                return;
            }
            if(age_>=30){
                cancel(ui,destinationReason_.empty()?"Fast travel cancelled: destination did not load":
                    (std::string("Fast travel cancelled: ")+destinationReason_).c_str());return;
            }
            native_.invoke_void(N::STREAMING::REQUEST_COLLISION_AT_COORD,destination_);
            const auto loaded=native_.try_call<bool>(N::STREAMING::IS_LOAD_SCENE_LOADED);
            const auto collision=native_.try_call<bool>(N::ENTITY::HAS_COLLISION_LOADED_AROUND_POSITION,destination_);
            if(!collision||!*collision){ready_=0;return;}
            // Dense city scenes may never mark the entire sphere complete while
            // the destination itself already has physical collision and ground.
            // Move under cover only after stable collision + physical validation;
            // retain the scene during arrival to finish streaming around the player.
            if((!loaded||!*loaded)&&age_<5.){ready_=0;return;}
            if(++ready_<3||age_<1.5) return;
            if(!sceneReadyLogged_){
                sceneReadyLogged_=true;
                host_.log(VISE_LOG_INFO,"TrueFastTravel destination collision ready after "+std::to_string(age_)+" seconds");
            }
            const char* why="ground unavailable";
            const auto safe=ground_destination(native_,destination_,&why);
            if(!safe){
                if(destinationReason_!=why){
                    destinationReason_=why;
                    host_.log(VISE_LOG_INFO,"TrueFastTravel destination pending: "+destinationReason_);
                }
                return;
            }
            destination_=*safe;
            const vise::game::Entity entity(native_,player);
            if(!entity.set_coords({safe->x,safe->y,safe->z+.4f})){
                cancel(ui,"Fast travel failed: player could not be moved");return;
            }
            entity.set_velocity({0,0,0});
            // Natural player streaming takes over immediately after relocation.
            if(focus_&&native_.invoke_void(N::STREAMING::CLEAR_FOCUS)) focus_=false;
            host_.log(VISE_LOG_INFO,std::string("TrueFastTravel moved player to ")+regions[index_].name+
                " x="+std::to_string(safe->x)+" y="+std::to_string(safe->y));
            phase_=Phase::settling;age_=0;ready_=0;return;
        }

        if(phase_==Phase::idle&&requested<positions.size()&&positions[requested]&&markers[requested]&&
            (testing||unlocked[requested])){
            index_=requested;destination_=*positions[index_];direct_=true;
            phase_=Phase::close_map;age_=0;mapCloseRequested_=false;
            host_.log(VISE_LOG_INFO,std::string("TrueFastTravel direct map action: ")+regions[index_].name);
        }
        bool changed=false;
        std::optional<Vec3> waypoint;
        if(!direct_){
            const auto active=native_.try_call<bool>(N::MAP::IS_WAYPOINT_ACTIVE);
            if(!active) return;
            if(*active) waypoint=native_.try_call<Vec3>(N::MAP::_GET_WAYPOINT_COORDS);
            if(*active&&(!waypoint||!vise::game::is_finite(*waypoint))) return;
            changed=observed_&&(*active!=lastActive_||
                (waypoint&&xy_distance_sq(*waypoint,lastWaypoint_)>.25));
            observed_=true;lastActive_=*active;
            if(waypoint) lastWaypoint_=*waypoint;
        }

        if(phase_!=Phase::idle){
            if(!positions[index_]||(!testing&&!unlocked[index_])||markers[index_]==0){
                cancel(ui,"Fast travel cancelled: marker unavailable");return;
            }
            if(!direct_&&(!waypoint||xy_distance_sq(*waypoint,destination_)>64)){cancel(ui,"Fast travel cancelled");return;}
            if(age_>60){cancel(ui,"Fast travel confirmation expired");return;}
        }
        if(phase_==Phase::confirm){
            int32_t slot=transition_?transition_->confirmation.choice.exchange(0):0;
            int32_t nativeSlot=0;
            if(!ui||ui->page_poll(ui->ctx,page_,&nativeSlot)!=VISE_OK){cancel(ui,"Fast travel confirmation unavailable");return;}
            if(slot==0)slot=nativeSlot;
            if(slot==0) return;
            if(slot!=1){cancel(ui,"Fast travel cancelled");return;}
            if(ui->page_close(ui->ctx,page_)!=VISE_OK){cancel(ui,"Fast travel confirmation could not close");return;}
            if(transition_) transition_->confirmation.hide();
            page_=0;phase_=Phase::resume;age_=0;return;
        }
        if(phase_==Phase::idle){
            if(!changed||!waypoint) return;
            index_=no_region;
            for(std::size_t i=0;i<positions.size();++i){
                if(markers[i]&&positions[i]&&(testing||unlocked[i])&&xy_distance_sq(*waypoint,*positions[i])<=64){index_=i;break;}
            }
            if(index_==no_region) return;
            destination_=*positions[index_];phase_=Phase::close_map;age_=0;mapCloseRequested_=false;
            host_.log(VISE_LOG_INFO,std::string("TrueFastTravel selected waypoint matched ")+regions[index_].name);
        }
        auto paused=pause_menu_open(host_);
        if(!paused) paused=native_.try_call<bool>(N::MISC::_GET_PAUSE_STATE_FLAGS);
        if(!paused) {cancel(ui,"Fast travel cancelled: map state unavailable");return;}
        if(*paused){
            if(phase_==Phase::close_map){
                if(direct_){
                    // The render watcher can close the map even when usable
                    // script ticks stop, without needing a waypoint change.
                    if(age_>=3) cancel(ui,"Fast travel cancelled: map did not close");
                    return;
                }
                if(!mapCloseRequested_){
                    // VISE's 1.0.2.1 UIApps audit: zero args, boolean return.
                    // This is only reached for a newly selected eligible marker.
                    const auto closed=native_.try_call<bool>(N::UIAPPS::_CLOSE_ALL_UIAPPS);
                    if(!closed||!*closed){cancel(ui,"Fast travel cancelled: could not close the map");return;}
                    mapCloseRequested_=true;age_=0;
                    host_.log(VISE_LOG_INFO,"TrueFastTravel requested map close for selected fast-travel marker");
                }else if(age_>=3){cancel(ui,"Fast travel cancelled: map did not close");}
            }
            return; // Wait for actual resume, never stream while the map is paused.
        }
        if(phase_==Phase::close_map){
            if(!can_travel(player,ui)){cancel(ui,"");return;}
            if(!ui||!ui->page_show||!ui->page_close||!ui->page_poll){cancel(ui,"Fast travel requires the VISE game UI bridge");return;}
            const std::string body=std::string("Fast Traveling to ")+regions[index_].name;
            const char* buttons[]={"Confirm","Deny"};
            if(ui->page_show(ui->ctx,"TrueFastTravel",body.c_str(),buttons,2,0,0,&page_)!=VISE_OK||page_==0){
                cancel(ui,"Could not open fast travel confirmation");return;
            }
            if(transition_) transition_->confirmation.show(regions[index_].name);
            phase_=Phase::confirm;return;
        }
        if(phase_==Phase::resume){
            if(placementActive) return;
            if(!can_travel(player,ui)){cancel(ui,"");return;}
            const auto scene=native_.try_call<bool>(N::STREAMING::IS_LOAD_SCENE_ACTIVE);
            const auto focus=native_.try_call<bool>(N::STREAMING::_IS_FOCUS_SET);
            if(!scene||*scene||!focus||*focus){cancel(ui,"Fast travel unavailable while another scene is loading");return;}
            const auto alreadyFrozen=native_.try_call<bool>(N::ENTITY::_IS_ENTITY_FROZEN,player);
            if(!alreadyFrozen||*alreadyFrozen){cancel(ui,"Fast travel unavailable while the player is frozen");return;}
            ped_=player;
            if(!transition_||!transition_->show()){cancel(ui,"Fast travel requires the VISE loading-screen overlay");return;}
            phase_=Phase::cover;age_=0;ready_=0;
        }
        (void)current;
    }
private:
    bool direct_=false;
    bool mapCloseRequested_=false;
    static double xy_distance_sq(vise::Vec3 a,vise::Vec3 b) noexcept {
        const double x=static_cast<double>(a.x)-b.x,y=static_cast<double>(a.y)-b.y;
        return x*x+y*y;
    }
    bool can_travel(vise::NativeHandle player,const vise_gameui_api_v1* ui){
        const auto dead=native_.try_call<bool>(vise::natives::ENTITY::IS_ENTITY_DEAD,player);
        const auto vehicle=native_.try_call<vise::NativeHandle>(vise::natives::PED::GET_VEHICLE_PED_IS_USING,player,false);
        if(!dead||*dead||!vehicle){message(ui,"Fast travel unavailable right now");return false;}
        if(vehicle->valid()){message(ui,"Exit your vehicle before fast travel");return false;}
        return true;
    }
    void message(const vise_gameui_api_v1* ui,const char* text){
        host_.log(VISE_LOG_INFO,std::string("TrueFastTravel: ")+text);
        uint32_t id=0;
        if(ui&&ui->notice_show&&ui->notice_show(ui->ctx,VISE_GAMEUI_NOTICE_TOAST,"TrueFastTravel",text,0,5,nullptr,0,&id)==VISE_OK) return;
        (void)vise::subtitle::show(host_,text,5000);
    }
    vise::Host host_;
    vise::game::NativeInvoker native_;
    Transition* transition_=nullptr;
    Phase phase_=Phase::idle;
    bool observed_=false,lastActive_=false,scene_=false,focus_=false,frozen_=false;
    vise::Vec3 lastWaypoint_{},destination_{};
    vise::NativeHandle ped_{};
    std::size_t index_=no_region;
    uint64_t page_=0;
    double age_=0;
    unsigned ready_=0;
    std::string destinationReason_;
    bool sceneReadyLogged_=false;
};
}
