#pragma once
// This is a WinUI 3 XAML Island inside the existing provider HWND. All
// user preferences and commands still go through SettingsProvider.
#include "platform/settings_surface.h"
#include "platform/settings_media.h"
#include "platform/settings_paint.h"
#include "providers/system/settings_window.h"
// WinBase.h's GetCurrentTime macro collides with XAML's animation ABI.
#undef GetCurrentTime
#include <winrt/Microsoft.UI.h>
#include <winrt/Microsoft.UI.Composition.h>
#include <winrt/Microsoft.UI.Content.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Hosting.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.UI.Text.h>
#include <algorithm>
#include <array>
#include <chrono>

namespace cup::platform::graphite
{
namespace x = winrt::Microsoft::UI::Xaml;
namespace ui = x::Controls;
namespace media = x::Media;
namespace host = x::Hosting;
namespace mc = winrt::Microsoft::UI::Composition;
using Brush = media::SolidColorBrush;
using H = x::HorizontalAlignment;
using V = x::VerticalAlignment;
using Element = x::FrameworkElement;
using Button = ui::Button;
using Grid = ui::Grid;
using Stack = ui::StackPanel;
using Label = ui::TextBlock;
using Image = ui::Image;
using Bitmap = media::Imaging::SurfaceImageSource;
using namespace std::chrono_literals;

struct Palette
{
    unsigned paper, ink, sub, control, fill, selected, outline, accent;
};
constexpr Palette night{0x1d1d1e, 0xededed, 0xaeafb3, 0x29292b, 0x323234, 0x505052, 0x414144, 0x649ff4};
constexpr Palette day{0xffffff, 0x292927, 0x676765, 0xf4f4f3, 0xefefed, 0xffffff, 0xdededc, 0x2878d0};
inline constexpr const char* pages[]{"Behaviour", "Appearance", "Music", "Shortcuts", "General", "Updates"};
inline Ms now()
{
    return std::chrono::duration_cast<Ms>(std::chrono::steady_clock::now().time_since_epoch());
}
inline winrt::hstring str(const std::string& text)
{
    return winrt::to_hstring(text);
}
Brush brush(unsigned rgb, uint8_t a = 255);
Label label(const std::string& text, unsigned ink, double size = 14, int weight = 400);
Stack horizontal(double spacing = 0);
void show(Element const& e, bool visible);
void name(Element const& e, const std::string& text);
Grid columns(std::initializer_list<double> widths, double gap = 0);
void add(Grid const& parent, Element const& child, int col = 0, int row = 0);
void slide(Element const& element, float x, bool animate);
void prepareArrival(Element const& element);
void fixedBackground(Button const& button, Brush const& fill);
struct Surface
{
    Bitmap source{nullptr};
    int width = 0, height = 0;
    std::uint64_t generation = 0;
    void draw(GraphicsDevice& device, SettingsPaint& paint, const Image& image, const settings::Scene& scene, settings::Part part,
              float scale, bool windowText = false);
};

struct ControlInk {
    winrt::weak_ref<Image> image;
    settings::Mark mark; // measured in DIPs before it is rasterized
    Surface surface;
};

struct StyleSample
{
    Surface art;
    Image image{nullptr};
    Brush background{nullptr};
    settings::Tween hover;
    float progress = 0;
};

Button styledButton(const std::string& text, const Palette& colors, bool light, bool quiet);
void paintControlInk(GraphicsDevice& device, SettingsPaint& paint, float dpi, ControlInk& ink, const Image& image);
ui::Flyout makeThemeFlyout(bool light, bool system, std::function<Image(settings::Mark)> render,
                            std::function<void(int)> choose);
void ensureRuntime();
void shutdownRuntime();

struct Window
{
    HWND parent;
    GraphicsDevice& device;
    SettingsSurface::Action act;
    SettingsSurface::Notice notice;
    SettingsPaint paint;
    SettingsMedia audio;
    settings::Scene scene;
    SettingsState& s = scene.state;
    host::DesktopWindowXamlSource source;
    wuc::SpriteVisual paper{nullptr};
    winrt::Windows::Graphics::RectInt32 viewport{};
    Vec2 minTrack{};
    double previewWidth = 220;
    ui::ColumnDefinition previewColumn{nullptr};
    Grid stage, root{nullptr}, left{nullptr};
    ui::ScrollViewer scroll{nullptr};
    Stack panel{nullptr};
    Grid playerLayer{nullptr}, previousPlayer{nullptr};
    void clearPlayerReveal();
    void revealPlayer();
    void syncMarquee();
    mc::SpriteVisual titleVisual{nullptr};
    std::optional<settings::Mark> lastTitle;
    std::uint64_t titleGeneration = 0;
    Image picture{nullptr}, band{nullptr}, musicIcon{nullptr};
    Button music{nullptr}, hideKeys{nullptr};
    ui::Border themeAnchor{nullptr};
    ui::Flyout themeFlyout{nullptr};
    Rect themeFrame{};
    wf::Point themeCentre() const
    {
        // The caption sits above the XAML island. Convert client pixels to island DIPs.
        return {(themeFrame.x + themeFrame.width / 2 - viewport.X) / dpi, -themeFrame.height / (2 * dpi)};
    }
    Label musicCaption{nullptr};
    ui::Canvas toastCanvas{nullptr};
    std::map<std::uint64_t, ui::Border> toastTargets;
    Surface art, strip, musicSymbol;
    std::array<std::vector<settings::Mark>, 2> painted;
    float paintedDpi = 0;
    bool paintedOpen = true;
    std::array<StyleSample, 3> samples;
    std::vector<ControlInk> controlInk;
    std::uint64_t inkGeneration = 0;
    float lastIconEmbolden = -1, lastTextContrast = -1;
    winrt::event_token rendering{};
    bool previewDirty = false;
    bool volumeDirty = false;
    Palette colors = night;
    std::vector<std::function<void()>> bindings;
    struct CachedPage {
        Stack content{nullptr};
        std::vector<std::function<void()>> refresh;
    };
    std::array<CachedPage, 6> cached;
    std::array<Button, 6> tabs{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    std::array<ui::Border, 6> dots{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    ui::Border selection{nullptr};
    ui::ContentDialog question{nullptr};
    bool ready = false, shown = true, updating = false, seeking = false;
    float dpi = 1;
    Ms revealEnd{};
    std::string down;
    Vec2 pressAt;
    float positionBeforeDrag = 0;
    static constexpr float defaultAudibleVolume = .45f;
    float lastAudibleVolume = defaultAudibleVolume;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    Window(HWND hwnd, GraphicsDevice& graphics, wuc::ContainerVisual const& hostRoot, SettingsSurface::Action action,
           SettingsSurface::Notice post = {});
    ~Window();
    void sync(Rect themeButton, SettingsState state);
    void updateMinimum(int top, float displayScale);
    void visible(bool value);
    void build(bool reveal);
    void navigate(int index, bool animate = true);
    void update();
    void run(std::string message);
    void notify(std::string message, ToastKind kind = ToastKind::Neutral);
    void syncToasts(Rect pane, const std::vector<ToastScene>& toasts);
    void confirm();
    void frame(bool full = false);
    void schedule();
    void requestPreview();
    void renderMotion();
    void preview();
    void updateMusicButton();
    void playback(const std::string& action);
    void stylePreview(int style, float progress);
    void hoverStyle(int style, bool enter);
    void themeMenu();
    void showThemeMenu();
    bool dismissThemeMenu();
    Image glyph(int code, unsigned ink, float size = 16);
    Image windowInk(settings::Mark mark);
    void drawControlInk(ControlInk& ink, const Image& image);
    Button button(const std::string& text, const std::string& action, bool quiet = false);
    Grid row(std::string title, std::string detail, const Element& control, const std::string& key = {});
    void heading(const std::string& title, const std::string& key = {});
    void badge(const Stack& line, const std::string& key);
    void toggle(std::string title, std::string detail, std::string key, const bool& value);
    void segments(std::string title, std::string detail, std::string key, const int& value, std::vector<std::string> labels);
    void contents();
    void behaviour();
    void floatingOffset();
    void appearance();
    void shortcuts();
    void updates();
    void refreshPanel(int direction = 0);
    void selectTab(bool animate);
    bool motion() const { return !scene.reduced(); }
};
} // namespace cup::platform::graphite
