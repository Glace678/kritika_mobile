#include "core/audio/mixer.hpp"
#include <algorithm>
#include <cmath>
#include <ostream>
#if defined(__linux__) || defined(__ANDROID__)
#include <dlfcn.h>
#endif
namespace kritika::audio {
namespace {
constexpr u32 rate=48000;
bool finite(Vec3 v) noexcept { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
void put16(std::ostream& o,u16 n){const char b[]={static_cast<char>(n&255U),static_cast<char>((n>>8U)&255U)};o.write(b,2);}
void put32(std::ostream& o,u32 n){put16(o,static_cast<u16>(n&65535U));put16(o,static_cast<u16>(n>>16U));}
}
Result<VoiceHandle> Mixer::submit(PcmView view, VoiceParams p) noexcept {
    const auto n=view.interleaved.size();
    if(view.format.sample_rate!=rate || (view.format.channels!=1&&view.format.channels!=2)||n==0||
       n%view.format.channels!=0||n>max_samples||!finite(p.position)||!std::isfinite(p.gain)||p.gain<0||p.gain>4)
        return {{},Error::invalid_argument};
    for(float v:view.interleaved) if(!std::isfinite(v)||v<-1||v>1)return {{},Error::invalid_argument};
    const float dist=std::hypot(p.position.x,p.position.y,p.position.z);
    const float pan=std::clamp(p.position.x/10.0f,-1.0f,1.0f);
    const float gain=p.gain/(1.0f+dist*0.1f);
    for(std::size_t i=0;i<voices_.size();++i) {
        auto& v=voices_[i]; if(v.active||v.generation==std::numeric_limits<u32>::max())continue;
        ++v.generation;std::copy(view.interleaved.begin(),view.interleaved.end(),v.pcm.begin());
        v.length=n;v.cursor=0;v.channels=view.format.channels;v.active=true;v.loop=p.loop;
        v.left=gain*std::sqrt((1.0f-pan)*0.5f);v.right=gain*std::sqrt((1.0f+pan)*0.5f);
        return {{(static_cast<u64>(v.generation)<<32U)|static_cast<u64>(i+1)},Error::ok};
    }
    return {{},Error::insufficient_capacity};
}
Status Mixer::stop(VoiceHandle h) noexcept {
    const u32 index=static_cast<u32>(h.value&0xffffffffU),generation=static_cast<u32>(h.value>>32U);
    if(index==0||index>voices_.size())return {Error::invalid_handle};
    auto& v=voices_[index-1]; if(!v.active||v.generation!=generation)return {Error::invalid_handle};
    v.active=false;return {};
}
std::size_t Mixer::active_voices() const noexcept {std::size_t n=0;for(const auto&v:voices_)n+=v.active?1U:0U;return n;}
Status Mixer::render(std::span<float> out) noexcept {
    if(out.size()%2!=0)return {Error::invalid_argument};
    std::fill(out.begin(),out.end(),0.0f);
    for(auto& v:voices_) if(v.active) for(std::size_t i=0;i<out.size()&&v.active;i+=2){
        const float l=v.pcm[v.cursor],r=v.channels==2?v.pcm[v.cursor+1]:l;
        out[i]+=l*v.left;out[i+1]+=r*v.right;v.cursor+=v.channels;
        if(v.cursor==v.length){ if(v.loop)v.cursor=0;else v.active=false; }
    }
    for(auto& x:out)x=std::clamp(x,-1.0f,1.0f);
    return {};
}
bool write_wav(std::ostream& out,std::span<const float> pcm) noexcept {
    if(pcm.size()%2!=0||pcm.size()>(std::numeric_limits<u32>::max()-36U)/2U)return false;
    for(float f:pcm)if(!std::isfinite(f))return false;
    try {
        const auto bytes=static_cast<u32>(pcm.size()*2U);
        out.write("RIFF",4);put32(out,36U+bytes);out.write("WAVEfmt ",8);put32(out,16);
        put16(out,1);put16(out,2);put32(out,rate);put32(out,rate*4U);put16(out,4);put16(out,16);
        out.write("data",4);put32(out,bytes);
        for(float f:pcm){const auto s=static_cast<std::int16_t>(std::lround(std::clamp(f,-1.0f,1.0f)*32767.0f));put16(out,static_cast<u16>(s));}
        return static_cast<bool>(out);
    } catch(...) {return false;}
}
Backend probe_backend() noexcept {
#if defined(__linux__) || defined(__ANDROID__)
    if(void*h=dlopen("libaaudio.so",RTLD_NOW|RTLD_LOCAL)){
        const bool ok=dlsym(h,"AAudio_createStreamBuilder")&&dlsym(h,"AAudioStreamBuilder_openStream")&&dlsym(h,"AAudioStream_requestStart");
        dlclose(h);if(ok)return Backend::aaudio_available;
    }
    if(void*h=dlopen("libOpenSLES.so",RTLD_NOW|RTLD_LOCAL)){
        const bool ok=dlsym(h,"slCreateEngine")!=nullptr;dlclose(h);if(ok)return Backend::opensl_available;
    }
#endif
    return Backend::headless;
}
} // namespace kritika::audio
