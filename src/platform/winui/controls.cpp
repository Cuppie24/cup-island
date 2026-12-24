#include "platform/winui/graphite.h"
#include "platform/watchdog.h"
#include <cmath>

namespace cup::platform::graphite
{
Brush brush(unsigned rgb, uint8_t a)
{
    return Brush({a, uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)});
}

Label label(const std::string& text, unsigned ink, double size, int weight)
{
    Label t;
    t.Text(str(text));
    t.FontSize(size);
    t.FontWeight({static_cast<uint16_t>(weight)});
    t.Foreground(brush(ink));
    t.VerticalAlignment(V::Center);
    t.TextWrapping(x::TextWrapping::Wrap);
    return t;
}

Image Window::glyph(int code, unsigned ink, float size)
{
    const float box = std::ceil(size / 4) * 4;
    return windowInk({settings::Kind::WindowIcon, {0, 0, box, box},
                      {uint8_t(ink >> 16), uint8_t(ink >> 8), uint8_t(ink)}, size, {}, code});
}

Stack horizontal(double spacing)
{
    Stack line;
    line.Orientation(ui::Orientation::Horizontal);
    line.Spacing(spacing);
    line.VerticalAlignment(V::Center);
    return line;
}

void show(Element const& e, bool visible)
{
    e.Visibility(visible ? x::Visibility::Visible : x::Visibility::Collapsed);
}

void name(Element const& e, const std::string& text)
{
    x::Automation::AutomationProperties::SetName(e, str(text));
}

Grid columns(std::initializer_list<double> widths, double gap)
{
    Grid g;
    g.ColumnSpacing(gap);
    for (auto width : widths) {
        ui::ColumnDefinition col;
        col.Width({std::abs(width), width == 0 ? x::GridUnitType::Auto : width < 0 ? x::GridUnitType::Star : x::GridUnitType::Pixel});
        g.ColumnDefinitions().Append(col);
    }
    return g;
}

void add(Grid const& parent, Element const& child, int col, int row)
{
    Grid::SetColumn(child, col);
    Grid::SetRow(child, row);
    parent.Children().Append(child);
}

void slide(Element const& element, float xPos, bool animate)
{
    if (element.Translation().x == xPos) return;
    if (animate) {
        x::Vector3Transition transition;
        transition.Duration(300ms);
        element.TranslationTransition(transition);
    }
    else
        element.TranslationTransition(nullptr);
    element.Translation({xPos, 0, 0});
}

void prepareArrival(Element const& element)
{
    // Install once per cached page. Begin after layout so the full 230 ms is visible.
    element.Loaded([](auto&& sender, auto&&) {
        auto page = sender.template as<Element>();
        if (page.Opacity() != 0) return;
        x::ScalarTransition fade;
        fade.Duration(230ms);
        x::Vector3Transition move;
        move.Duration(230ms);
        page.OpacityTransition(fade);
        page.TranslationTransition(move);
        page.Opacity(1);
        page.Translation({});
    });
}

Button styledButton(const std::string& text, const Palette& colors, bool light, bool quiet)
{
    Button b;
    name(b, text);
    b.Content(winrt::box_value(str(text)));
    b.MinWidth(0);
    b.MinHeight(0);
    b.FontSize(13);
    b.FontWeight({600});
    b.HorizontalContentAlignment(H::Center);
    b.VerticalContentAlignment(V::Center);
    b.Padding({10, 6, 10, 6});
    b.CornerRadius({6, 6, 6, 6});
    b.Background(brush(colors.control, quiet ? 0 : 255));
    b.BorderBrush(brush(colors.outline, quiet ? 0 : 150));
    b.BorderThickness({1, 1, 1, 1});
    b.Foreground(brush(colors.ink));
    const auto shade = light ? 0u : 0xffffffu;
    auto resource = [&](const wchar_t* key, Brush const& value) { b.Resources().Insert(winrt::box_value(winrt::hstring(key)), value); };
    resource(L"ButtonBackgroundPointerOver", brush(shade, 20));
    resource(L"ButtonBackgroundPressed", brush(shade, 28));
    resource(L"ButtonBorderBrushPointerOver", brush(colors.outline, quiet ? 0 : 255));
    resource(L"ButtonBorderBrushPressed", brush(colors.outline, quiet ? 0 : 255));
    return b;
}

Button Window::button(const std::string& text, const std::string& action, bool quiet)
{
    auto b = styledButton(text, colors, s.light, quiet);
    if (!action.empty())
        b.Click([this, life = alive, action](auto&&, auto&&) {
            if (*life) guardedTask("WinUI settings action", [&] { run(action); });
        });
    return b;
}

// Leave hover and press feedback to the animated surface behind the content.
void fixedBackground(Button const& b, Brush const& fill)
{
    b.Background(fill);
    b.Resources().Insert(winrt::box_value(L"ButtonBackgroundPointerOver"), fill);
    b.Resources().Insert(winrt::box_value(L"ButtonBackgroundPressed"), fill);
}

