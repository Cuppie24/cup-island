#include "platform/winui/graphite.h"
#include "platform/watchdog.h"
#include <cmath>

namespace cup::platform::graphite
{
void Window::themeMenu()
{
    // System is a preference in its own right even when its resolved colours
    // already match the current window. Keep the island palette independent.
    constexpr const char* titles[]{"System", "Light", "Dark"};
    constexpr int icons[]{0xe7f4, 0xe706, 0xe708};
    const int selected = s.systemTheme ? 0 : s.light ? 1 : 2;
    const std::string hint = std::string("Window theme · ") + titles[selected];
    name(mode, hint);
    mode.Content(glyph(icons[selected], colors.sub, 16));
    ui::ToolTipService::SetToolTip(mode, winrt::box_value(str(hint)));
    ui::MenuFlyout menu;
    for (int i : {1, 2, 0}) {
        ui::RadioMenuFlyoutItem item;
        item.Text(str(titles[i]));
        item.FontWeight({600});
        item.Icon(glyph(icons[i], colors.sub, 15));
        item.RequestedTheme(root.RequestedTheme());
        item.IsChecked(i == selected);
        item.Click([this, life = alive, i, selected](auto&&, auto&&) {
            if (*life && i != selected) guardedTask("Window theme", [&] { run("window:" + std::to_string(i)); });
        });
        menu.Items().Append(item);
    }
    mode.Flyout(menu);
}

void Window::stylePreview(int style, float progress)
{
    auto& sample = samples[style];
    sample.progress = progress;
    // A notch stays attached. Hybrid loses its shoulders as it floats down.
    // Keep the distinct resting silhouettes from the original thumbnails.
    const bool notch = style == 0;
    float floating = notch ? 0.f : style == 1 ? 1.f : progress;
    float width = notch ? std::lerp(106.f, 132.f, progress) : std::lerp(65.f, 106.f, progress);
    float height = notch ? std::lerp(45.f, 64.f, progress) : std::lerp(16.f, 45.f, progress);
    Rect body{(168 - width) / 2, 10 * floating, width, height};
    settings::Scene tile;
    using enum settings::Kind;
    Rect frame{0, 0, 168, 96};
    tile.marks = {{Picture, frame, {}, 9, {}, SettingsPaint::styleWallpaper},
                  {Lens, body, {22, 22, 23}, 7 + 3 * progress, {}, 0, 5 * (1 - floating)}};
    tile.slice(settings::Part::Preview) = {frame, 0, 2};
    sample.art.draw(device, paint, sample.image, tile, settings::Part::Preview, dpi);

    auto channel = [&](int shift) {
        float base = float((colors.control >> shift) & 255);
        float ink = float((colors.ink >> shift) & 255);
        return uint8_t(std::round(std::lerp(base, ink, progress * .075f)));
    };
    sample.background.Color({255, channel(16), channel(8), channel(0)});
}

void Window::hoverStyle(int style, bool enter)
{
    auto& sample = samples[style];
    const float target = enter ? 1.f : 0.f;
    if (!sample.image || sample.hover.to == target) return;
    // Reverse from the last displayed shape, including rapid re-entry.
    float distance = std::abs(target - sample.progress);
    auto duration = Ms{std::lround((enter ? 260 : 210) * std::sqrt(distance))};
    sample.hover = {sample.progress, target, now(), duration};
    if (!motion()) stylePreview(style, target);
    schedule();
}

void Window::requestPreview()
{
    previewDirty = true;
    schedule();
}

void Window::renderMotion()
{
    const auto time = now();
    for (int i = 0; i < int(samples.size()); ++i) {
        auto& sample = samples[i];
        const auto& t = sample.hover;
        if (!sample.image || sample.progress == t.to) continue;
        const float p = motion() && t.duration.count()
                            ? std::clamp(float((time - t.began).count()) / t.duration.count(), 0.f, 1.f)
                            : 1.f;
        stylePreview(i, std::lerp(t.from, t.to, p * p * (3 - 2 * p)));
    }
    // A thumbnail animation alone should never redraw the large preview.
    if (previewDirty || scene.needsFrames())
        frame(previewDirty);
    else
        schedule();
}
} // namespace cup::platform::graphite
