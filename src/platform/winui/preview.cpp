#include "platform/winui/graphite.h"
#include "platform/wall_clock.h"
#include "platform/element_painting.h"
#include "platform/watchdog.h"
#include "platform/theme_reveal.h"
#include "core/cover_palette.h"
#include <microsoft.ui.xaml.media.dxinterop.h>
#include <winrt/Microsoft.UI.Input.h>
#include <cmath>
#include <utility>

namespace cup::platform::graphite
{
namespace
{
constexpr float musicIconSize = 17;
}

// WinUI supplies a Direct2D target for each image. The original mark painter
// owns the glass, glyphs, text, cover and progress wave on the island device.
void Surface::draw(GraphicsDevice& device, SettingsPaint& paint, const Image& image, const settings::Scene& scene, settings::Part part,
                   float scale, bool windowText)
{
    const auto r = scene.slice(part).frame;
    int w = int(std::ceil(r.width * scale)), h = int(std::ceil(r.height * scale));
    if (w < 1 || h < 1) return;
    if (!source || w != width || h != height || generation != device.generation()) {
        Bitmap next(w, h, false);
        winrt::check_hresult(next.as<ISurfaceImageSourceNativeWithD2D>()->SetDevice(device.d2d()));
        source = next;
        width = w;
        height = h;
        generation = device.generation();
    }
    auto native = source.as<ISurfaceImageSourceNativeWithD2D>();
    winrt::com_ptr<ID2D1DeviceContext> dc;
    POINT offset{};
    RECT area{0, 0, w, h};
    winrt::check_hresult(native->BeginDraw(area, __uuidof(ID2D1DeviceContext), dc.put_void(), &offset));
    try {
        dc->SetDpi(96, 96);
        dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        device.configureText(dc.get(), false, windowText);
        dc->SetTransform(D2D1::Matrix3x2F::Translation(float(offset.x), float(offset.y)));
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        paint.draw(dc.get(), scene, scale, part);
    }
    catch (...) {
        native->EndDraw();
        throw;
    }
    winrt::check_hresult(native->EndDraw());
    if (image.Source() != source) image.Source(source);
}

Image Window::windowInk(settings::Mark mark)
{
    std::erase_if(controlInk, [](const ControlInk& ink) { return !ink.image.get(); });
    Image image;
    image.Stretch(media::Stretch::Fill);
    image.IsHitTestVisible(false);
    auto& item = controlInk.emplace_back(ControlInk{winrt::make_weak(image), std::move(mark)});
    drawControlInk(item, image);
    return image;
}

void Window::drawControlInk(ControlInk& ink, const Image& image)
{
    paintControlInk(device, paint, dpi, ink, image);
}

void paintControlInk(GraphicsDevice& device, SettingsPaint& paint, float dpi, ControlInk& ink, const Image& image)
{
    auto mark = ink.mark;
    mark.rect.width = std::round(mark.rect.width * dpi);
    mark.rect.height = std::round(mark.rect.height * dpi);
    mark.size *= dpi;
    if (mark.kind == settings::Kind::WindowIcon) {
        // Icon strokes are designed on a four-pixel grid (decision 211).
        mark.size = std::min(std::round(mark.size / 4) * 4, mark.rect.height);
    }
    // Render at the monitor's physical scale; the XAML image occupies
    // exactly those pixels even at fractional display scales.
    image.Width(mark.rect.width / dpi);
    image.Height(mark.rect.height / dpi);
    settings::Scene art;
    art.slice(settings::Part::Preview) = {mark.rect, 0, 1};
    art.marks.push_back(std::move(mark));
    ink.surface.draw(device, paint, image, art, settings::Part::Preview, 1, true);
}

void Window::preview()
{
    left = Grid();
    left.CornerRadius({10, 10, 10, 10});
    left.Background(brush(colors.control));
    picture = Image();
    picture.Stretch(media::Stretch::Fill);
    name(picture, "Island preview");
    band = Image();
    band.Stretch(media::Stretch::Fill);
    band.HorizontalAlignment(H::Left);
    band.VerticalAlignment(V::Top);
    band.IsHitTestVisible(false);
    previousPlayer = Grid();
    previousPlayer.IsHitTestVisible(false);
    lastTitle.reset();
    titleVisual = nullptr;
    scene.measure = [this](const Text& text) { return measureText(device.dwrite(), text); };
    playerLayer = Grid();
    add(left, previousPlayer);
    add(left, playerLayer);
    add(playerLayer, picture);
    add(playerLayer, band);
    music = button("Start music", "session");
    music.Background(brush(0x141b25));
    music.BorderThickness({});
    music.HorizontalAlignment(H::Center);
    music.VerticalAlignment(V::Bottom);
    music.CornerRadius({18, 18, 18, 18});
    music.Padding({16, 8, 16, 8});
    music.Margin({0, 0, 0, 14});
    music.RequestedTheme(x::ElementTheme::Dark);
    music.Resources().Insert(winrt::box_value(L"ButtonBackgroundPointerOver"), brush(0x252c36));
    music.Resources().Insert(winrt::box_value(L"ButtonBackgroundPressed"), brush(0x303741));
    auto caption = horizontal(8);
    musicIcon = Image();
    musicIcon.Width(musicIconSize);
    musicIcon.Height(musicIconSize);
    musicCaption = label("", 0xffffff, 13, 600);
    caption.Children().Append(musicIcon);
    caption.Children().Append(musicCaption);
    music.Content(caption);
    add(left, music);
    auto pointer = [this, life = alive](auto&& sender, x::Input::PointerRoutedEventArgs const& e) {
        if (!*life) return;
        auto pos = e.GetCurrentPoint(sender.template as<x::UIElement>()).Position();
        Vec2 p{pos.X, pos.Y};
        scene.pointer = p;
        if (seeking) scene.position = scene.duration * scene.playerFraction("seek", p.x);
        else if (down == "volume") {
            const float level = scene.playerFraction("volume", p.x);
            volumeDirty = volumeDirty || scene.volume != level || scene.muted;
            scene.volume = level;
            scene.muted = false;
            if (level > 0) lastAudibleVolume = level;
        }
        requestPreview();
    };
    picture.PointerMoved(pointer);
    picture.PointerEntered(pointer);
    picture.PointerExited([this, life = alive](auto&&, auto&&) {
        if (!*life) return;
        scene.pointer.reset();
        requestPreview();
    });
    picture.PointerPressed([this, life = alive, pointer](auto&& sender, x::Input::PointerRoutedEventArgs const& e) {
        if (!*life) return;
        pointer(sender, e);
        pressAt = *scene.pointer;
        down = scene.hit(pressAt);
        seeking = down == "seek";
        positionBeforeDrag = scene.position;
        scene.pressed = down;
        picture.CapturePointer(e.Pointer());
        if (seeking || down == "volume") pointer(sender, e);
        e.Handled(true);
    });
    picture.PointerReleased([this, life = alive, pointer](auto&& sender, x::Input::PointerRoutedEventArgs const& e) {
        if (!*life) return;
        pointer(sender, e);
        auto id = scene.hit(*scene.pointer);
        const bool seek = seeking;
        seeking = false;
        const bool volume = down == "volume";
        const bool same = down == id && std::hypot(scene.pointer->x - pressAt.x, scene.pointer->y - pressAt.y) <= 5;
        down.clear();
        scene.pressed.clear();
        picture.ReleasePointerCapture(e.Pointer());
        if (seek)
            playback("seek");
        else if (!volume && same && !id.empty())
            run(id);
        e.Handled(true);
    });
    picture.PointerCaptureLost([this, life = alive](auto&&, auto&&) {
        if (*life) {
            if (seeking) scene.position = positionBeforeDrag;
            seeking = false;
            down.clear();
            scene.pressed.clear();
            requestPreview();
        }
    });
    left.SizeChanged([this, life = alive](auto&&, auto&&) {
        if (*life) requestPreview();
    });
}

void Window::updateMusicButton()
{
    show(music, !s.live);
    const auto text = scene.session ? "Stop music" : "Start music";
    const auto title = str(text);
    const bool changed = musicCaption.Text() != title;
    if (changed) {
        name(music, text);
        musicCaption.Text(title);
    }
    if (!changed && musicIcon.Source() && musicSymbol.generation == device.generation() &&
        musicSymbol.width == std::ceil(musicIconSize * dpi))
        return;

    // Use the same solid transport icons as the timer controls.
    const auto symbol = scene.session ? Glyph::StopSolid : Glyph::PlaySolid;
    const Rect frame{0, 0, musicIconSize, musicIconSize};
    settings::Scene icon;
    icon.marks = {{settings::Kind::CardGlyph, frame, {255, 255, 255}, musicIconSize, {}, int(symbol)}};
    icon.slice(settings::Part::Preview) = {frame, 0, icon.marks.size()};
    musicSymbol.draw(device, paint, musicIcon, icon, settings::Part::Preview, dpi);
}

void Window::playback(const std::string& id)
{
    if (s.live) return;
    if (id == "session") scene.changeSession(!scene.session);
    if (id == "play") scene.playing = !scene.playing;
    if (id == "mute") {
        if (scene.volume <= 0) {
            scene.volume = lastAudibleVolume;
            scene.muted = false;
        }
        else
            scene.muted = !scene.muted;
    }
    if (id == "repeat") scene.repeat = !scene.repeat;
    if (id == "shuffle") scene.shuffle = !scene.shuffle;
    if (id == "prev" || id == "next") {
        scene.track = 1 - scene.track;
        scene.position = 0;
        scene.duration = scene.track ? 156.888f : 306.504f;
    }
    try {
        if (scene.session)
            audio.sync(scene, id == "seek" || id == "session");
        else
            audio.stop();
    }
    catch (const winrt::hresult_error&) {
        audio.stop();
        scene.changeSession(false);
        notify("Playback unavailable", ToastKind::Error);
    }
    update();
    frame(true);
}

// Keep the last frame, including the independently updated waveform, behind
// the live player. The wallpaper is opaque, so one circular clip suffices.
void Window::revealPlayer()
{
    auto visual = host::ElementCompositionPreview::GetElementVisual(playerLayer);
    visual.Clip(nullptr);
    previousPlayer.Children().Clear();
    host::ElementCompositionPreview::SetElementChildVisual(previousPlayer, nullptr);
    if (!motion() || !art.source || tokens().islandThemeDuration.count() <= 0) return;
    Image old;
    old.Stretch(media::Stretch::Fill);
    old.Source(art.source);
    add(previousPlayer, old);
    if (strip.source && band.Visibility() == x::Visibility::Visible) {
        Image oldBand;
        oldBand.Stretch(media::Stretch::Fill);
        oldBand.HorizontalAlignment(H::Left);
        oldBand.VerticalAlignment(V::Top);
        oldBand.Margin(band.Margin());
        oldBand.Width(band.Width());
        oldBand.Height(band.Height());
        oldBand.Source(strip.source);
        add(previousPlayer, oldBand);
    }
    if (titleVisual) {
        host::ElementCompositionPreview::SetElementChildVisual(playerLayer, nullptr);
        host::ElementCompositionPreview::SetElementChildVisual(previousPlayer, titleVisual);
        titleVisual = nullptr;
        lastTitle.reset();
    }
    art = {};
    strip = {};
    const auto& t = tokens();
    const auto reveal = scene.themeReveal;
    auto batch = visual.Compositor().CreateScopedBatch(mc::CompositionBatchTypes::Animation);
    auto clip = revealCircle(visual, reveal.centre, reveal.radius, t.islandThemeDuration, t.islandThemeEase.c1, t.islandThemeEase.c2);
    batch.Completed([life = alive, visual, clip, oldLayer = previousPlayer](auto&&, auto&&) {
        if (!*life || visual.Clip() != clip) return;
        visual.Clip(nullptr);
        oldLayer.Children().Clear();
        host::ElementCompositionPreview::SetElementChildVisual(oldLayer, nullptr);
    });
    batch.End();
}

void Window::frame(bool full)
{
    if (!shown || !ready || !left) return;
    full = full || previewDirty;
    previewDirty = false;
    const auto time = now();
    if (scene.volumeHover.deadline && time >= *scene.volumeHover.deadline) full = true;
    if (revealEnd.count() && time >= revealEnd) {
        revealEnd = {};
        host::ElementCompositionPreview::GetElementVisual(root).Clip(nullptr);
        if (stage.Children().Size() > 1) stage.Children().RemoveAt(0);
    }
    const Vec2 size{float(left.ActualWidth()), float(left.ActualHeight())};
    if (size.x < 32 || size.y < 32) {
        schedule();
        return;
    }
    if (paintedOpen != scene.open) {
        // A theme reveal retains the previous layout, including its separate
        // scrolling title. Retire both layers before changing player shape.
        host::ElementCompositionPreview::GetElementVisual(playerLayer).Clip(nullptr);
        previousPlayer.Children().Clear();
        host::ElementCompositionPreview::SetElementChildVisual(previousPlayer, nullptr);
        if (titleVisual) titleVisual.IsVisible(false);
        host::ElementCompositionPreview::SetElementChildVisual(playerLayer, nullptr);
        titleVisual = nullptr;
        lastTitle.reset();
        paintedOpen = scene.open;
        full = true;
    }
    auto previous = scene.track;
    try {
        if (std::exchange(volumeDirty, false)) audio.updateLevel(scene);
        if (!s.live && scene.playing && !seeking) audio.tick(scene, time);
    }
    catch (const winrt::hresult_error&) {
        audio.stop();
        scene.changeSession(false);
        notify("Playback unavailable", ToastKind::Error);
        update();
        full = true;
    }
    if (full) updateMusicButton();
    using settings::Part;
    bool bandOnly = !full && scene.playing && previous == scene.track && !scene.moving && scene.slice(Part::Playback).frame.width > 0 &&
                    art.generation == device.generation();
    if (bandOnly)
        scene.updatePlayback(time);
    else {
        if (!s.live && s.cover && scene.session && !scene.tints[scene.track]) scene.tints[scene.track] = coverTint(paint.image(307 + scene.track));
        const bool switching = scene.changingTheme;
        scene.layoutPanel(size, time, readWallClock(), dpi);
        if (switching) revealPlayer();
        syncMarquee();
        // A changing hit target or seek position does not necessarily change
        // the artwork. The two spans exclude the independent playback strip.
        const auto ranges = scene.pixelsFor(Part::Preview);
        bool same = paintedDpi == dpi && art.generation == device.generation() && picture.Source() == art.source;
        for (size_t i = 0; same && i < ranges.size(); ++i)
            same = std::equal(ranges[i].begin(), ranges[i].end(), painted[i].begin(), painted[i].end());
        if (!same) {
            art.draw(device, paint, picture, scene, Part::Preview, dpi);
            for (size_t i = 0; i < ranges.size(); ++i) painted[i].assign(ranges[i].begin(), ranges[i].end());
            paintedDpi = dpi;
        }
    }
    auto r = scene.slice(Part::Playback).frame;
    if (!bandOnly) show(band, r.width > 0);
    if (r.width > 0) {
        if (!bandOnly) {
            band.Width(r.width);
            band.Height(r.height);
            band.Margin({r.x, r.y, 0, 0});
        }
        strip.draw(device, paint, band, scene, Part::Playback, dpi);
    }
    schedule();
}
} // namespace cup::platform::graphite