void Window::badge(const Stack& line, const std::string& key)
{
    if (key.empty()) return;
    ui::Border mark;
    mark.Background(brush(0xff4540));
    mark.CornerRadius({9, 9, 9, 9});
    mark.VerticalAlignment(V::Center);
    line.Children().Append(mark);
    bindings.push_back([this, mark, key] {
        bool tag = false, nested = false;
        for (const auto& n : s.notices) {
            if (n.row != key) continue;
            if (n.nested)
                nested = true;
            else
                tag = true;
        }
        show(mark, tag || nested);
        if (tag && !mark.Child()) mark.Child(label("New", 0xffffff, 11, 650));
        if (!tag) mark.Child(nullptr);
        mark.Height(tag ? 18 : 7);
        mark.MinWidth(7);
        mark.Padding(tag ? x::Thickness{6, 0, 6, 0} : x::Thickness{});
        name(mark, tag ? "New" : "New setting inside");
    });
}

Grid Window::row(std::string title, std::string detail, const Element& control, const std::string& key)
{
    auto g = columns({-1, 0}, 12);
    const bool dependent = key == "compact" || key == "fade";
    if (dependent) g.Margin({22, 0, 0, 0});
    g.MinHeight(detail.empty() ? 52 : 66);
    g.Padding({0, 9, 0, 9});
    Stack lines;
    lines.VerticalAlignment(V::Center);
    lines.Spacing(3);
    // A horizontal StackPanel measures the title at infinite width and
    // lets long text collide with the control when the window is narrow.
    auto caption = columns({-1, 0}, 8);
    caption.HorizontalAlignment(H::Left);
    add(caption, label(title, colors.ink, dependent ? 14 : 15, dependent ? 550 : 600));
    auto marks = horizontal();
    badge(marks, key);
    add(caption, marks, 1);
    lines.Children().Append(caption);
    if (!detail.empty()) lines.Children().Append(label(detail, colors.sub, 13));
    add(g, lines);
    add(g, control, 1);
    panel.Children().Append(g);
    return g;
}

void Window::heading(const std::string& title, const std::string& key)
{
    auto line = horizontal(8);
    line.Margin({0, panel.Children().Size() > 1 ? 19.0 : 0.0, 0, 6});
    line.Children().Append(label(title, colors.ink, 17, 650));
    badge(line, key);
    panel.Children().Append(line);
}

void Window::toggle(std::string title, std::string detail, std::string key, const bool& value)
{
    auto b = button(title, {}, true);
    b.Padding({});
    b.BorderThickness({});
    b.Height(32);
    b.CornerRadius({10, 10, 10, 10});
    ui::Border track, knob;
    track.Width(34);
    track.Height(20);
    track.CornerRadius({10, 10, 10, 10});
    knob.HorizontalAlignment(H::Left);
    knob.Width(14);
    knob.Height(14);
    knob.CornerRadius({7, 7, 7, 7});
    knob.Margin({3, 0, 0, 0});
    knob.Background(brush(0xffffff));
    track.Child(knob);
    b.Content(track);
    b.Click([this, life = alive, key, &value](auto&&, auto&&) {
        if (*life) run(key + (value ? ":0" : ":1"));
    });
    bindings.push_back([this, track, knob, b, &value, initial = true]() mutable {
        track.Background(brush(value ? colors.accent : s.light ? 0xbdbdbb : 0x515153));
        x::Automation::AutomationProperties::SetItemStatus(b, value ? L"On" : L"Off");
        slide(knob, value ? 14.f : 0.f, !initial && motion());
        initial = false;
    });
    row(title, detail, b, key);
}

