#include "platform/winui/graphite.h"
#include <winrt/Microsoft.UI.Xaml.Shapes.h>

namespace cup::platform::graphite
{
void Window::contents()
{
    auto title = columns({-1, 0});
    add(title, label(pages[scene.page], colors.ink, 26, 700));
    title.Margin({0, 3, 0, scene.page == 2 ? 13.0 : 23.0});
    panel.Children().Append(title);
    if (scene.page == 3) {
        auto reset = button("Reset shortcuts", "resetkeys");
        auto text = horizontal(7);
        text.Children().Append(glyph(0xe777, colors.ink, 15));
        text.Children().Append(label("Reset shortcuts", colors.ink, 13));
        reset.Content(text);
        add(title, reset, 1);
    }
    switch (scene.page) {
    case 0:
        behaviour();
        break;
    case 1:
        appearance();
        break;
    case 2: {
        toggle("Music wave", "Animate the progress bar during playback", "wave", s.wave);
        toggle("Colours from music", "Use album artwork to colour the expanded island", "cover", s.cover);
        toggle("Use on the pill", "Keep album colours when the island collapses", "compact", s.compact);
        auto compact = panel.Children().GetAt(panel.Children().Size() - 1).as<Grid>();
        bindings.push_back([this, compact] { show(compact, s.cover); });
        segments("Colour fade", "When the track changes", "fade", s.fade, {"Slow", "Medium", "Fast"});
        break;
    }
    case 3:
        shortcuts();
        break;
    case 4:
        heading("Startup");
        toggle("Start with Windows", "Launch Cup Island when you sign in", "start", s.start);
        heading("Preview");
        toggle("Reduce motion", "Limit movement and transitions", "reduce", s.reducePreview);
        row("Restore defaults", "Reset preview playback and motion", button("Reset", "resetPreview"));
        heading("Support");
        row("Diagnostic logs", "Copy the latest logs to the clipboard", button("Copy logs", "logs"));
        break;
    case 5:
        updates();
        break;
    }
}

void Window::behaviour()
{
    heading("Island style", "style");
    auto choices = columns({-1, -1, -1}, 12);
    choices.Margin({0, 9, 0, 12});
    panel.Children().Append(choices);
    const char* names[]{"Notch", "Floating", "Hybrid"};
    const char* details[]{"Always attached", "Always floating", "Floats when expanded"};
    for (int i = 0; i < 3; i++) {
        auto b = button(names[i], "style:" + std::to_string(i), true);
        b.Background(brush(colors.control));
        b.BorderThickness({2, 2, 2, 2});
        b.Padding({4, 4, 4, 10});
        b.HorizontalAlignment(H::Stretch);
        b.HorizontalContentAlignment(H::Stretch);
        b.VerticalContentAlignment(V::Top);
        b.CornerRadius({13, 13, 13, 13});
        Stack content;
        Image art;
        art.Stretch(media::Stretch::Fill);
        // Preserve the 168:96 sample at the actual width of each card.
        content.SizeChanged([art](auto&&, x::SizeChangedEventArgs const& e) {
            art.Height(std::round(e.NewSize().Width * 96 / 168));
        });
        stylePreview(art, i, false);
        content.Children().Append(art);
        b.PointerEntered([this, life = alive, art, i](auto&&, auto&&) {
            if (*life && motion()) stylePreview(art, i, true);
        });
        b.PointerExited([this, life = alive, art, i](auto&&, auto&&) {
            if (*life) stylePreview(art, i, false);
        });
        auto line = columns({-1, 0});
        line.Margin({6, 7, 6, 4});
        add(line, label(names[i], colors.ink, 14, 600));
        auto check = glyph(0xe73e, colors.accent, 14);
        add(line, check, 1);
        content.Children().Append(line);
        auto caption = label(details[i], colors.sub, 12);
        caption.Margin({6, 0, 6, 0});
        content.Children().Append(caption);
        b.Content(content);
        add(choices, b, i);
        bindings.push_back([this, b, check, i] {
            show(check, s.style == i);
            auto outline = brush(colors.accent, s.style == i ? 255 : 0);
            b.BorderBrush(outline);
            b.Resources().Insert(winrt::box_value(L"ButtonBorderBrushPointerOver"), outline);
            b.Resources().Insert(winrt::box_value(L"ButtonBorderBrushPressed"), outline);
            x::Automation::AutomationProperties::SetItemStatus(b, s.style == i ? L"Selected" : L"");
        });
    }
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
    auto less = button("−", "less", true), more = button("+", "more", true);
    for (auto const& button : {less, more}) {
        button.Width(30);
        button.Height(30);
        button.Padding({});
        button.FontSize(16);
    }
    name(less, "Decrease offset");
    name(more, "Increase offset");
    auto step = horizontal();
    step.CornerRadius({7, 7, 7, 7});
    step.Background(brush(colors.control));
    step.BorderBrush(brush(colors.outline));
    step.BorderThickness({1, 1, 1, 1});
    auto amount = label("", colors.ink, 13);
    amount.Width(46);
    amount.TextAlignment(x::TextAlignment::Center);
    step.Children().Append(less);
    step.Children().Append(amount);
    step.Children().Append(more);
    range.Children().Append(step);
    auto gap = row("Floating offset", "Distance from the top of the screen", range);
    auto description = gap.Children().GetAt(0).as<Stack>().Children().GetAt(1).as<Label>();
    bindings.push_back([this, gap, slider, amount, less, more, description] {
        description.Text(s.style == 2 ? L"Gap above the expanded island" : L"Distance from the top of the screen");
        show(gap, s.style != 0);
        if (slider.Value() != s.gap) slider.Value(s.gap);
        amount.Text(str(std::to_string(s.gap) + " px"));
        less.IsEnabled(s.gap > kMinOffset);
        more.IsEnabled(s.gap < kMaxOffset);
    });
    row("Island position", "Move the island to the middle", button("Centre island", "center"));
    heading("Visibility");
    toggle("Hide when idle", "Show a thin line when there are no activities", "idle", s.idle);
    auto jump = horizontal(9);
    auto shortcut = label("", colors.sub, 13);
    jump.Children().Append(shortcut);
    auto go = button("Go to Hide shortcut", "hidekeys");
    go.Content(glyph(0xe72a, colors.ink, 15));
    ui::ToolTipService::SetToolTip(go, winrt::box_value(L"Go to Shortcuts"));
    jump.Children().Append(go);
    bindings.push_back([this, shortcut] {
        if (s.keys.size() > 3) shortcut.Text(str(s.keys[3]));
    });
    row("Hide shortcut", "", jump);
}

void Window::appearance()
{
    heading("Island theme", "theme");
    for (bool light : {false, true}) {
        auto heading = label(light ? "Light" : "Dark", colors.sub, 13, 600);
        heading.Margin({0, light ? 18.0 : 5.0, 0, 10});
        panel.Children().Append(heading);
        Grid choices;
        choices.ColumnSpacing(10);
        choices.RowSpacing(10);
        choices.Margin({0, 0, 0, 8});
        choices.SizeChanged([](auto&& sender, x::SizeChangedEventArgs const& e) {
            // Leave room for the complete theme name, its waveform and the
            // selection ring. Reflow the existing buttons so focus survives.
            auto grid = sender.template as<Grid>();
            const auto width = e.NewSize().Width;
            const unsigned count = width >= 535 ? 4 : width >= 400 ? 3 : width >= 260 ? 2 : 1;
            if (grid.ColumnDefinitions().Size() == count) return;
            grid.ColumnDefinitions().Clear();
            grid.RowDefinitions().Clear();
            for (unsigned i = 0; i < count; ++i) grid.ColumnDefinitions().Append(ui::ColumnDefinition());
            unsigned i = 0;
            for (auto const& tile : grid.Children()) {
                if (i % count == 0) {
                    ui::RowDefinition row;
                    row.Height({1, x::GridUnitType::Auto});
                    grid.RowDefinitions().Append(row);
                }
                auto element = tile.template as<Element>();
                Grid::SetRow(element, i / count);
                Grid::SetColumn(element, i % count);
                ++i;
            }
        });
        panel.Children().Append(choices);
        for (auto& theme : tokens().themes) {
            if (theme.light != light) continue;
            auto b = button(theme.name, "theme:" + theme.name, true);
            Color ink = light ? Color{25, 32, 45} : Color{};
            Color controls = ink;
            for (const auto& c : theme.colors) {
                if (c.token == "titleTextColor") ink = c.color;
                if (c.token == "buttonColor") controls = c.color;
            }
            auto body = columns({-1, 0}, 8);
            auto text = label(theme.name, 0, 13, 500);
            text.TextWrapping(x::TextWrapping::NoWrap);
            text.TextTrimming(x::TextTrimming::CharacterEllipsis);
            text.Foreground(Brush(toUiColor(ink)));
            add(body, text);
            auto wave = horizontal(2);
            for (int height : {5, 12, 17, 12, 5}) {
                ui::Border stroke;
                stroke.Width(2);
                stroke.Height(height);
                stroke.CornerRadius({1, 1, 1, 1});
                stroke.Background(Brush(toUiColor(controls)));
                wave.Children().Append(stroke);
            }
            add(body, wave, 1);
            b.Content(body);
            b.HorizontalAlignment(H::Stretch);
            b.HorizontalContentAlignment(H::Stretch);
            b.Height(38);
            b.CornerRadius({19, 19, 19, 19});
            b.Padding({10, 0, 10, 0});
            const auto base = Brush(toUiColor(theme.island));
            b.Background(base);
            b.Resources().Insert(winrt::box_value(L"ButtonBackgroundPointerOver"), base);
            b.Resources().Insert(winrt::box_value(L"ButtonBackgroundPressed"), base);
            b.BorderBrush(brush(0x888888, 55));
            ui::Border outline;
            outline.BorderThickness({2, 2, 2, 2});
            outline.CornerRadius({23, 23, 23, 23});
            outline.Padding({2, 2, 2, 2});
            outline.Margin({-4, -4, -4, -4});
            outline.Child(b);
            add(choices, outline);
            bindings.push_back([this, b, outline, id = theme.name] {
                outline.BorderBrush(brush(colors.accent, s.themeName == id ? 255 : 0));
                x::Automation::AutomationProperties::SetItemStatus(b, s.themeName == id ? L"Selected" : L"");
            });
        }
    }
    auto spacer = ui::Border();
    spacer.Height(13);
    panel.Children().Append(spacer);
    if (s.glassMax) {
        std::vector<std::string> options{"Off", "Frosted", "Liquid"};
        options.resize(s.glassMax + 1);
        segments("Glass effect", "Available only with dark themes", "glass", s.glass, options);
        segments("Transparency", "", "opacity", s.opacity, {"Low", "Medium", "High"});
    }
    heading("Layout");
    segments("Tab row", "Pages, search and settings", "tabs", s.tabs, {"Top", "Bottom"});
}

void Window::shortcuts()
{
    heading("Anywhere");
    const char* names[]{"Open the island", "Open the activity", "Search apps and files", "Hide shortcut"};
    for (int i = 0; i < std::min(4, int(s.keys.size())); ++i) {
        auto keys = horizontal(6);
        auto edit = button(names[i], "edit:" + std::to_string(i));
        auto reset = button("Reset " + std::string(names[i]), "resetkey:" + std::to_string(i), true);
        reset.Content(glyph(0xe777, colors.sub, 14));
        keys.Children().Append(reset);
        keys.Children().Append(edit);
        if (i == 3) hideKeys = edit;
        bindings.push_back([this, edit, reset, i] {
            edit.Content(winrt::box_value(str(s.record == i ? "Press keys… Esc to cancel" : s.keys.at(i))));
            show(reset, i < int(s.defaults.size()) && s.keys[i] != s.defaults[i] && s.record != i);
        });
        row(names[i], "", keys);
    }
    auto note = label("", colors.sub, 13);
    auto undo = button("Undo", "undokeys");
    auto message = columns({-1, 0}, 10);
    add(message, note);
    add(message, undo, 1);
    panel.Children().Append(message);
    bindings.push_back([this, note, undo] {
        note.Text(str(s.note));
        show(undo, s.undo);
    });
    heading("On the island");
    row("Move between items", "", label("Arrow keys", colors.sub, 13));
    row("Next tab", "", label("Ctrl + Tab", colors.sub, 13));
    row("Previous tab", "", label("Ctrl + Shift + Tab", colors.sub, 13));
}

void Window::updates()
{
    if (!s.offer.empty()) {
        auto install = button(s.installing ? "Installing…" : s.problem.empty() ? "Install update" : "Try again", "install");
        install.Background(brush(colors.accent));
        install.Foreground(brush(s.light ? 0xffffff : 0x101011));
        install.IsEnabled(!s.installing);
        row("Cup Island " + s.offer,
            !s.problem.empty() ? s.problem
            : s.mandatory      ? "Required at next start"
                               : "Cup Island will restart after installation",
            install);
        if (s.download) row("Download installer", "Run the installer manually", button("Download ↗", "download"));
    }
    if (s.canCheck) {
        auto check = button(s.checking ? "Checking…" : "Check now", "check");
        check.IsEnabled(!s.checking && !s.installing);
        row("Check for updates", s.status.empty() ? "Cup Island " + s.version : s.status, check);
    }
    heading("Releases");
    row("Latest release", "Check GitHub manually", button("View latest ↗", "latest"));
    if (s.notes)
        row(s.offer.empty() ? "Current version" : "Available version", s.offer.empty() ? s.version : s.offer, button("What’s new ↗", "notes"));
    row("Release history", "All versions on GitHub", button("View releases ↗", "releases"));
}
} // namespace cup::platform::graphite
