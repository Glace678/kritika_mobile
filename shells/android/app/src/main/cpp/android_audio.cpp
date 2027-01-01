#include "android_audio.hpp"
#include "core/audio/mixer.hpp"
#include <aaudio/AAudio.h>
#include <atomic>
#include <array>
#include <cmath>
#include <dlfcn.h>
namespace kritika::android_shell {
struct AudioOutput::Impl {
    audio::Mixer mixer;
    std::array<float,480> click{};
    std::atomic<u32> requested{0};
    void* lib{};
    AAudioStream* stream{};
    decltype(&AAudioStream_requestStop) stop_fn{};
    decltype(&AAudioStream_close) close_fn{};
    static_assert(std::atomic<u32>::is_always_lock_free);
    Impl(){for(std::size_t i=0;i<click.size();++i){float t=static_cast<float>(i)/48000.0f;click[i]=.3f*std::exp(-280.f*t)*std::sin(2.f*3.14159265f*1000.f*t);}}
    static aaudio_data_callback_result_t callback(AAudioStream*,void* ctx,void* dst,int32_t frames) noexcept {
        if(!ctx||!dst||frames<0)return AAUDIO_CALLBACK_RESULT_STOP;
        auto& self=*static_cast<Impl*>(ctx);
        if(self.requested.exchange(0,std::memory_order_acq_rel))
            (void)self.mixer.submit({{48000,1},self.click},{{},.6f,false});
        auto r=self.mixer.render({static_cast<float*>(dst),static_cast<std::size_t>(frames)*2U});
        return r?AAUDIO_CALLBACK_RESULT_CONTINUE:AAUDIO_CALLBACK_RESULT_STOP;
    }
    template<class F> F sym(const char*n) noexcept {return reinterpret_cast<F>(dlsym(lib,n));}
    void shut() noexcept {
        if(stream){if(stop_fn)(void)stop_fn(stream);if(close_fn)(void)close_fn(stream);stream=nullptr;}
        if(lib){dlclose(lib);lib=nullptr;}stop_fn=nullptr;close_fn=nullptr;
    }
    bool open() noexcept {
        if(stream)return true;
        lib=dlopen("libaaudio.so",RTLD_NOW|RTLD_LOCAL);if(!lib)return false;
#define GET(fn) auto fn##_p=sym<decltype(&fn)>(#fn);if(!fn##_p){shut();return false;}
        GET(AAudio_createStreamBuilder)
        GET(AAudioStreamBuilder_delete)
        GET(AAudioStreamBuilder_setDirection)
        GET(AAudioStreamBuilder_setSampleRate)
        GET(AAudioStreamBuilder_setChannelCount)
        GET(AAudioStreamBuilder_setFormat)
        GET(AAudioStreamBuilder_setPerformanceMode)
        GET(AAudioStreamBuilder_setDataCallback)
        GET(AAudioStreamBuilder_openStream)
        GET(AAudioStream_getSampleRate)
        GET(AAudioStream_getChannelCount)
        GET(AAudioStream_getFormat)
        GET(AAudioStream_requestStart)
#undef GET
        stop_fn=sym<decltype(stop_fn)>("AAudioStream_requestStop");
        close_fn=sym<decltype(close_fn)>("AAudioStream_close");
        if(!stop_fn||!close_fn){shut();return false;}
        AAudioStreamBuilder* b{};if(AAudio_createStreamBuilder_p(&b)!=AAUDIO_OK){shut();return false;}
        AAudioStreamBuilder_setDirection_p(b,AAUDIO_DIRECTION_OUTPUT);
        AAudioStreamBuilder_setSampleRate_p(b,48000);
        AAudioStreamBuilder_setChannelCount_p(b,2);
        AAudioStreamBuilder_setFormat_p(b,AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setPerformanceMode_p(b,AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
        AAudioStreamBuilder_setDataCallback_p(b,callback,this);
        const auto opened=AAudioStreamBuilder_openStream_p(b,&stream);
        (void)AAudioStreamBuilder_delete_p(b);
        if(opened!=AAUDIO_OK||!stream||AAudioStream_getSampleRate_p(stream)!=48000||
           AAudioStream_getChannelCount_p(stream)!=2||AAudioStream_getFormat_p(stream)!=AAUDIO_FORMAT_PCM_FLOAT||
           AAudioStream_requestStart_p(stream)!=AAUDIO_OK){shut();return false;}
        return true;
    }
};
AudioOutput::AudioOutput():impl_(std::make_unique<Impl>()){}
AudioOutput::~AudioOutput(){stop();}
bool AudioOutput::start()noexcept{return impl_->open();}
void AudioOutput::stop()noexcept {impl_->shut();}
void AudioOutput::request_click()noexcept {impl_->requested.store(1,std::memory_order_release);}
}
