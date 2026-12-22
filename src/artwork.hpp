#pragma once
#include <Windows.h>
#include <ttpf.h>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <thread>
#include <sstream>
#include <algorithm>
#include <wincodec.h>
#include <wrl/client.h>

namespace tft {
inline std::filesystem::path artwork_store(const std::filesystem::path& pluginDir){
    constexpr auto relative=L"data/ttdb/ui/ttdb_ui.ttpf";
    wchar_t env[32768]{};
    const auto n=GetEnvironmentVariableW(L"VISE_GAME_DIR",env,32768);
    std::error_code ec;
    if(n>0&&n<32768){
        auto path=std::filesystem::path(env)/relative;
        if(std::filesystem::is_regular_file(path,ec)) return path;
    }
    // Launcher configuration is read only. std::quoted handles escaped slashes
    // in its ordinary TOML basic-string game_dir value, including spaces.
    std::ifstream config(pluginDir.parent_path().parent_path()/L"lmb.toml");
    std::string line;
    while(std::getline(config,line)){
        const auto eq=line.find('=');
        if(eq==std::string::npos) continue;
        std::istringstream key(line.substr(0,eq));std::string name;key>>name;
        if(name!="game_dir") continue;
        std::istringstream value(line.substr(eq+1));std::string folder;value>>std::quoted(folder);
        if(folder.empty()) continue;
        auto path=std::filesystem::path(std::u8string(folder.begin(),folder.end()))/relative;
        if(std::filesystem::is_regular_file(path,ec)) return path;
    }
    const auto local=pluginDir.parent_path()/relative;
    return std::filesystem::is_regular_file(local,ec)?local:std::filesystem::path{};
}

struct Artwork {
    enum State {empty,loading,ready,failed};
    std::atomic<State> state{empty};
    std::thread worker;
    struct Image {std::vector<uint8_t> rgba;uint32_t width=0,height=0;};
    std::vector<Image> images;
    unsigned upscaled=0;
    static bool upscale(Image& image){
        const HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(initialized)) return false;
        struct Uninitialize {~Uninitialize(){CoUninitialize();}} apartment;
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmap> bitmap;
        ComPtr<IWICBitmapScaler> scaler;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(factory.GetAddressOf())))||
            FAILED(factory->CreateBitmapFromMemory(image.width,image.height,GUID_WICPixelFormat32bppRGBA,
                image.width*4,static_cast<UINT>(image.rgba.size()),image.rgba.data(),bitmap.GetAddressOf()))||
            FAILED(factory->CreateBitmapScaler(scaler.GetAddressOf()))) return false;
        Image larger;larger.width=image.width*2;larger.height=image.height*2;
        if(FAILED(scaler->Initialize(bitmap.Get(),larger.width,larger.height,WICBitmapInterpolationModeHighQualityCubic))) return false;
        larger.rgba.resize(static_cast<size_t>(larger.width)*larger.height*4);
        if(FAILED(scaler->CopyPixels(nullptr,larger.width*4,static_cast<UINT>(larger.rgba.size()),larger.rgba.data()))) return false;
        image=std::move(larger);return true;
    }
    std::string reason;
    ~Artwork(){stop();}
    void stop(){if(worker.joinable()) worker.join();}
    void start(const std::filesystem::path& pluginDir){
        if(state.load()!=empty) return;
        state.store(loading);
        worker=std::thread([this,pluginDir]{
            try{
                const auto path=artwork_store(pluginDir);
                ttpf::Picture image;
                if(path.empty()){reason="game UI texture store not found";state.store(failed);return;}
                if(!ttpf::open(path.wstring(),&reason)){state.store(failed);return;}
                constexpr uint64_t keys[]={ 0x498ca574883376cull,0x6a491a1c9ca73bbull,0x1eea6824e6e3537dull,0x2ab4e461c0b0bca7ull,0x3d52cbe8a03debd6ull,0x50cdb368c2d71ab5ull,0x564f63d7982e0992ull,0x5c49c6485abcf013ull,0x703d5ca2af9af967ull,0x7ef80f4e1f124566ull,0xa41b5e68f605c792ull,0xb89ff97cdaa816c0ull,0xbf066ca60b725947ull,0xc4341adbf2c2f001ull,0xc864d7137e627fbbull,0xda7540fc4238d14cull,0xfd7101dc7b38e293ull };
                for(const auto key:keys){
                    image={};
                    if(!ttpf::decode(key,&image,1,&reason)||image.width<=0||image.height<=0||
                        image.width>4096||image.height>4096||image.bgra.size()!=static_cast<size_t>(image.width)*image.height) continue;
                    Image decoded;
                    decoded.width=static_cast<uint32_t>(image.width);decoded.height=static_cast<uint32_t>(image.height);
                    decoded.rgba.resize(image.bgra.size()*4);
                    size_t visible=0;
                    for(size_t i=0;i<image.bgra.size();++i){
                        const auto pixel=image.bgra[i];
                        decoded.rgba[i*4]=static_cast<uint8_t>(pixel>>16);
                        decoded.rgba[i*4+1]=static_cast<uint8_t>(pixel>>8);
                        decoded.rgba[i*4+2]=static_cast<uint8_t>(pixel);
                        decoded.rgba[i*4+3]=static_cast<uint8_t>(pixel>>24);
                        visible+=(pixel>>24)!=0;
                    }
                    if(visible>image.bgra.size()/2){
                        if(upscale(decoded)) ++upscaled;
                        images.push_back(std::move(decoded));
                    }
                }
                ttpf::close();
                if(images.empty()){if(reason.empty())reason="no scenic artwork decoded";state.store(failed);return;}
                reason.clear();
                state.store(ready); // Publish immutable pixels to the render thread.
            }catch(...){ttpf::close();reason="artwork decode failed";state.store(failed);}
        });
    }
};
}
