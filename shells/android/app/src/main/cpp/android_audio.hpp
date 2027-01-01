#pragma once
#include <memory>
namespace kritika::android_shell {
class AudioOutput final {
public:
    AudioOutput();
    ~AudioOutput();
    AudioOutput(const AudioOutput&)=delete;
    AudioOutput& operator=(const AudioOutput&)=delete;
    bool start() noexcept;
    void stop() noexcept;
    void request_click() noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
