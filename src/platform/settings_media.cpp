#include <algorithm>
#include <utility>
#include "platform/settings_media.h"
#include "platform/settings_paint.h"

#include <wincodec.h>
#include <shlwapi.h>
#include <shcore.h>
#include <winrt/Windows.Media.Core.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.System.Threading.h>

namespace cup::platform {
namespace {
winrt::com_ptr<IStream> resourceStream(int id)
{
    auto module = GetModuleHandleW(nullptr);
    auto item = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    auto data = static_cast<const BYTE*>(LockResource(LoadResource(module, item)));
    if (!data) throw winrt::hresult_error(E_FAIL);
    winrt::com_ptr<IStream> stream;
    stream.attach(SHCreateMemStream(data, SizeofResource(module, item)));
    if (!stream) throw winrt::hresult_error(E_OUTOFMEMORY);
    return stream;
}

void nextTrack(settings::Scene& page)
{
    // Two tracks. Shuffle can repeat the same track.
    if (!page.shuffle || (GetTickCount64() & 1)) page.track = 1 - page.track;
    page.position = 0;
    page.duration = page.track ? 156.888f : 306.504f;
}
} // namespace

ImageData settingsImage(int resource)
{
    auto source = resourceStream(resource);
    winrt::com_ptr<IWICImagingFactory> factory;
    winrt::check_hresult(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.put())));
    winrt::com_ptr<IWICBitmapDecoder> decoder;
    winrt::check_hresult(factory->CreateDecoderFromStream(source.get(), nullptr, WICDecodeMetadataCacheOnDemand, decoder.put()));
    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    winrt::check_hresult(decoder->GetFrame(0, frame.put()));
    winrt::com_ptr<IWICBitmapSource> pixels;
    winrt::check_hresult(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, frame.get(), pixels.put()));
    UINT w = 0, h = 0;
    winrt::check_hresult(pixels->GetSize(&w, &h));
    ImageData result{int(w), int(h)};
    result.bgra.resize(w * h * 4);
    winrt::check_hresult(pixels->CopyPixels(nullptr, w * 4, w * h * 4, result.bgra.data()));
    return result;
}

void SettingsMedia::stop() noexcept
{
    auto player = std::exchange(player_, nullptr);
    track_ = -1;
    requested_ = -1;
    started_ = false;
    sampled_ = silentAt_ = {};
    if (!player) return;

    auto close = [player](auto&&...) noexcept {
        try {
            player.Close();
        }
        catch (...) {
        }
    };
    try {
        // Silence immediately. Disposing the agile player can wait for the
        // decoder without holding up the window's close on the UI thread.
        player.IsMuted(true);
        winrt::Windows::System::Threading::ThreadPool::RunAsync(close);
    }
    catch (...) {
        close();
    }
}

void SettingsMedia::setLevel(float volume, bool muted)
{
    player_.Volume(std::clamp(volume, 0.f, 1.f));
    player_.IsMuted(muted);
}

void SettingsMedia::updateLevel(settings::Scene& page)
{
    if (!player_) {
        if (page.playing && !page.muted && page.volume > 0) sync(page, true);
    }
    else
        setLevel(page.volume, page.muted || requested_ >= 0);
}

void SettingsMedia::sync(settings::Scene& page, bool seek)
{
    sampled_ = silentAt_ = {};
    if (!player_) {
        if (!page.playing || page.muted || page.volume <= 0) return;
        player_ = winrt::Windows::Media::Playback::MediaPlayer{};
        player_.AutoPlay(false);
        player_.CommandManager().IsEnabled(false);
    }
    if (track_ != page.track) {
        auto stream = resourceStream(309 + page.track);
        using winrt::Windows::Storage::Streams::IRandomAccessStream;
        IRandomAccessStream data{nullptr};
        winrt::check_hresult(
            CreateRandomAccessStreamOverStream(stream.get(), BSOS_DEFAULT, winrt::guid_of<IRandomAccessStream>(), winrt::put_abi(data)));
        player_.Source(winrt::Windows::Media::Core::MediaSource::CreateFromStream(data, L"audio/mpeg"));
        track_ = page.track;
        started_ = false;
        seek = true;
    }
    player_.IsLoopingEnabled(page.repeat);
    if (seek) requested_ = page.position;
    setLevel(page.volume, page.muted || requested_ >= 0);
    if (page.playing) player_.Play();
    else {
        // Play() resumes asynchronously. A still-paused decoder on the
        // first frame after Resume does not mean the track ended.
        started_ = false;
        player_.Pause();
    }
}

void SettingsMedia::tick(settings::Scene& page, Ms now)
{
    if (!page.playing) return;
    if (!player_) {
        // The default silent sample needs only a clock. Start the decoder
        // at this position when the user first turns the volume up.
        if (silentAt_.count()) page.position += float((now - silentAt_).count()) / 1000;
        silentAt_ = now;
        if (page.position >= page.duration) {
            if (page.repeat)
                page.position = 0;
            else
                nextTrack(page);
        }
        return;
    }
    // Avoid synchronous media session calls at the display's refresh rate.
    if (sampled_.count() && now - sampled_ < Ms{125}) {
        page.position = std::min(page.duration, position_ + float((now - sampled_).count()) / 1000);
        return;
    }
    sampled_ = {};
    using winrt::Windows::Media::Playback::MediaPlaybackState;
    auto session = player_.PlaybackSession();
    auto state = session.PlaybackState();
    if (state == MediaPlaybackState::Playing) {
        started_ = true;
        if (requested_ >= 0) {
            session.Position(wf::TimeSpan{static_cast<int64_t>(requested_ * 10000000)});
            requested_ = -1;
            setLevel(page.volume, page.muted);
        }
        else page.position = float(session.Position().count() / 10000000.);
        sampled_ = now;
        position_ = page.position;
    }
    else if (started_ && (state == MediaPlaybackState::Paused || state == MediaPlaybackState::None)) {
        nextTrack(page);
        started_ = false;
        sync(page, true);
    }
}
} // namespace cup::platform
