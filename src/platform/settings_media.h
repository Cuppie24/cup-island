#pragma once
#include "platform/win.h"
#include "providers/system/settings_scene.h"
#include <winrt/Windows.Media.Playback.h>

namespace cup::platform {
class SettingsMedia {
  public:
    void sync(settings::Scene& page, bool seek = false);
    void tick(settings::Scene& page, Ms now);
    void updateLevel(settings::Scene& page);
    void stop() noexcept;
    ~SettingsMedia() { stop(); }

  private:
    void setLevel(float volume, bool muted);
    winrt::Windows::Media::Playback::MediaPlayer player_{nullptr};
    int track_ = -1;
    float requested_ = -1;
    bool started_ = false;
    Ms sampled_{};
    Ms silentAt_{};
    float position_ = 0;
};
} // namespace cup::platform
