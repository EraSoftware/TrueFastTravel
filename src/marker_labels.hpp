#pragma once
#include <vise_game.hpp>
#include <vise_game_ui.hpp>
#include "regions.hpp"
#include <algorithm>

namespace tft {
// Stable names are text keys, independent of transient game blip handles.
inline constexpr std::array<const char*,regions.size()> markerNames{{
    "travelmark01","travelmark02","travelmark03","travelmark04","travelmark05","travelmark06"
}};
class MarkerLabels {
public:
    static uint32_t key(std::size_t i){return vise::game::joaat32(markerNames[i]);}
    void prepare(const vise_gameui_api_v1* ui,double dt,vise::Host host={}){
        if(std::all_of(registered_.begin(),registered_.end(),[](bool value){return value;})) return;
        if(!ui||!ui->available) return;
        retry_=std::max(0.,retry_-dt);
        if(retry_>0) return;
        retry_=5.;
        if(ui->size<offsetof(vise_gameui_api_v1,text_set)+sizeof(ui->text_set)||!ui->text_set){
            if(!warned_){
                warned_=true;host.log(VISE_LOG_WARN,"TrueFastTravel Travel Point labels unavailable: UI table lacks text_set");
            }
            return;
        }
        for(std::size_t i=0;i<registered_.size();++i)
            if(!registered_[i]) registered_[i]=ui->text_set(ui->ctx,key(i),"Travel Point")==VISE_OK;
        if(std::all_of(registered_.begin(),registered_.end(),[](bool value){return value;}))
            host.log(VISE_LOG_INFO,"TrueFastTravel labels registered: travelmark01 through travelmark06 -> Travel Point");
    }
    bool apply(const vise::game::NativeInvoker& native,std::size_t i,int32_t handle) const {
        // The installed VISE compatibility layer uses this exact two-cell form.
        return registered_[i]&&native.invoke_void(vise::natives::MAP::_BLIP_SET_TEXT_BY_HASH,handle,key(i));
    }
private:
    std::array<bool,regions.size()> registered_{};
    double retry_=0;
    bool warned_=false;
};
}
