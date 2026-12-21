#pragma once
#include "../app/installation_migration.h"
#include <cstdint>
#include <fstream>
#include <string>

namespace lunar::ui {
inline constexpr char kLocalWallpaper[] = "lunar:local";
// Validate encoded dimensions before handing compressed data to NanoVG.
inline bool dashboardWallpaperDimensions(const std::string& data) {
    const auto b=[&](size_t i){return static_cast<uint32_t>(static_cast<unsigned char>(data[i]));};
    auto dimensions=[](uint32_t w,uint32_t h){return w>0 && h>0 && w<=1920 && h<=1920 && uint64_t(w)*h<=1920ull*1080;};
    if(data.size()>=24 && data.compare(0,8,"\x89PNG\r\n\x1a\n",8)==0 && data.compare(12,4,"IHDR")==0){
        auto u32=[&](size_t i){return (b(i)<<24)|(b(i+1)<<16)|(b(i+2)<<8)|b(i+3);};
        return dimensions(u32(16),u32(20));
    }
    if(data.size()<4||b(0)!=255||b(1)!=216)return false;
    size_t pos=2;
    while(pos+4<=data.size()){
        if(b(pos++)!=255)return false;
        while(pos<data.size()&&b(pos)==255)++pos;
        if(pos+2>=data.size())return false;
        const auto marker=b(pos++);if(marker==0xda||marker==0xd9)return false;
        const size_t len=(b(pos)<<8)|b(pos+1);if(len<2||len>data.size()-pos)return false;
        if((marker>=0xc0&&marker<=0xc3)||(marker>=0xc5&&marker<=0xc7)||(marker>=0xc9&&marker<=0xcb)||(marker>=0xcd&&marker<=0xcf)){
            if(len<8)return false;
            return dimensions((b(pos+5)<<8)|b(pos+6),(b(pos+3)<<8)|b(pos+4));
        }
        pos+=len;
    }
    return false;
}
inline std::string readDashboardWallpaper(const std::string& path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)return {};
    auto n=in.tellg();if(n<=0||n>4*1024*1024)return {};
    std::string data(static_cast<size_t>(n),'\0');in.seekg(0);in.read(data.data(),data.size());
    return in&&dashboardWallpaperDimensions(data)?data:std::string{};
}
inline std::string readDashboardWallpaper() {
    auto image=readDashboardWallpaper(lunar::app::dataPath("wallpaper.png").c_str());
    return image.empty()?readDashboardWallpaper(lunar::app::dataPath("wallpaper.jpg").c_str()):image;
}
}