void Window::segments(std::string title, std::string detail, std::string key, const int& value, std::vector<std::string> labels)
{
    const float width = key == "tabs" ? 72.f : key == "glass" ? 61.f : 65.f;
    Grid group;
    name(group, title);
    group.VerticalAlignment(V::Center);
    group.CornerRadius({7, 7, 7, 7});
    group.Background(brush(colors.fill));
    group.Padding({3, 3, 3, 3});
    ui::Border marker;
    marker.HorizontalAlignment(H::Left);
    marker.IsHitTestVisible(false);
    marker.Width(width);
    marker.CornerRadius({5, 5, 5, 5});
    marker.Background(brush(colors.selected));
    add(group, marker);
    auto choices = horizontal(2);
    std::vector<Button> options;
    for (const auto& text : labels) {
        auto b = button(text, key + ":" + std::to_string(options.size()), true);
        b.Width(width);
        b.Height(27);
        b.Padding({});
        b.HorizontalContentAlignment(H::Center);
        b.VerticalContentAlignment(V::Center);
        auto caption = label(text, colors.sub, 13, 600);
        caption.TextLineBounds(x::TextLineBounds::Tight);
        caption.TextWrapping(x::TextWrapping::NoWrap);
        if (key == "islandMode") {
            constexpr int icons[]{0xe706, 0xe708, 0xe7f4};
            const auto i = options.size();
            Grid symbol;
            auto idle = glyph(icons[i], colors.sub);
            auto active = glyph(icons[i], colors.ink);
            add(symbol, idle);
            add(symbol, active);
            b.Content(symbol);
            ui::ToolTipService::SetToolTip(b, winrt::box_value(str(text)));
            bindings.push_back([idle, active, &value, i] {
                show(idle, value != int(i));
                show(active, value == int(i));
            });
        } else b.Content(caption);
        choices.Children().Append(b);
        options.push_back(b);
    }
    add(group, choices);
    auto line = row(title, detail, group, key);
    bindings.push_back([this, line, key, marker, options, width, &value, last = -1]() mutable {
        bool visible = key != "opacity" || s.glass != 0;
        if (key == "fade") visible = s.cover;
        if (key == "glass" || key == "opacity")
            for (const auto& theme : tokens().themes)
                if (s.themeName == theme.name && theme.light) visible = false;
        show(line, visible);
        if (!visible) {
            last = -1;
            return;
        }
        if (last == value) return;
        // Set the initial position before installing transitions. Theme-only
        // updates leave a moving indicator on its original timeline.
        slide(marker, (width + 2) * value, last >= 0 && motion());
        for (int i = 0; i < int(options.size()); ++i) {
            if (key != "islandMode")
                options[i].Content().as<Label>().Foreground(brush(value == i ? colors.ink : colors.sub));
            x::Automation::AutomationProperties::SetItemStatus(options[i], value == i ? L"Selected" : L"");
        }
        last = value;
    });
}

void Window::floatingOffset()
{
    auto range = horizontal(9);
    ui::Slider slider;
    name(slider, "Floating offset");
    slider.Width(140);
    slider.Foreground(brush(colors.accent));
    slider.IsThumbToolTipEnabled(false); // The stepper already shows the exact offset.
    const auto track = brush(s.light ? 0xdededc : 0x48494d);
    slider.Background(track);
    for (auto suffix : {L"", L"PointerOver", L"Pressed"}) {
        auto resource = [&](std::wstring key, Brush const& color) {
            slider.Resources().Insert(winrt::box_value(winrt::hstring(key + suffix)), color);
        };
        resource(L"SliderTrackValueFill", brush(colors.accent));
        resource(L"SliderTrackFill", track);
        resource(L"SliderThumbBackground", brush(0xffffff));
    }
    slider.Resources().Insert(winrt::box_value(L"SliderOuterThumbBackground"), brush(colors.accent, 56));
    slider.Resources().Insert(winrt::box_value(L"SliderThumbBorderBrush"), brush(0, 0));
    slider.Minimum(kMinOffset);
    slider.Maximum(kMaxOffset);
    slider.StepFrequency(1);
    slider.Value(s.gap);
    slider.ValueChanged([this, life = alive](auto&&, ui::Primitives::RangeBaseValueChangedEventArgs const& e) {
        if (*life && !updating) run("gap:" + std::to_string(int(std::round(e.NewValue()))));
    });
    range.Children().Append(slider);
    auto less = button("Decrease offset", "less", true), more = button("Increase offset", "more", true);
    less.Content(glyph(0xe738, colors.ink, 12)); // Minus
    more.Content(glyph(0xe710, colors.ink, 12)); // Plus
    for (auto const& button : {less, more}) {
        button.Width(30);
        button.Height(30);
        button.Padding({});
    }
    auto step = horizontal();
    step.CornerRadius({7, 7, 7, 7});
    step.Background(brush(colors.control));
    step.BorderBrush(brush(colors.outline));
    step.BorderThickness({1, 1, 1, 1});
    auto amount = label("", colors.ink, 13, 600);
    amount.Width(46);
    amount.TextAlignment(x::TextAlignment::Center);
    step.Children().Append(less);
    step.Children().Append(amount);
    step.Children().Append(more);
    range.Children().Append(step);
    auto gap = row("Floating offset", "Distance from the top of the screen", range);
    gap.SizeChanged([slider](auto&&, x::SizeChangedEventArgs const& e) {
        slider.Width(std::clamp(double(e.NewSize().Width) - 342, 88., 140.));
    });
    auto description = gap.Children().GetAt(0).as<Stack>().Children().GetAt(1).as<Label>();
    bindings.push_back([this, gap, slider, amount, less, more, description] {
        description.Text(s.style == 2 ? L"Gap above the expanded island" : L"Distance from the top of the screen");
        show(gap, s.style != 0);
        if (slider.Value() != s.gap) slider.Value(s.gap);
        amount.Text(str(std::to_string(s.gap) + " px"));
        less.IsEnabled(s.gap > kMinOffset);
        more.IsEnabled(s.gap < kMaxOffset);
    });
}
} // namespace cup::platform::graphite
