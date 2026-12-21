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
