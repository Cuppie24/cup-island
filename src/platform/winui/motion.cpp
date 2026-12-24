#include "platform/winui/graphite.h"
#include "platform/watchdog.h"
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <cmath>

namespace cup::platform::graphite
{
namespace
{
// A bottom Flyout normally slides from 50 DIPs above its position. Here that
// starts behind the native title bar, outside the XAML island. Animate the
// whole presenter from a visible first frame, including its border and fill.
void animateThemeMenu(x::DependencyObject node)
{
    while (node && !node.try_as<ui::FlyoutPresenter>()) node = media::VisualTreeHelper::GetParent(node);
    if (!node) return;
    auto presenter = node.as<ui::FlyoutPresenter>();
    if (tokens().reducedMotion || !winrt::Windows::UI::ViewManagement::UISettings().AnimationsEnabled()) {
        host::ElementCompositionPreview::SetImplicitHideAnimation(presenter, nullptr);
        return;
    }
    auto c = host::ElementCompositionPreview::GetElementVisual(presenter).Compositor();
    auto ease = c.CreateCubicBezierEasingFunction({.16f, .8f}, {.25f, 1.f});
    auto slide = c.CreateVector3KeyFrameAnimation();
    slide.Target(L"Translation");
    slide.InsertKeyFrame(0, {0, -4, 0});
    slide.InsertKeyFrame(1, {0, 0, 0}, ease);
    slide.Duration(160ms);
    auto fade = c.CreateScalarKeyFrameAnimation();
    fade.Target(L"Opacity");
    fade.InsertKeyFrame(0, .65f);
    fade.InsertKeyFrame(1, 1.f, ease);
    fade.Duration(120ms);
    presenter.StartAnimation(slide);
    presenter.StartAnimation(fade);

    auto hide = c.CreateScalarKeyFrameAnimation();
    hide.Target(L"Opacity");
    hide.InsertKeyFrame(1, 0.f);
    hide.Duration(90ms);
    host::ElementCompositionPreview::SetImplicitHideAnimation(presenter, hide);
}
} // namespace

ui::Flyout makeThemeFlyout(bool light, bool system, std::function<Image(settings::Mark)> render,
                            std::function<void(int)> choose)
{
    const auto colors = light ? day : night;
    // System is a preference in its own right even when its resolved colours
    // already match the current window. Keep the island palette independent.
    constexpr const char* titles[]{"System", "Light", "Dark"};
    constexpr int icons[]{0xe7f4, 0xe706, 0xe708};
    const int selected = system ? 0 : light ? 1 : 2;
    ui::Flyout menu;
    menu.Placement(ui::Primitives::FlyoutPlacementMode::Bottom);
    menu.ShouldConstrainToRootBounds(true);
    menu.AreOpenCloseAnimationsEnabled(false);
    x::Style presenter(winrt::xaml_typename<ui::FlyoutPresenter>());
    auto set = [&](x::DependencyProperty const& property, wf::IInspectable const& value) {
        presenter.Setters().Append(x::Setter(property, value));
    };
    set(Element::MinWidthProperty(), winrt::box_value(0.));
    set(ui::Control::PaddingProperty(), winrt::box_value(x::Thickness{4, 4, 4, 4}));
    set(ui::Control::CornerRadiusProperty(), winrt::box_value(x::CornerRadius{9, 9, 9, 9}));
    set(ui::Control::BackgroundProperty(), brush(colors.paper));
    set(ui::Control::BorderBrushProperty(), brush(colors.outline));
    set(ui::Control::BorderThicknessProperty(), winrt::box_value(x::Thickness{1, 1, 1, 1}));
    menu.FlyoutPresenterStyle(presenter);
    Stack choices;
    name(choices, std::string("Window theme · ") + titles[selected]);
    choices.RequestedTheme(light ? x::ElementTheme::Light : x::ElementTheme::Dark);
    choices.Spacing(2);
    choices.Loaded([](auto&& sender, auto&&) {
        guardedTask("Animating theme menu", [&] { animateThemeMenu(sender.template as<Stack>()); });
    });
    menu.Content(choices);
    // Prepare between frames. Opening also handles an immediate click before the queue runs.
    auto populate = [=](const ui::Flyout& menu) {
        auto choices = menu.Content().as<Stack>();
        if (choices.Children().Size()) return;
        const auto textScale = float(winrt::Windows::UI::ViewManagement::UISettings().TextScaleFactor());
        const Color ink{uint8_t(colors.ink >> 16), uint8_t(colors.ink >> 8), uint8_t(colors.ink)};
        for (int i : {1, 2, 0}) {
            auto item = styledButton(titles[i], colors, light, true);
            auto caption = horizontal(8);
            caption.Children().Append(render({settings::Kind::WindowIcon, {0, 0, 16, 16}, ink, 15, {}, icons[i]}));
            caption.Children().Append(render({settings::Kind::WindowLabel, {0, 0, 58 * textScale, 20 * textScale},
                                                 ink, 13 * textScale, titles[i]}));
            item.Content(caption);
            item.Width(42 + std::ceil(58 * textScale));
            item.Height(std::max(30.f, 10 + std::ceil(20 * textScale)));
            item.Padding({8, 0, 8, 0});
            item.BorderThickness({});
            item.HorizontalContentAlignment(H::Left);
            if (i == selected) fixedBackground(item, brush(colors.fill));
            x::Automation::AutomationProperties::SetItemStatus(item, i == selected ? L"Selected" : L"");
            item.Click([choose, popup = winrt::make_weak(menu), i, selected](auto&&, auto&&) {
                if (auto flyout = popup.get()) flyout.Hide();
                if (i != selected) guardedTask("Window theme", [&] { choose(i); });
            });
            choices.Children().Append(item);
        }
    };
    menu.Opening([populate](auto&& sender, auto&&) { populate(sender.template as<ui::Flyout>()); });
    namespace dispatch = winrt::Microsoft::UI::Dispatching;
    auto queue = dispatch::DispatcherQueue::GetForCurrentThread();
    if (queue) queue.TryEnqueue(dispatch::DispatcherQueuePriority::Low, [weak = winrt::make_weak(menu), populate] {
        if (auto flyout = weak.get()) guardedTask("Preparing theme choices", [&] { populate(flyout); });
    });
    return menu;
}

void Window::themeMenu()
{
    themeFlyout = makeThemeFlyout(s.light, s.systemTheme,
        [this, life = alive](settings::Mark mark) { return *life ? windowInk(std::move(mark)) : Image{nullptr}; },
        [this, life = alive](int i) { if (*life) run("window:" + std::to_string(i)); });
}

bool Window::dismissThemeMenu()
{
    if (!themeFlyout || !themeFlyout.IsOpen()) return false;
    themeFlyout.Hide();
    return true;
}

void Window::showThemeMenu()
{
    if (s.confirm || !themeFlyout || !themeAnchor || dismissThemeMenu()) return;
    themeFlyout.ShowAt(themeAnchor);
}

void Window::stylePreview(int style, float progress)
{
    auto& sample = samples[style];
    sample.progress = progress;
    // All three styles share the compact and expanded dimensions.
    // Notch stays attached and Hybrid loses its shoulders as it floats down.
    float floating = style == 0 ? 0.f : style == 1 ? 1.f : progress;
    float width = std::lerp(65.f, 106.f, progress);
    float height = std::lerp(16.f, 45.f, progress);
    Rect body{(168 - width) / 2, 10 * floating, width, height};
    settings::Scene tile;
    using enum settings::Kind;
    Rect frame{0, 0, 168, 96};
    tile.marks = {{Picture, frame, {}, 9, {}, SettingsPaint::styleWallpaper},
                  {Silhouette, body, {22, 22, 23}, 7 + 3 * progress, {}, 0, 5 * (1 - floating)}};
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
