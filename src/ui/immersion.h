#pragma once
#include "../app/installation_migration.h"
#include <cmath>
#include <cstdint>
#include <chrono>
#ifdef __SWITCH__
#include <switch.h>
#include <malloc.h>
#endif

namespace lunar::ui {
struct Immersion {
    bool intro = true, sound = true, artwork = true;
    std::string encode() const {
        return std::string("v1 ") + (intro ? "1" : "0") + (sound ? "1" : "0") + (artwork ? "1" : "0");
    }
    static bool parse(const std::string& s, Immersion& out) {
        if (s.size()!=6 || s.compare(0,3,"v1 ") || s.find_first_not_of("01",3)!=std::string::npos) return false;
        out = {s[3]=='1',s[4]=='1',s[5]=='1'};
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

enum class Cue { Start, Move, Select, Back };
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

#ifdef __SWITCH__
class MenuAudio {
    AudioOutBuffer buffer{};
    bool busy = false;
public:
    void stop() {
        if (!buffer.buffer) return;
        audoutStopAudioOut();
        audoutExit();
        std::free(buffer.buffer);
        buffer = {};
        busy = false;
    }
    void play(Cue cue) {
        if (!immersion().sound) return;
        if (!buffer.buffer) {
            if (R_FAILED(audoutInitialize())) return;
            buffer.buffer_size = (cueFrames(Cue::Start)*4+4095)&~4095;
            buffer.buffer = memalign(4096,buffer.buffer_size);
            if (!buffer.buffer || R_FAILED(audoutStartAudioOut())) {
                std::free(buffer.buffer);
                buffer = {};
                audoutExit();
                return;
            }
        }
        // Never wait for a cue or overwrite a buffer still owned by audout.
        if (busy) {
            AudioOutBuffer* released = nullptr;
            u32 count = 0;
            if (R_FAILED(audoutGetReleasedAudioOutBuffer(&released,&count)) || !count || released!=&buffer) return;
            busy = false;
        }
        synthCue(cue,static_cast<int16_t*>(buffer.buffer));
        buffer.data_size = cueFrames(cue)*4;
        busy = R_SUCCEEDED(audoutAppendAudioOutBuffer(&buffer));
    }
};
inline MenuAudio& menuAudio() { static MenuAudio instance; return instance; }
#endif
}
