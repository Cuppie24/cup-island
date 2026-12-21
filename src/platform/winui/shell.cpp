#include "platform/winui/graphite.h"
#include <cmath>

namespace cup::platform::graphite
{
namespace
{
void rowHeight(Grid const& grid, double value)
{
    ui::RowDefinition def;
    def.Height({std::abs(value), value < 0 ? x::GridUnitType::Star : x::GridUnitType::Pixel});
    grid.RowDefinitions().Append(def);
}

Stack brand(const Palette& p)
{
    auto line = horizontal(10);
    ui::Border pill;
    pill.Width(26);
    pill.Height(15);
    pill.CornerRadius({8, 8, 8, 8});
    pill.Background(brush(p.ink));
    auto bars = horizontal(2);
    bars.HorizontalAlignment(H::Center);
    for (int h : {6, 3, 7, 4}) {
        ui::Border bar;
        bar.Width(h == 6 ? 6 : 2);
        bar.Height(h);
        bar.Background(brush(p.paper));
        bar.CornerRadius({3, 3, 3, 3});
        bars.Children().Append(bar);
    }
    pill.Child(bars);
    line.Children().Append(pill);
    line.Children().Append(label("Cup Island", p.ink, 15, 630));
    return line;
}

constexpr int widths[]{92, 108, 70, 88, 82, 80};
} // namespace

void Window::selectTab(bool animate)
{
    int pos = 0;
    for (int i = 0; i < 6; ++i) {
        const bool active = i == scene.page;
        auto caption = tabs[i].Content().as<Stack>().Children().GetAt(0).as<Label>();
        caption.Foreground(brush(active ? colors.ink : colors.sub));
        caption.FontWeight({uint16_t(active ? 600 : 400)});
        if (active) {
            selection.Width(widths[i]);
            slide(selection, float(pos), animate);
        }
        pos += widths[i] + 6;
    }
}

void Window::build(bool reveal)
{
    const bool restoreFocus = mode && mode.FocusState() == x::FocusState::Keyboard;
    auto y = scroll ? scroll.VerticalOffset() : 0;
    while (stage.Children().Size() > 1) stage.Children().RemoveAt(0);
    if (!reveal)
        stage.Children().Clear();
    else {
        root.IsHitTestVisible(false);
        host::ElementCompositionPreview::GetElementVisual(root).Clip(nullptr);
    }
    revealEnd = {};
    colors = s.light ? day : night;
    root = Grid();
    root.RequestedTheme(s.light ? x::ElementTheme::Light : x::ElementTheme::Dark);
    root.Background(brush(colors.paper));
    rowHeight(root, 62);
    rowHeight(root, -1);
    auto header = columns({0, 0, -1}, 12);
    header.Margin({16, 0, 22, 0});
    const auto hint = s.light ? "Switch settings to dark mode" : "Switch settings to light mode";
    mode = button(hint, "window", true);
    mode.Width(48);
    mode.Height(44);
    mode.Padding({});
    mode.BorderThickness({});
    mode.CornerRadius({12, 12, 12, 12});
    mode.Background(brush(colors.control));
    const auto shade = s.light ? 0u : 0xffffffu;
    mode.Resources().Insert(winrt::box_value(L"ButtonBackgroundPointerOver"), brush(shade, 32));
    mode.Resources().Insert(winrt::box_value(L"ButtonBackgroundPressed"), brush(shade, 44));
    auto symbol = glyph(s.light ? 0xe708 : 0xe706, colors.ink, 21);
    mode.Content(symbol);
    ui::ToolTipService::SetToolTip(mode, winrt::box_value(str(hint)));
    add(header, mode);
    auto logo = brand(colors);
    add(header, logo, 1);
    Grid nav;
    nav.VerticalAlignment(V::Center);
    selection = ui::Border();
    selection.HorizontalAlignment(H::Left);
    selection.Background(brush(colors.fill));
    selection.CornerRadius({6, 6, 6, 6});
    add(nav, selection);
    auto menu = horizontal(6);
    for (int i = 0; i < 6; ++i) {
        auto tab = button(pages[i], "page:" + std::to_string(i), true);
        tab.Padding({});
        tab.Height(34);
        tab.Width(widths[i]);
        auto title = horizontal(6);
        title.Children().Append(label(pages[i], colors.sub, 13));
        auto dot = ui::Border();
        dot.Width(7);
        dot.Height(7);
        dot.CornerRadius({4, 4, 4, 4});
        title.Children().Append(dot);
        tab.Content(title);
        tabs[i] = tab;
        dots[i] = dot;
        menu.Children().Append(tab);
    }
    add(nav, menu);
    // Keep all six tabs reachable if Windows constrains the work area.
    ui::Viewbox bar;
    bar.Stretch(media::Stretch::Uniform);
    bar.HorizontalAlignment(H::Right);
    bar.MaxHeight(34);
    bar.Child(nav);
    add(header, bar, 2);
    add(root, header);
    auto body = columns({-39, -61}, 36);
    body.Margin({34, 30, 34, 30});
    preview();
    add(body, left);
    scroll = ui::ScrollViewer();
    scroll.HorizontalScrollMode(ui::ScrollMode::Disabled);
    scroll.HorizontalScrollBarVisibility(ui::ScrollBarVisibility::Disabled);
    scroll.VerticalScrollBarVisibility(ui::ScrollBarVisibility::Auto);
    scroll.HorizontalContentAlignment(H::Stretch);
    add(body, scroll, 1);
    add(root, body, 0, 1);
    root.SizeChanged([logo, body](auto&&, x::SizeChangedEventArgs const& e) {
        const bool compact = e.NewSize().Width < 960;
        show(logo, !compact);
        body.Margin(compact ? x::Thickness{16, 14, 16, 14} : x::Thickness{34, 30, 34, 30});
        body.ColumnSpacing(compact ? 18 : 36);
        body.ColumnDefinitions().GetAt(0).Width({compact ? 33.0 : 39.0, x::GridUnitType::Star});
    });
    toast = label("", 0xffffff, 13, 500);
    toast.HorizontalAlignment(H::Center);
    toast.VerticalAlignment(V::Bottom);
    auto box = ui::Border();
    box.Background(brush(0x39393b));
    box.CornerRadius({9, 9, 9, 9});
    box.HorizontalAlignment(H::Center);
    box.VerticalAlignment(V::Bottom);
    box.IsHitTestVisible(false);
    toast.Padding({16, 10, 16, 10});
    box.Child(toast);
    box.Margin({0, 0, 0, 20});
    show(toast, false);
    add(root, box, 0, 1);
    refreshPanel();
    update();
    selectTab(false);
    add(stage, root);
    root.UpdateLayout();
    if (restoreFocus) mode.Focus(x::FocusState::Keyboard);
    if (y > 0) scroll.ChangeView(nullptr, winrt::box_value(y).as<wf::IReference<double>>(), nullptr, true);
    if (!reveal) {
        act("page:" + std::to_string(scene.page));
        return;
    }
    // Both roots share the preview image. Only the incoming palette is clipped.
    auto visual = host::ElementCompositionPreview::GetElementVisual(root);
    auto c = visual.Compositor();
    auto circle = c.CreateEllipseGeometry();
    const auto centre = wf::Point{float(mode.ActualWidth()) / 2, float(mode.ActualHeight()) / 2};
    auto p = mode.TransformToVisual(root).TransformPoint(centre);
    float r = std::hypot(std::max(p.X, float(root.ActualWidth()) - p.X), std::max(p.Y, float(root.ActualHeight()) - p.Y)) + 1;
    circle.Center({p.X, p.Y});
    circle.Radius({r, r});
    visual.Clip(c.CreateGeometricClip(circle));
    auto grow = c.CreateVector2KeyFrameAnimation();
    constexpr auto duration = 340ms;
    auto ease = c.CreateCubicBezierEasingFunction({.22f, .65f}, {.28f, 1});
    grow.Duration(duration);
    grow.InsertKeyFrame(0, {0, 0});
    grow.InsertKeyFrame(1, {r, r}, ease);
    circle.StartAnimation(L"Radius", grow);
    // Keep the hover surface stationary as the new symbol fades in.
    auto fade = c.CreateScalarKeyFrameAnimation();
    fade.InsertKeyFrame(0, .25f);
    fade.InsertKeyFrame(1, 1, ease);
    fade.Duration(160ms);
    host::ElementCompositionPreview::GetElementVisual(symbol).StartAnimation(L"Opacity", fade);
    revealEnd = now() + duration + 20ms;
    schedule();
}

void Window::refreshPanel()
{
    bindings.clear();
    hideKeys = nullptr;
    panel = Stack();
    panel.Margin({5, 0, 13, 10});
    contents();
    scroll.Content(panel);
}

void Window::update()
{
    updating = true;
    for (auto& refresh : bindings) refresh();
    for (int i = 0; i < 6; ++i) {
        const bool offered = i == 5 && !s.offer.empty() && !s.installing;
        const bool fresh = std::any_of(s.notices.begin(), s.notices.end(), [i](const auto& n) { return n.page == i; });
        dots[i].Background(brush(fresh ? 0xff4540 : colors.accent));
        show(dots[i], fresh || offered);
        x::Automation::AutomationProperties::SetItemStatus(tabs[i], fresh ? L"New settings" : offered ? L"Update available" : L"");
    }
    auto caption = horizontal(8);
    auto text = scene.session ? "Stop music" : "Start music";
    name(music, text);
    caption.Children().Append(glyph(scene.session ? 0xe71a : 0xe768, 0xffffff, 13));
    caption.Children().Append(label(text, 0xffffff, 13, 600));
    music.Content(caption);
    updating = false;
}
} // namespace cup::platform::graphite
