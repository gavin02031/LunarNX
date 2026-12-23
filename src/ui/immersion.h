#pragma once
#include "../app/installation_migration.h"
#include <cmath>
#include <array>
#include <algorithm>
#include <fstream>
#include <vector>
#include <cstdint>
#include <chrono>
#include <cstdlib>
#ifdef __SWITCH__
#include <switch.h>
#include <malloc.h>
#endif

namespace lunar::ui {
struct Immersion {
    bool intro = true, sound = true, artwork = true;
    int volume = 3;
    std::string encode() const {
        return std::string("v2 ") + (intro ? "1" : "0") + (sound ? "1" : "0") + (artwork ? "1" : "0") + std::to_string(volume);
    }
    static bool parse(const std::string& s, Immersion& out) {
        const bool legacy=s.size()==6 && s.compare(0,3,"v1 ")==0;
        if (!legacy && (s.size()!=7 || s.compare(0,3,"v2 ") || s[6]<'1' || s[6]>'4')) return false;
        if (s.substr(3,3).find_first_not_of("01")!=std::string::npos) return false;
        out = {s[3]=='1',s[4]=='1',s[5]=='1',legacy?3:s[6]-'0'};
        return true;
    }
};
inline Immersion& immersion() {
    static Immersion settings = [] {
        Immersion result;
        for (auto name : {"immersion.txt","immersion.txt.bak"}) {
            std::ifstream input(app::dataPath(name));
            char line[12]{};
            if (input.getline(line,sizeof(line)) && Immersion::parse(line,result)) break;
        }
        return result;
    }();
    return settings;
}

enum class Cue { Start, Move, Select, Back, Guide, Notify };
constexpr int cueFrames(Cue cue) {
    return cue==Cue::Start ? 57600 : cue==Cue::Move ? 1440 : 3840;
}
// Original soft attack, stereo sine tones. No asset reads during navigation.
inline void synthCue(Cue cue, int16_t* samples) {
    const int frames = cueFrames(cue);
    std::fill_n(samples,frames*2,0);
    auto note = [&](int start, float hz, float gain) {
        const int count = frames-start;
        for (int i=0;i<count;++i) {
            float t=float(i)/(count-1);
            float envelope=std::min(1.f, t*16)*(1-t)*(1-t);
            int16_t v = static_cast<int16_t>(gain*envelope*std::sin(6.2831853f*hz*i/48000.f));
            samples[2*(i+start)] += v;
            samples[2*(i+start)+1] += v;
        }
    };
    if (cue==Cue::Start) {
        note(0,146.83f,3100); note(3800,220,2500); note(9800,369.99f,1900); note(16200,554.37f,1200);
    } else if (cue==Cue::Move) note(0,659.25f,1200);
    else {
        note(0,cue==Cue::Select ? 440 : 659.25f,1800);
        note(960,cue==Cue::Select ? 659.25f : 440,1250);
    }
}

// The bundled bank contains five contiguous 48 kHz signed mono effects.
// Read once and expand only the selected effect into the output buffer.
struct DashboardSounds {
    static constexpr std::array<int,6> offsets{0,2880,7200,12000,22080,43200};
    std::vector<int16_t> samples;
    bool load(const char* path) {
        std::ifstream in(path,std::ios::binary|std::ios::ate);
        samples.clear();
        if(!in || in.tellg()!=std::streampos(offsets.back()*2)) return false;
        in.seekg(0);
        samples.resize(offsets.back());
        if(!in.read(reinterpret_cast<char*>(samples.data()),offsets.back()*2)) samples.clear();
        return !samples.empty();
    }
    int render(Cue cue,int16_t* stereo,int volume) const {
        const int index=static_cast<int>(cue)-1;
        if(index<0 || index>=5 || samples.size()!=static_cast<size_t>(offsets.back())) return 0;
        volume=std::clamp(volume,1,4);
        const int first=offsets[index], count=offsets[index+1]-first;
        for(int i=0;i<count;++i) {
            int value=std::clamp(int(samples[first+i])*volume/4,-32768,32767);
            stereo[i*2]=stereo[i*2+1]=static_cast<int16_t>(value);
        }
        return count;
    }
};

#ifdef __SWITCH__
class MenuAudio {
    AudioOutBuffer buffers[2]{};
    bool busy[2]{};
    DashboardSounds sounds;
    bool loaded=false;
public:
    void stop() {
        if(!buffers[0].buffer) return;
        audoutStopAudioOut();
        audoutExit();
        for(auto& buffer:buffers) {
            std::free(buffer.buffer);
            buffer={};
        }
        busy[0]=busy[1]=false;
    }
    void play(Cue cue) {
        if (!immersion().sound) { stop(); return; }
        if(!loaded && cue!=Cue::Start) {
            loaded=true;
            sounds.load("romfs:/audio/dashboard.pcm");
        }
        if(!buffers[0].buffer) {
            if(R_FAILED(audoutInitialize())) return;
            for(int i=0;i<2;++i) {
                auto& buffer=buffers[i];
                const int frames=cueFrames(Cue::Start);
                buffer.buffer_size=(frames*4+4095)&~4095;
                buffer.buffer=memalign(4096,buffer.buffer_size);
                if(!buffer.buffer) {
                    std::free(buffers[0].buffer);
                    buffers[0]={}; buffers[1]={}; audoutExit(); return;
                }
            }
            if(R_FAILED(audoutStartAudioOut())) {stop();return;}
        }
        for(int n=0;n<2 && (busy[0] || busy[1]);++n) {
            AudioOutBuffer* released=nullptr;
            u32 count=0;
            if(R_FAILED(audoutGetReleasedAudioOutBuffer(&released,&count))) return;
            if(!count || !released) break;
            if(released==&buffers[0]) busy[0]=false;
            if(released==&buffers[1]) busy[1]=false;
        }
        // Never pile up movement ticks. A press can follow a tick immediately.
        if((busy[0] || busy[1]) && (cue==Cue::Move || cue==Cue::Start)) return;
        const int slot=busy[0]?1:0;
        if(busy[slot]) return;
        auto& buffer=buffers[slot];
        buffer.next=nullptr;
        auto* pcm=static_cast<int16_t*>(buffer.buffer);
        int frames=sounds.render(cue,pcm,immersion().volume);
        if(!frames) {
            synthCue(cue,pcm);
            frames=cueFrames(cue);
            for(int i=0;i<frames*2;++i) pcm[i]=pcm[i]*immersion().volume/4;
        }
        buffer.data_size=frames*4;
        busy[slot]=R_SUCCEEDED(audoutAppendAudioOutBuffer(&buffer));
    }
};
inline MenuAudio& menuAudio() { static MenuAudio instance; return instance; }
#endif
}
