#include "../src/ui/immersion.h"
#include <cassert>
#include <vector>
using namespace lunar::ui;
int main() {
    for(int i=0;i<8;i++) {
        Immersion config{bool(i&1),bool(i&2),bool(i&4)}, copy;
        assert(Immersion::parse(config.encode(),copy));
        assert(config.encode()==copy.encode());
        assert(!Immersion::parse("v1 11x",copy));
        assert(!Immersion::parse("v2 001",copy));
        assert(!Immersion::parse("v1 ",copy));
        assert(config.encode()==copy.encode());
    }
    Immersion migrated;
    assert(Immersion::parse("v1 101",migrated) && !migrated.sound && migrated.volume==3);
    assert(!Immersion::parse("v2 1110",migrated));
    assert(!Immersion::parse("v2 1115",migrated));
    for(int level=1;level<=4;++level) {
        Immersion settings;
        settings.volume=level;
        assert(Immersion::parse(settings.encode(),migrated) && migrated.volume==level);
    }
    DashboardSounds sounds;
    assert(!sounds.load("missing-bank"));
    assert(sounds.load("romfs/audio/dashboard.pcm"));
    for(auto cue:{Cue::Move,Cue::Select,Cue::Back,Cue::Guide,Cue::Notify}) {
        std::vector<int16_t> pcm(2*cueFrames(Cue::Start),-1);
        const int frames=sounds.render(cue,pcm.data(),4);
        assert(frames>0 && frames<cueFrames(Cue::Start) && pcm[frames*2]==-1);
        int peak=0;
        for(int i=0;i<frames*2;i+=2) {
            assert(pcm[i]==pcm[i+1]);
            peak=std::max(peak,std::abs(int(pcm[i])));
        }
        assert(peak>1000 && peak<6000);
        assert(!pcm[0] && !pcm[frames*2-1]);
    }
    for(auto cue : {Cue::Start,Cue::Move,Cue::Select,Cue::Back}) {
        const auto count=cueFrames(cue)*2;
        std::vector<int16_t> pcm(count+1,-1);
        synthCue(cue,pcm.data());
        assert(!pcm[0] && !pcm[count-1] && pcm[count]==-1);
        int peak=0;
        for(int i=0;i<count;i+=2) {
            assert(pcm[i]==pcm[i+1]);
            peak=std::max(peak,std::abs(int(pcm[i])));
        }
        assert(peak>500 && peak<10000);
    }
}
