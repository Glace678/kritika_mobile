#include "core/audio/mixer.hpp"
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <vector>
using namespace kritika;
int checks=0, failures=0;
#define CHECK(x) do {++checks;if(!(x)){++failures;std::cerr<<"fail line "<<__LINE__<<" "<<#x<<'\n';}}while(false)
int main(int argc,char**argv){
    audio::Mixer mixer;
    const std::array<float,3> mono{.5f,-.5f,.25f};
    std::array<float,6> out{};
    CHECK(!mixer.submit({{44100,1},mono},{}));
    CHECK(!mixer.submit({{48000,2},mono},{}));
    std::array<float,1> nan{std::numeric_limits<float>::quiet_NaN()};
    CHECK(!mixer.submit({{48000,1},nan},{}));
    const auto left=mixer.submit({{48000,1},mono},{{-10,0,0},1,false});
    CHECK(left);CHECK(mixer.active_voices()==1);CHECK(mixer.render(out));
    CHECK(std::abs(out[0]-.25f)<.00001f);CHECK(out[1]==0);CHECK(out[3]==0);
    CHECK(mixer.active_voices()==0);CHECK(!mixer.stop(left.value));
    const auto right=mixer.submit({{48000,1},mono},{{10,0,0},1,true});
    CHECK(right);CHECK(right.value.value!=left.value.value);
    CHECK(!mixer.stop(left.value));CHECK(mixer.render(out));CHECK(out[0]==0);CHECK(std::abs(out[1]-.25f)<.00001f);
    CHECK(mixer.render(out));CHECK(out[0]==0);CHECK(std::abs(out[1]-.25f)<.00001f);
    std::array<float,3> odd{7,7,7};CHECK(!mixer.render(odd));CHECK(odd[0]==7);
    CHECK(mixer.stop(right.value));
    const std::array<float,2> ones{1,1};
    std::array<VoiceHandle,audio::Mixer::max_voices> handles{};
    for(auto&h:handles){auto r=mixer.submit({{48000,1},ones},{{},4,true});CHECK(r);h=r.value;}
    CHECK(!mixer.submit({{48000,1},ones},{}));CHECK(mixer.render(out));for(auto v:out)CHECK(v==1);
    for(auto h:handles)CHECK(mixer.stop(h));
    CHECK(mixer.active_voices()==0);CHECK(mixer.render(out));for(auto v:out)CHECK(v==0);
    for(unsigned k=0;k<1000;++k){
       auto h=mixer.submit({{48000,1},mono},{{},1,false});CHECK(h);CHECK(mixer.render(out));CHECK(mixer.active_voices()==0);
       CHECK(!mixer.stop(h.value));
    }
    std::ostringstream stream(std::ios::binary);CHECK(audio::write_wav(stream,out));
    CHECK(stream.str().size()==44+out.size()*2);CHECK(stream.str().substr(0,4)=="RIFF");
    CHECK(!audio::write_wav(stream,nan));
    // Original diagnostic signal, not musical content. 0.1 s 48 kHz click envelope.
    if(argc==2){
        std::vector<float> impulse(4800);
        for(std::size_t i=0;i<impulse.size();++i){
            float t=static_cast<float>(i)/48000.0f;
            impulse[i]=0.55f*std::exp(-65.0f*t)*std::sin(2.0f*3.14159265f*880.0f*t);
        }
        CHECK(mixer.submit({{48000,1},impulse},{{2,0,1},1,false}));
        std::vector<float> rendered(9600);
        CHECK(mixer.render(rendered));std::ofstream wav(argv[1],std::ios::binary);
        CHECK(audio::write_wav(wav,rendered));
        float energy=0;for(float x:rendered){CHECK(std::isfinite(x)&&x>=-1&&x<=1);energy+=x*x;}
        CHECK(energy>0.01f);
    }
    std::cout<<"audio_mixer: "<<checks<<" checks, "<<failures<<" failures, backend="<<static_cast<int>(audio::probe_backend())<<'\n';
    return failures?1:0;
}
