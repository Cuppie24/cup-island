#include "platform/winui/graphite.h"
#include "platform/theme_reveal.h"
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
        caption.Foreground(brush(active || tabs[i].IsPointerOver() ? colors.ink : colors.sub));
        if (active) {
            // Resize the same highlight on the same timeline as its slide.
            x::Vector3Transition transition{nullptr};
            if (animate) {
                transition = x::Vector3Transition();
                transition.Duration(300ms);
            }
            selection.ScaleTransition(transition);
            selection.Scale({float(widths[i]) / widths[0], 1, 1});
            slide(selection, float(pos), animate);
        }
        pos += widths[i] + 6;
    }
}

void Window::build(bool reveal)
{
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
    rowHeight(root, 56);
    rowHeight(root, -1);
    constexpr double contentWidth = 1200;
    auto header = columns({0, -1}, 8);
    header.MaxWidth(contentWidth);
    header.Margin({14, 0, 14, 0});
    add(header, brand(colors));
    Grid nav;
    nav.VerticalAlignment(V::Center);
    selection = ui::Border();
    selection.Width(widths[0]);
    selection.HorizontalAlignment(H::Left);
    selection.IsHitTestVisible(false);
    selection.Background(brush(colors.fill));
    selection.CornerRadius({6, 6, 6, 6});
    add(nav, selection);
    auto menu = horizontal(6);
    for (int i = 0; i < 6; ++i) {
        auto tab = button(pages[i], "page:" + std::to_string(i), true);
        fixedBackground(tab, brush(colors.fill, 0));
        tab.Padding({});
        tab.Height(34);
        tab.Width(widths[i]);
        auto title = horizontal(6);
        auto caption = label(pages[i], colors.sub, 13, 600);
        title.Children().Append(caption);
        tab.RegisterPropertyChangedCallback(ui::Primitives::ButtonBase::IsPointerOverProperty(),
                                           [this, life = alive, i, caption, palette = colors](x::DependencyObject const& sender, auto&&) {
            if (*life) caption.Foreground(brush(i == scene.page || sender.as<Button>().IsPointerOver() ? palette.ink : palette.sub));
        });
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
    add(header, bar, 1);
    add(root, header);
    // Anchor the flyout directly below the native caption button, outside the centred header.
    themeAnchor = ui::Border();
    themeAnchor.HorizontalAlignment(H::Left);
    themeAnchor.VerticalAlignment(V::Top);
    themeAnchor.Width(1);
    themeAnchor.Height(1);
    themeAnchor.Margin({themeCentre().X, 0, 0, 0});
    themeAnchor.IsHitTestVisible(false);
    add(root, themeAnchor);
    themeMenu();
    auto body = columns({220, -1}, 24);
    previewColumn = body.ColumnDefinitions().GetAt(0);
    previewColumn.MinWidth(previewWidth);
    body.Margin({14, 12, 0, 14});
    preview();
    add(body, left);
    scroll = ui::ScrollViewer();
    scroll.HorizontalScrollMode(ui::ScrollMode::Disabled);
    scroll.HorizontalScrollBarVisibility(ui::ScrollBarVisibility::Disabled);
    scroll.VerticalScrollBarVisibility(ui::ScrollBarVisibility::Auto);
    scroll.HorizontalContentAlignment(H::Stretch);
    add(body, scroll, 1);
    // Keep the content centred in wide windows. Only the content gets a
    // right inset so the scrollbar always sits next to the sizing edge.
    body.SizeChanged([pane = left, view = scroll](auto&& sender, x::SizeChangedEventArgs const& e) {
        const double room = e.NewSize().Width - 14.;
        const double extra = std::max(0., std::floor((room - contentWidth) / 2));
        auto first = sender.template as<Grid>().ColumnDefinitions().GetAt(0);
        const double width = std::clamp(std::round((room - 260) / 2), 220., 440.) + extra;
        if (first.Width().Value != width) first.Width({width, x::GridUnitType::Pixel});
        if (pane.Margin().Left != extra) {
            pane.Margin({extra, 0, 0, 0});
            view.Padding({0, 0, extra, 0});
        }
    });
    add(root, body, 0, 1);
    toastTargets.clear();
    toastCanvas = ui::Canvas();
    Grid::SetRowSpan(toastCanvas, 2);
    add(root, toastCanvas);
    cached = {};
    for (auto& sample : samples) sample = {};
    hideKeys = nullptr;
    refreshPanel();
    update();
    selectTab(false);
    add(stage, root);
    root.UpdateLayout();
    if (y > 0) scroll.ChangeView(nullptr, winrt::box_value(y).as<wf::IReference<double>>(), nullptr, true);
    if (!reveal) {
        act("page:" + std::to_string(scene.page));
        return;
    }
    // Both roots share the preview image. Only the incoming palette is clipped.
    auto visual = host::ElementCompositionPreview::GetElementVisual(root);
    const auto p = themeCentre();
    revealTheme(visual, {p.X, p.Y}, {float(root.ActualWidth()), float(root.ActualHeight())});
    revealEnd = now() + themeRevealDuration + 20ms;
    schedule();
}

void Window::confirm()
{
    // Keep WinUI's focus trap, Escape handling and screen reader support.
    // The message and its actions share one surface without a second footer.
    question = ui::ContentDialog();
    question.XamlRoot(stage.XamlRoot());
    question.RequestedTheme(root.RequestedTheme());
    question.Background(brush(colors.paper));
    question.BorderBrush(brush(colors.outline));
    question.CornerRadius({12, 12, 12, 12});
    auto resources = question.Resources();
    resources.Insert(winrt::box_value(L"ContentDialogTopOverlay"), brush(colors.paper));
    resources.Insert(winrt::box_value(L"ContentDialogSeparatorThickness"), winrt::box_value(x::Thickness{}));
    resources.Insert(winrt::box_value(L"ContentDialogPadding"), winrt::box_value(x::Thickness{22, 20, 22, 18}));
    resources.Insert(winrt::box_value(L"ContentDialogMinHeight"), winrt::box_value(0.));
    resources.Insert(winrt::box_value(L"ContentDialogMaxWidth"), winrt::box_value(392.));

    Stack card;
    card.MaxWidth(346);
    card.Spacing(8);
    const auto& model = *s.confirm;
    name(question, model.title);
    card.Children().Append(label(model.title, colors.ink, 18, 620));
    auto message = label(model.message, colors.sub);
    message.LineHeight(20);
    card.Children().Append(message);

    auto actions = horizontal(8);
    actions.HorizontalAlignment(H::Right);
    actions.Margin({0, 12, 0, 0});
    auto cancel = button("Cancel", {}, true);
    auto enable = button(model.confirmLabel, {});
    if (model.destructive) {
        enable.Foreground(brush(s.light ? 0xb32720 : 0xff6e65));
    }
    else {
        enable.Background(brush(colors.accent));
        enable.BorderThickness({});
        enable.Foreground(brush(s.light ? 0xffffff : 0x101011));
        enable.Resources().Insert(winrt::box_value(L"ButtonBackgroundPointerOver"), brush(s.light ? 0x2269b7 : 0x80b0fa));
        enable.Resources().Insert(winrt::box_value(L"ButtonBackgroundPressed"), brush(colors.accent, 200));
    }
    auto accepted = std::make_shared<bool>(false);
    for (auto const& action : {cancel, enable}) {
        action.MinWidth(76);
        action.Height(32);
        action.Click([dialog = winrt::make_weak(question), accepted, yes = action == enable](auto&&, auto&&) {
            if (auto q = dialog.get()) {
                *accepted = yes;
                q.Hide();
            }
        });
        actions.Children().Append(action);
    }
    card.Children().Append(actions);
    question.Content(card);
    question.Closed([this, life = alive, accepted](auto&& sender, auto&&) {
        if (*life && sender == question && s.confirm) act(*accepted ? "confirm" : "cancel");
    });
    question.ShowAsync();
}

void Window::refreshPanel(int direction)
{
    auto& entry = cached[scene.page];
    if (entry.content) {
        panel = std::move(entry.content);
        bindings = std::move(entry.refresh);
    } else {
        bindings.clear();
        panel = Stack();
        panel.Margin({5, 0, 20, 10});
        contents();
        prepareArrival(panel);
    }
    panel.OpacityTransition(nullptr);
    panel.TranslationTransition(nullptr);
    panel.Opacity(direction ? 0 : 1);
    panel.Translation({12.f * direction, 0, 0});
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
    updating = false;
}
} // namespace cup::platform::graphite
