#pragma once
#include <Windows.h>
#include <vise.hpp>
#include <vise_game_ui.hpp>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <algorithm>
#include <vector>

namespace tft {
// Registrations and blips live until process exit; hot unloading is unsupported.
class MarkerIcon {
public:
    static constexpr uint32_t stockStyle=0xFA79D23Fu;
    static constexpr uint32_t side=128;
    using Pixels=std::array<uint8_t,side*side*4>;
    static bool decode(Pixels& pixels){
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&resourceAnchor_),&module)) return false;
        const auto resource=FindResourceW(module,MAKEINTRESOURCEW(201),MAKEINTRESOURCEW(10));
        if(!resource) return false;
        const auto bytes=SizeofResource(module,resource);
        auto* data=static_cast<BYTE*>(LockResource(LoadResource(module,resource)));
        if(!data||!bytes) return false;
        const auto initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(initialized)&&initialized!=RPC_E_CHANGED_MODE) return false;
        struct Apartment {bool owned;~Apartment(){if(owned) CoUninitialize();}} apartment{SUCCEEDED(initialized)};
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICBitmapScaler> scaler;
        ComPtr<IWICFormatConverter> converter;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(factory.GetAddressOf())))||
            FAILED(factory->CreateStream(stream.GetAddressOf()))||
            FAILED(stream->InitializeFromMemory(data,bytes))||
            FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,decoder.GetAddressOf()))||
            FAILED(decoder->GetFrame(0,frame.GetAddressOf()))) return false;
        UINT width=0,height=0;
        if(FAILED(frame->GetSize(&width,&height))||!width||!height||width>4096||height>4096) return false;
        const auto longest=std::max(width,height);
        const UINT w=std::max(1u,(width*side+longest/2)/longest);
        const UINT h=std::max(1u,(height*side+longest/2)/longest);
        if(FAILED(factory->CreateBitmapScaler(scaler.GetAddressOf()))||
            FAILED(scaler->Initialize(frame.Get(),w,h,WICBitmapInterpolationModeHighQualityCubic))||
            FAILED(factory->CreateFormatConverter(converter.GetAddressOf()))||
            FAILED(converter->Initialize(scaler.Get(),GUID_WICPixelFormat32bppRGBA,
                WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))) return false;
        std::vector<uint8_t> scaled(static_cast<size_t>(w)*h*4);
        if(FAILED(converter->CopyPixels(nullptr,w*4,static_cast<UINT>(scaled.size()),scaled.data()))) return false;
        pixels.fill(0);
        for(UINT y=0;y<h;++y) std::copy_n(scaled.data()+y*w*4,w*4,
            pixels.data()+((y+(side-h)/2)*side+(side-w)/2)*4);
        return true;
    }
    bool ready() const noexcept {return style_!=0;}
    uint32_t style() const noexcept {return ready()?style_:stockStyle;}
    uint32_t sprite() const noexcept {return sprite_;}
    void prepare(const vise_gameui_api_v1* ui,vise::Host host,double dt){
        if(ready()||disabled_||!ui||!ui->available) return;
        retry_=std::max(0.,retry_-dt);
        if(retry_>0) return;
        if(ui->size<offsetof(vise_gameui_api_v1,map_sprite_remove)+sizeof(ui->map_sprite_remove)||
            !ui->map_sprite_add||!ui->map_style_add||!ui->map_sprite_remove||!ui->map_style_remove){
            disabled_=true;
            host.log(VISE_LOG_WARN,"TrueFastTravel road-sign icon unavailable: UI table lacks custom sprites; using safehouse markers");
            return;
        }
        retry_=5.;
        if(!decoded_){
            if(!decode(pixels_)){
                disabled_=true;
                host.log(VISE_LOG_WARN,"TrueFastTravel road-sign icon decode failed; using safehouse markers");
                return;
            }
            decoded_=true;
        }
        if(!sprite_){
            vise_gameui_map_sprite_v1 image{};
            image.size=sizeof(image);image.name="TrueFastTravel.RoadSign";
            image.rgba=pixels_.data();image.width=side;image.height=side;
            image.shape=VISE_GAMEUI_MAP_SPRITE_FRAME_NONE;
            image.fit=VISE_GAMEUI_MAP_SPRITE_FIT_CONTAIN;
            uint32_t result=0;
            if(ui->map_sprite_add(ui->ctx,&image,&result)==VISE_OK&&result) sprite_=result;
        }
        if(sprite_){
            const bool rows=ui->size>=offsetof(vise_gameui_api_v1,map_row_remove)+sizeof(ui->map_row_remove)&&
                ui->map_row_add&&ui->map_row_remove;
            if(rows&&!category_){
                vise_gameui_map_row_v1 row{};
                row.size=sizeof(row);row.name="TrueFastTravel.TravelPoints";row.label="Travel Point";
                row.rgba=pixels_.data();row.width=side;row.height=side;
                uint32_t result=0;
                if(ui->map_row_add(ui->ctx,&row,&result)==VISE_OK&&result) category_=result;
                else return;
            }
            vise_gameui_map_style_v1 look{};
            look.size=sizeof(look);look.name="TrueFastTravel.RoadSign.Style";
            look.parent_style=stockStyle;look.sprite=sprite_;
            if(category_){
                look.flags=VISE_GAMEUI_MAP_STYLE_CATEGORY;look.category=category_;
                // VISE map_style_made uses an explicit parent for stock-set
                // visibility while map_shown_thunk separately matches category
                // for our Travel Point row. Zero parent made blips row-only.
                look.parent_style=stockStyle;
            }
            uint32_t result=0;
            if(ui->map_style_add(ui->ctx,&look,&result)==VISE_OK&&result) style_=result;
        }
        if(ready()) host.log(VISE_LOG_INFO,category_?
            "TrueFastTravel custom road-sign map icon ready; Travel Point category with explicit SAFEHOUSE visibility parent":
            "TrueFastTravel custom road-sign map icon ready; stock filter fallback");
        else if(!warned_){
            warned_=true;
            host.log(VISE_LOG_WARN,"TrueFastTravel road-sign icon pending; using safehouse markers while UI registration retries");
        }
    }
private:
    static inline int resourceAnchor_=0;
    Pixels pixels_{};
    uint32_t sprite_=0,style_=0,category_=0;
    double retry_=0;
    bool decoded_=false,disabled_=false,warned_=false;
};
}
