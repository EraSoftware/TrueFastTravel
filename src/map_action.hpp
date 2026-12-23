#pragma once
#include "pause_menu.hpp"
#include "regions.hpp"
#include <vise_game.hpp>
#include <vise_game_ui.hpp>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <sstream>
#include <intrin.h>

namespace tft {
// Build 1.0.2.1 normal pause-map action: traced from both route assignment
// and route removal. The controller's selected blip is at +7C, not +980
// (the latter belongs to a different map implementation).
class MapAction {
public:
    static constexpr uint32_t modelVtable=0x061BAE50u;
    static constexpr uint32_t destinationReturn=0x023251CAu;
    static constexpr uint32_t earlyBindingReturn=0x02322F22u;
    static constexpr uint32_t destinationBindingReturn=0x023233DCu;
    static constexpr uint32_t enabledBindingReturn=0x02323434u;
    void publish(const std::array<int32_t,6>& handles,const std::array<bool,6>& unlocked,
        bool testing,bool busy,bool closing=false){
        std::lock_guard lock(mutex_);
        handles_=handles;busy_=busy;
        closing_.store(closing);
        for(size_t i=0;i<6;++i) eligible_[i]=handles[i]!=0&&(testing||unlocked[i]);
    }
    size_t match(int32_t handle){
        std::lock_guard lock(mutex_);
        if(busy_||handle==0) return no_region;
        for(size_t i=0;i<6;++i) if(eligible_[i]&&handles_[i]==handle) return i;
        return no_region;
    }
    bool queue(int32_t handle){
        std::lock_guard lock(mutex_);
        for(size_t i=0;i<handles_.size();++i){
            if(!eligible_[i]||handles_[i]!=handle) continue;
            // Owned actions stay consumed through the script handoff and
            // confirmation. Never send a double press to the GPS handler.
            if(!busy_&&pending_.load()==no_region) pending_.store(i);
            return true;
        }
        return false;
    }
    bool pending() const noexcept {return pending_.load()!=no_region||closing_.load();}
    size_t take(){
        std::lock_guard lock(mutex_);
        const auto request=pending_.exchange(no_region);
        if(request!=no_region) busy_=true; // publish() returns the actual script state.
        return request;
    }
    bool consume_click(void* controller,uintptr_t caller){
        const auto model=reinterpret_cast<uintptr_t>(controller);
        uintptr_t vtable=0;int32_t handle=0;
        if(!enabled_.load()||!menu_read(model,vtable)||vtable!=imageBase_+modelVtable||
            !menu_read(model+0x7C,handle)||!handle) return false;
        // The normal map dispatches B0/B1 before clearing both flags.
        // A HUD visibility sample may already reflect the closing animation.
        std::array<uint8_t,2> event{};
        if(caller!=imageBase_+destinationReturn||!menu_read(model+0xB0,event)||event[0]!=1||event[1]!=1){
            const auto open=pause_menu_open(host_);
            if(!open||!*open) return false;
        }
        return queue(handle);
    }
    uint8_t binding_value(void* field,uint8_t value,uintptr_t caller){
        const bool early=caller==imageBase_+earlyBindingReturn;
        const bool caption=caller==imageBase_+destinationBindingReturn;
        if(!early&&!caption&&caller!=imageBase_+enabledBindingReturn) return value;
        const auto controller=reinterpret_cast<uintptr_t>(field)-(early?0x152:caption?0x156:0x150);
        uintptr_t vtable=0;
        if(!menu_read(controller,vtable)||vtable!=imageBase_+modelVtable) return value;
        // Selection changes at 0x232487C, between these two setter calls.
        // A caption can be resolved synchronously before the last setter.
        const auto now=GetTickCount64();
        if(controller_.exchange(controller)!=controller||now-lastUpdate_.load()>500){
            captionHandle_.store(0);
            resolved_.store(0);
        }
        lastUpdate_.store(now);
        if(early) return value;
        int32_t handle=0;
        const bool travel=selected(reinterpret_cast<void*>(controller),handle);
        if(!caption){
            observe(reinterpret_cast<void*>(controller));
            return travel?1:value;
        }
        // Only the presentation model reads this value. The route manager
        // and click dispatch continue to use their actual destination.
        const auto next=travel?handle:0;
        const bool entering=captionHandle_.exchange(next)!=next;
        if(entering){
            resolved_.store(0);
            if(next){
                captionAttempts_.fetch_add(1);
                host_.log(VISE_LOG_INFO,"TrueFastTravel caption selection handle="+
                    std::to_string(next)+" stock="+std::to_string(value));
            }
        }
        if(!travel||!textReady_.load()) return value;
        // A change in the destination binding makes the map request its
        // alternate caption. If that lookup is unsupported, restore the
        // original value on the next update rather than leaving it selected.
        if(entering||resolved_.load()==handle) return 1;
        return value;
    }
    static bool destination_label(std::string_view text){
        auto equal=[&](std::string_view expected){
            if(text.size()!=expected.size()) return false;
            for(size_t i=0;i<text.size();++i){
                const char c=text[i]>='A'&&text[i]<='Z'?static_cast<char>(text[i]+('a'-'A')):text[i];
                if(c!=expected[i]) return false;
            }
            return true;
        };
        return equal("set destination")||equal("remove destination")||equal("clear destination")||equal("cancel destination")||
            equal("set waypoint")||equal("remove waypoint");
    }
    void report(){
        if(!enabled_.load()||GetTickCount64()<nextReport_) return;
        const auto open=pause_menu_open(host_);if(!open||!*open) return;
        nextReport_=GetTickCount64()+5000;
        host_.log(VISE_LOG_INFO,"TrueFastTravel action diagnostic: updates="+std::to_string(updates_.load())+
            " text="+std::to_string(hints_.load())+" labels="+std::to_string(labelHits_.load())+
            " clicks="+std::to_string(clicks_.load())+" selected="+std::to_string(highlight_.load())+
            " route calls="+std::to_string(routes_.load())+" caption selections="+std::to_string(captionAttempts_.load()));
    }
    void prepare(vise::Host host,const vise_gameui_api_v1* ui,double dt){
        if(enabled_.load()||failed_||!ui||!ui->available) return;
        retry_=std::max(0.,retry_-dt);if(retry_>0) return;retry_=5.;
        vise_target_image_info_v1 image{};image.size=sizeof(image);
        if(host.target_image(&image)!=VISE_OK||image.image_size<0x036A0DB2u||!image.build.data||
            std::string_view(image.build.data,image.build.len).find("1.0.2.1")==std::string_view::npos) return;
        host_=host;owner_.store(this);
        imageBase_=image.base_address;imageSize_=image.image_size;
        constexpr uint8_t clickBytes[]={0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0xB8,0,0,0,0x48,0x89,0xD3,0x48,0x89,0xCE};
        constexpr uint8_t bindingBytes[]={0x45,0x89,0xC1,0x4C,0x8B,0x05,0x6E,0x01,0x2A,0x09};
        constexpr uint8_t textBytes[]={0x56,0x57,0x53,0x48,0x83,0xEC,0x40,0x45,0x31,0xC9,0x31,0xF6};
        auto status=host.register_hook(0x02325400u,&click_hook,&originalClick_,&clickHandle_,clickBytes);
        if(status!=VISE_OK){
            clickHandle_={};failed_=true;
            host.log(VISE_LOG_WARN,"TrueFastTravel map action hooks unavailable; waypoint travel retained");
            return;
        }
        enabled_.store(true);
        // The full update entry is already patched in the installed runtime.
        // Leave it alone and observe its exact destination-boolean setter call.
        const auto bindingStatus=host.register_hook(0x00B84C30u,&binding_hook,&originalBinding_,&bindingHandle_,bindingBytes);
        const auto textStatus=host.register_hook(0x0375D280u,&text_hook,&originalText_,&hintHandle_,textBytes);
        textReady_.store(textStatus==VISE_OK);
        host.log(VISE_LOG_INFO,"TrueFastTravel normal-map hooks: click=0 enabled-binding="+
            std::to_string(bindingStatus)+" text="+std::to_string(textStatus));
        constexpr uint8_t setBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x83,0xEC,0x78};
        constexpr uint8_t clearBytes[]={0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x60};
        const auto setStatus=host.register_hook(0x022E0350u,&route_hook,&originalRoute_,&routeHandle_,setBytes);
        const auto clearStatus=host.register_hook(0x022ADAF0u,&clear_hook,&originalClear_,&clearHandle_,clearBytes);
        host.log(VISE_LOG_INFO,"TrueFastTravel route trace registration: set="+std::to_string(setStatus)+
            " clear="+std::to_string(clearStatus));
        host.log(VISE_LOG_INFO,"TrueFastTravel normal-map direct action ready; label and availability status reported separately");
    }
    void stop(vise::Host host){
        enabled_.store(false);owner_.store(nullptr);controller_.store(0);
        if(routeHandle_.id) host.unregister_hook(routeHandle_);
        if(clearHandle_.id) host.unregister_hook(clearHandle_);
        if(hintHandle_.id) host.unregister_hook(hintHandle_);
        if(bindingHandle_.id) host.unregister_hook(bindingHandle_);
        if(clickHandle_.id) host.unregister_hook(clickHandle_);
        hintHandle_={};clickHandle_={};bindingHandle_={};routeHandle_={};clearHandle_={};pending_.store(no_region);closing_.store(false);
    }
private:
    using Click=void(void*,const void*);
    using Binding=uint8_t(void*,uint8_t,uint32_t);
    using Text=const char*(void*,uint32_t,uint8_t);
    using Route=uintptr_t(void*,const void*,void*);
    using Clear=uintptr_t(void*,uint32_t,uint32_t,uint32_t);
    inline static Click* originalClick_=nullptr;
    inline static Binding* originalBinding_=nullptr;
    inline static Text* originalText_=nullptr;
    inline static Route* originalRoute_=nullptr;
    inline static Clear* originalClear_=nullptr;
    inline static std::atomic<MapAction*> owner_{nullptr};
    void callback_probe(const char* kind,void* controller){
        int32_t handle=0;const bool readable=menu_read(reinterpret_cast<uintptr_t>(controller)+0x7C,handle);
        const auto open=pause_menu_open(host_);
        host_.log(VISE_LOG_INFO,std::string("TrueFastTravel ")+kind+" callback: handle="+std::to_string(handle)+
            " readable="+std::to_string(readable)+" map="+std::to_string(open&&*open)+
            " eligible="+std::to_string(readable&&match(handle)!=no_region));
    }
    void trace(const char* kind,const void* coords) noexcept {
        try{
            const auto open=pause_menu_open(host_);if(!open||!*open||routes_.fetch_add(1)>=12) return;
            vise::Vec3 point{};if(coords) menu_read(reinterpret_cast<uintptr_t>(coords),point);
            void* frames[16]{};const auto count=CaptureStackBackTrace(0,16,frames,nullptr);
            std::ostringstream line;line<<"TrueFastTravel route trace "<<kind<<" x="<<point.x<<" y="<<point.y<<" stack RVAs=";
            for(USHORT i=0;i<count;++i){
                const auto address=reinterpret_cast<uintptr_t>(frames[i]);
                if(address>=imageBase_&&address-imageBase_<imageSize_) line<<std::hex<<(address-imageBase_)<<',';
            }
            host_.log(VISE_LOG_INFO,line.str());
        }catch(...){}
    }
    static uintptr_t route_hook(void* manager,const void* coords,void* context){
        if(auto* self=owner_.load()) self->trace("set",coords);
        return originalRoute_?originalRoute_(manager,coords,context):0;
    }
    static uintptr_t clear_hook(void* manager,uint32_t slot,uint32_t mode,uint32_t flags){
        if(auto* self=owner_.load()) self->trace("clear",nullptr);
        return originalClear_?originalClear_(manager,slot,mode,flags):0;
    }
    bool selected(void* controller,int32_t& handle){
        if(!enabled_.load()||!menu_read(reinterpret_cast<uintptr_t>(controller)+0x7C,handle)) return false;
        const auto open=pause_menu_open(host_);
        return open&&*open&&match(handle)!=no_region;
    }
    static void click_hook(void* controller,const void* coords){
        auto* self=owner_.load();
        if(self&&self->clicks_.fetch_add(1)<4) self->callback_probe("click",controller);
        if(self&&self->consume_click(controller,reinterpret_cast<uintptr_t>(_ReturnAddress()))){
            self->host_.log(VISE_LOG_INFO,"TrueFastTravel consumed Travel Point action without routing");
            return;
        }
        if(originalClick_) originalClick_(controller,coords);
    }
    static uint8_t binding_hook(void* field,uint8_t value,uint32_t flags){
        if(auto* self=owner_.load()) value=self->binding_value(field,value,reinterpret_cast<uintptr_t>(_ReturnAddress()));
        return originalBinding_?originalBinding_(field,value,flags):0;
    }
    void observe(void* controller){
        int32_t handle=0;menu_read(reinterpret_cast<uintptr_t>(controller)+0x7C,handle);
        highlight_.store(handle);updates_.fetch_add(1);
    }
    static const char* text_hook(void* table,uint32_t hash,uint8_t exact){
        const auto* original=originalText_?originalText_(table,hash,exact):nullptr;
        auto* self=owner_.load();
        if(!self||!original||!self->enabled_.load()||GetTickCount64()-self->lastUpdate_.load()>500) return original;
        self->hints_.fetch_add(1);
        std::array<char,64> words{};
        if(!menu_read(reinterpret_cast<uintptr_t>(original),words)) return original;
        const auto end=std::find(words.begin(),words.end(),'\0');
        if(end==words.end()||!destination_label(std::string_view(words.data(),static_cast<size_t>(end-words.begin())))) return original;
        const auto controller=self->controller_.load();
        uintptr_t vtable=0;int32_t handle=0;
        if(!menu_read(controller,vtable)||vtable!=self->imageBase_+modelVtable||
            !self->selected(reinterpret_cast<void*>(controller),handle)) return original;
        uint8_t alternate=0;
        if(self->captionHandle_.load()==handle&&menu_read(controller+0x156,alternate)&&alternate==1)
            self->resolved_.store(handle);
        if(self->labelHits_.fetch_add(1)<4)
            self->host_.log(VISE_LOG_INFO,"TrueFastTravel normal-map destination label replaced with Fast Travel");
        return "Fast Travel";
    }
    vise::Host host_;
    vise_handle_t clickHandle_{},hintHandle_{};
    vise_handle_t routeHandle_{},clearHandle_{};
    vise_handle_t bindingHandle_{};
    uint64_t imageBase_=0,imageSize_=0,nextReport_=0;
    std::atomic<unsigned> hints_{0},clicks_{0},routes_{0};
    std::atomic<unsigned> updates_{0},labelHits_{0};
    std::atomic<int32_t> highlight_{0};
    std::atomic<int32_t> captionHandle_{0};
    std::atomic<unsigned> captionAttempts_{0};
    std::atomic<int32_t> resolved_{0};
    std::atomic<bool> textReady_{false};
    std::atomic<uintptr_t> controller_{0};
    std::atomic<uint64_t> lastUpdate_{0};
    std::mutex mutex_;
    std::array<int32_t,6> handles_{};
    std::array<bool,6> eligible_{};
    bool busy_=false,failed_=false;
    double retry_=0;
    std::atomic<bool> enabled_{false};
    std::atomic<bool> closing_{false};
    std::atomic<size_t> pending_{no_region};
};
}
