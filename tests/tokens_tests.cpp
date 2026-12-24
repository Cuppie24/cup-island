// tokens.json parsing: round trip, partial files, and every kind of mistake
// a person tuning values by hand is likely to make.

#include "core/snap_bar.h"
#include "core/motion.h"
#include "core/tokens_json.h"
#include "expect.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

namespace cup::test {
namespace {

bool mentions(const TokensParse& p, const std::string& text)
{
    for (const auto& problem : p.problems)
        if (problem.find(text) != std::string::npos) return true;
    return false;
}

// WCAG contrast ratio of a (possibly translucent) colour drawn over an opaque one.
double contrast(Color fg, Color bg)
{
    auto luminance = [](double r, double g, double b) {
        auto linear = [](double v) { v /= 255; return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
        return 0.2126 * linear(r) + 0.7152 * linear(g) + 0.0722 * linear(b);
    };
    double a = fg.a / 255.0;
    auto blend = [&](std::uint8_t f, std::uint8_t b) { return f * a + b * (1 - a); };
    double l1 = luminance(blend(fg.r, bg.r), blend(fg.g, bg.g), blend(fg.b, bg.b)), l2 = luminance(bg.r, bg.g, bg.b);
    return (std::max(l1, l2) + 0.05) / (std::min(l1, l2) + 0.05);
}

} // namespace

void runTokensTests()
{
    // Round trip: what toJson writes, parseTokens reads back identically.
    TokensParse roundTrip = parseTokens(toJson(Tokens{}));
    expect(roundTrip.ok() && roundTrip.tokens == Tokens{}, "toJson -> parseTokens round-trips the defaults");

    // The shipped file is valid: no typos, no stale names.
    std::ifstream in(CUP_TOKENS_FILE);
    std::string shipped{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    TokensParse fromFile = parseTokens(shipped);
    expect(!shipped.empty() && fromFile.ok(), "assets/tokens.json parses without problems");
    for (const auto& problem : fromFile.problems) expect(false, "assets/tokens.json: " + problem);

    // Partial file: given keys apply, the rest keep defaults.
    TokensParse partial = parseTokens(R"({ "morphDurationMs": 450, "expandedSize": [400, 120],
        "morphEase": [0.2, 0, 0, 1] })");
    expect(partial.ok(), "partial file is fine");
    expect(partial.tokens.morphDuration == Ms{ 450 }, "duration applied");
    expect(partial.tokens.expandedSize == Vec2{ 400, 120 }, "size applied");
    expect(partial.tokens.morphEase == Bezier{ { 0.2f, 0 }, { 0, 1 } }, "easing applied");
    expect(partial.tokens.alertDuration == Tokens{}.alertDuration, "untouched keys keep defaults");
    expect(parseTokens("{}").ok(), "empty object is fine");

    // Mistakes are reported with a line number and nothing is applied.
    TokensParse typo = parseTokens("{\n  \"morphDurationMS\": 400\n}");
    expect(!typo.ok() && mentions(typo, "line 2") && mentions(typo, "unknown token"), "unknown key is reported with its line");
    expect(mentions(parseTokens(R"({"expandedSize": 400})"), "expected [width, height]"), "size needs two numbers");
    expect(mentions(parseTokens(R"({"morphDurationMs": [300]})"), "expected a number"), "duration needs a number");
    expect(mentions(parseTokens(R"({"alertDurationMs": -1})"), "must not be negative"), "negative duration rejected");
    expect(mentions(parseTokens(R"({"morphEase": [1.5, 0, 0, 1]})"), "within 0..1"), "bezier x out of range rejected");
    expect(mentions(parseTokens(R"({"alertQueueCapacity": 0})"), "whole number >= 1"), "queue capacity must be >= 1");
    expect(mentions(parseTokens(R"({"pressScale": 1, "pressScale": 2})"), "appears twice"), "duplicate key rejected");
    expect(mentions(parseTokens("{\n\"pressScale\": 0.9\n\"alertDurationMs\": 1}"), "line 3: expected '}'"), "missing comma is a syntax error");
    expect(mentions(parseTokens(R"({"pressScale": abc})"), "expected a number"), "non-number rejected");
    expect(!parseTokens("").ok(), "empty file rejected");
    expect(!parseTokens(R"({"pressScale": 1} extra)").ok(), "trailing text rejected");
    expect(parseTokens(R"({"alertSize": [300, 60]})").tokens.alertSize == Vec2{ 300, 60 }, "alert size applied");

    // Colours: [r, g, b] opaque, or [r, g, b, alpha] with alpha 0..1, like CSS rgba().
    TokensParse colours = parseTokens(R"({ "islandColor": [10, 20, 30], "trackColor": [255, 255, 255, 0.5] })");
    expect(colours.ok() && colours.tokens.islandColor == Color{ 10, 20, 30, 255 }, "rgb colour applied, opaque");
    expect(colours.tokens.trackColor == Color{ 255, 255, 255, 128 }, "alpha 0..1 applied");
    expect(mentions(parseTokens(R"({"islandColor": [0, 0]})"), "expected [r, g, b]"), "colour needs 3 or 4 numbers");
    expect(mentions(parseTokens(R"({"islandColor": [0, 0, 256]})"), "0..255"), "channel out of range rejected");
    expect(mentions(parseTokens(R"({"islandColor": [0, 0, 1.5]})"), "0..255"), "fractional channel rejected");
    expect(mentions(parseTokens(R"({"islandColor": [0, 0, 0, 2]})"), "alpha must be within 0..1"), "alpha out of range rejected");
    // The themes live only in tokens.json: tokens.h has no copy of their colours.
    Tokens shippedPlain = fromFile.tokens;
    shippedPlain.themes.clear();
    expect(shippedPlain == Tokens{}, "the shipped file matches the defaults in tokens.h");

    // Themes (decision 022): name -> the colour tokens it changes. Dark or light,
    // every shipped one keeps its text readable on its island.
    const auto& shippedThemes = fromFile.tokens.themes;
    expect(shippedThemes.size() >= 3 && shippedThemes[0].name == "Graphite" && !shippedThemes[0].light && shippedThemes[1].name == "Midnight" &&
               shippedThemes[1].colors.empty(),
           "Graphite is listed first (decision 226); Midnight, the default, is the colours as written");
    for (const Theme& theme : shippedThemes) {
        Tokens themed = withTheme(fromFile.tokens, theme.name);
        expect(contrast(themed.titleTextColor, themed.islandColor) >= 7 && contrast(themed.bodyTextColor, themed.islandColor) >= 4.5 &&
               contrast(themed.captionTextColor, themed.islandColor) >= 3, "readable text: " + theme.name);
        expect(themed.artHoverGlyphColor == fromFile.tokens.artHoverGlyphColor, "the art's open glyph stays light: " + theme.name);
        // The shadow stays black in every theme: a coloured one reads as a halo.
        // Light themes may only make it fainter (decision 022).
        Color shadow = themed.shadowColor, base = fromFile.tokens.shadowColor;
        expect(shadow.r == 0 && shadow.g == 0 && shadow.b == 0 && shadow.a <= base.a, "a black shadow: " + theme.name);
    }
    // Settings lists them in two groups (decision 030), by how pale the island ends up.
    auto lightCount = std::count_if(shippedThemes.begin(), shippedThemes.end(), [](const Theme& t) { return t.light; });
    expect(!shippedThemes[0].light && lightCount >= 6 && shippedThemes.size() - lightCount >= 6, "dark and light themes ship, several of each");
    for (const char* light : { "Paper", "Sorbet", "Mint", "Lavender", "Sand", "Sky" })
        expect(std::any_of(shippedThemes.begin(), shippedThemes.end(), [&](const Theme& t) { return t.name == light && t.light; }),
               std::string("a light theme: ") + light);
    TokensParse paleFile = parseTokens(R"({ "islandColor": [250, 250, 250], "themes": { "Plain": {}, "Night": { "islandColor": [0, 0, 0] } } })");
    expect(paleFile.ok() && paleFile.tokens.themes[0].light && !paleFile.tokens.themes[1].light,
           "a theme that keeps the file's island is as light as the file");
    expect(paleFile.tokens.themes[0].island == Color{ 250, 250, 250 } && paleFile.tokens.themes[1].island == Color{ 0, 0, 0 } &&
           paleFile.tokens.themes[1].accent == Tokens{}.liveColor, "each theme's island and accent, for its swatch");
    TokensParse themes = parseTokens(R"({ "themes": {
        "Plain": {},
        "Grape": { "islandColor": [24, 9, 42], "liveColor": [191, 90, 242, 0.5] } } })");
    expect(themes.ok() && themes.tokens.themes.size() == 2 && themes.tokens.themes[1].name == "Grape", "themes parse, in order");
    Tokens grape = withTheme(themes.tokens, "Grape");
    expect(grape.islandColor == Color{ 24, 9, 42 } && grape.liveColor == Color{ 191, 90, 242, 128 }, "a theme's colours apply");
    expect(grape.titleTextColor == Tokens{}.titleTextColor && grape.themes == themes.tokens.themes, "the rest stay as written");
    expect(withTheme(themes.tokens, "Nope") == themes.tokens && withTheme(themes.tokens, "Plain") == themes.tokens,
           "an unknown or empty theme changes nothing");
    TokensParse themesBack = parseTokens(toJson(themes.tokens));
    expect(themesBack.ok() && themesBack.tokens == themes.tokens, "themes round-trip through toJson");
    expect(mentions(parseTokens("{\n\"themes\": {\n\"A\": { \"tabHeight\": 4 } } }"), "line 3") &&
           mentions(parseTokens(R"({"themes": {"A": {"tabHeight": 4}}})"), "not a colour token"), "a theme only recolours");
    expect(mentions(parseTokens(R"({"themes": {"A": {"islandColr": [0, 0, 0]}}})"), "unknown token"), "a typo in a theme is reported");
    expect(mentions(parseTokens(R"({"themes": {"A": {"islandColor": [0, 0, 300]}}})"), "0..255"), "a theme's colours are checked");
    expect(mentions(parseTokens(R"({"themes": {"A": {}, "A": {}}})"), "appears twice"), "theme names are unique");
    expect(mentions(parseTokens(R"({"themes": {"": {}}})"), "needs a name"), "a theme needs a name");
    expect(mentions(parseTokens(R"({"themes": {"A": {"islandColor": [0, 0, 0], "islandColor": [1, 1, 1]}}})"), "appears twice"),
           "a colour appears once per theme");
    expect(!parseTokens(R"({"themes": [1, 2]})").ok(), "themes must be an object");

    // Display scaling: lengths grow with the display's scale times islandScale; nothing else does.
    Tokens d{};
    float k = 1.5f * d.islandScale;
    Tokens x = scaleTokens(d, 1.5f);
    expect(x.settingsWindowMinSize == Vec2{ d.settingsWindowMinSize.x * 1.5f, d.settingsWindowMinSize.y * 1.5f },
           "the Settings minimum follows display DPI independently of island size");
    expect(x.liftStartDistance == d.liftStartDistance * 1.5f && x.liftDetach == d.liftDetach * 1.5f &&
           x.liftAttach == d.liftAttach * 1.5f && x.liftCatchDuration == d.liftCatchDuration,
           "pill gesture distances follow display DPI independently of the island size");
    expect(x.expandedSize == Vec2{ d.expandedSize.x * k, d.expandedSize.y * k } && x.canvas.y == d.canvas.y * k, "sizes scale");
    expect(x.bodyFontSize == d.bodyFontSize * k && x.expandedPadding == d.expandedPadding * k &&
           x.dragStartDistance == d.dragStartDistance * k && x.marqueeSpeed == d.marqueeSpeed * k,
           "fonts, paddings, distances and px/s speeds scale");
    expect(x.pressScale == d.pressScale && x.buttonPressScale == d.buttonPressScale && x.islandScale == d.islandScale &&
           x.primaryHoverOpacity == d.primaryHoverOpacity && x.playGlyphNudge == d.playGlyphNudge,
           "factors don't, the size knob and shares (a hover's opacity, ▶'s nudge) included");
    expect(x.morphDuration == d.morphDuration && x.morphEase == d.morphEase && x.alertQueueCapacity == d.alertQueueCapacity &&
           x.islandColor == d.islandColor, "durations, curves, counts and colours don't");
    Tokens asWritten = d;
    asWritten.islandScale = 1.0f;
    expect(scaleTokens(asWritten, 1.0f) == asWritten, "100% and islandScale 1: the sizes as written");
    expect(scaleTokens(d, 1.0f).expandedSize.x == d.expandedSize.x * d.islandScale, "islandScale alone makes it more compact");

    // Colour-only changes (a theme, a cover) fade; anything else rebuilds.
    Tokens recoloured = d;
    recoloured.islandColor = { 10, 20, 30 };
    recoloured.trackColor = { 200, 0, 0, 90 };
    expect(onlyColorsDiffer(d, recoloured) && onlyColorsDiffer(d, d), "colours only (or nothing): a fade");
    Tokens resized = recoloured;
    resized.progressHeight += 1;
    expect(!onlyColorsDiffer(d, resized), "a size too: a rebuild");

    // The colour fade's speed (decision 053): medium by default, each pick its token.
    const auto& defaults = tokens();
    expect(defaults.islandThemeDuration == Ms{480} && defaults.islandThemeEase == Bezier{{.2f, 0}, {.2f, 1}},
           "theme reveal runs at half preview speed with independent easing");
    TabStrip strip;
    strip.buttons.push_back({.frame = {72, 12, 32, 32}, .id = "#panel/system.theme"});
    auto reveal = islandThemeReveal({10, 20, 480, 280}, &strip, {10, 20}, 1);
    expect(reveal.centre == Vec2{98, 48} && reveal.radius > std::hypot(392.f, 252.f), "reveal covers the far corner");
    strip.buttons.front().frame.y = 236;
    expect(islandThemeReveal({10, 20, 480, 280}, &strip, {10, 20}, 1).centre.y == 272, "bottom switch follows the tab row");
    expect(islandThemeReveal({10, 20, 160, 32}, nullptr, {}, 1).centre == Vec2{90, 36}, "compact reveal starts at the centre");

    Tokens speeds{};
    expect(speeds.fadeSpeed == FadeSpeed::Medium && recolorDuration(speeds) == speeds.recolorMedium, "medium by default");
    speeds.fadeSpeed = FadeSpeed::Fast;
    expect(recolorDuration(speeds) == speeds.recolorFast, "fast");
    speeds.fadeSpeed = FadeSpeed::Slow;
    expect(recolorDuration(speeds) == speeds.recolorSlow && speeds.recolorSlow > speeds.recolorMedium &&
           speeds.recolorMedium > speeds.recolorFast, "slow, and the three in order");
    Tokens other = speeds;
    other.fadeSpeed = FadeSpeed::Fast;
    expect(onlyColorsDiffer(speeds, other), "a new speed rebuilds nothing");

    // Snap's master switch, its top-edge option and the Windows version all matter.
    expect(!snapBarEnabled(19045, true, true) && !snapBarEnabled(22000, true, true) &&
           !snapBarEnabled(22621, false, true) && !snapBarEnabled(26100, true, false),
           "Snap tint: no Snap bar, no change");
    expect(snapBarEnabled(22621, true, std::nullopt) && snapBarEnabled(26100, true, true),
           "Snap tint: fresh Windows 11 22H2 profile or explicitly enabled");
    Rect layer{ -1920, 0, 1920, 612 }, window{ -1750, 600, 800, 450 };
    expect(snapDragOver(window, { -1750, 400, 800, 450 }, layer), "drag into the layer on a second monitor");
    expect(!snapDragOver(window, window, layer) && !snapDragOver(window, { -1750, 500, 800, 550 }, layer) &&
           !snapDragOver(window, { -1750, 612, 800, 450 }, layer) && !snapDragOver(window, { 0, 0, 800, 450 }, layer),
           "Snap tint: skip stationary windows, resizing and drags outside the layer");
    Tokens snap;
    snap.glass = false;
    expect(snapTint(snap, true).opacity == 0, "Snap tint: solid stays solid");
    snap.glass = true;
    SnapTint enter = snapTint(snap, true), leave = snapTint(snap, false);
    expect(enter.opacity > 0 && enter.opacity < 1 && enter.delay == Ms{ 0 } && enter.duration == Ms{ 120 } &&
           leave.opacity == 0 && leave.delay == Ms{ 100 } && leave.duration == Ms{ 250 }, "Snap tint: ease in, hold and restore");
    expect(scaleTokens(snap, 2).glassSnapOpacity == snap.glassSnapOpacity, "Snap opacity is independent of DPI");
    snap.reducedMotion = true;
    expect(snapTint(snap, false).duration == snap.reducedMotionDuration, "Snap tint respects reduced motion");

    // Glass (decision 089): the island's colours see-through by glassOpacity,
    // and only while it's on. Turning it on or off only fades the fill.
    Tokens solid{};
    Color island{ 24, 9, 42 };
    expect(islandFill(solid, island) == island, "glass off: the island's colour as it is");
    Tokens glass = solid;
    glass.glass = true;
    glass.glassOpacity = 0.6f;
    expect(islandFill(glass, island) == Color{ 24, 9, 42, 153 }, "glass on: the same colour, glassOpacity strong");
    expect(islandFill(glass, Color{ 0, 0, 0, 128 }).a == 77, "glass on: a colour already see-through, more so");
    glass.glassPlainOpacity = 0.8f;
    expect(islandFill(glass, island, false) == Color{ 24, 9, 42, 204 }, "glass over the plain blur: glassPlainOpacity, stronger");
    expect(islandFill(solid, island, false) == island, "glass off: the plain blur changes nothing");
    glass.glassTransparency = Transparency::High;
    glass.glassClearOpacity = 0.2f;
    glass.glassClearPlainOpacity = 0.4f;
    expect(islandFill(glass, island) == Color{ 24, 9, 42, 51 } && islandFill(glass, island, false) == Color{ 24, 9, 42, 102 },
           "glass, Transparency High: the clear opacities (decision 096)");
    glass.glassTransparency = Transparency::Low;
    glass.glassDenseOpacity = 0.9f;
    glass.glassDensePlainOpacity = 1.0f;
    expect(islandFill(glass, island) == Color{ 24, 9, 42, 230 } && islandFill(glass, island, false) == island,
           "glass, Transparency Low: the dense ones");
    expect(glassShare(glass) == 0.9f && glassShare(glass, false) == 1.0f && glassShare(solid) == 1.0f,
           "the share of opacity glass keeps, for a whole layer (decision 097): 1 when solid");
    expect(onlyColorsDiffer(glass, [&] { Tokens t = glass; t.glassTransparency = Transparency::Medium; return t; }()),
           "a new Transparency pick rebuilds nothing: the fill fades");
    glass.glassTransparency = Transparency::Medium;
    glass.glassOpacity = 2;
    expect(islandFill(glass, island) == island, "glass on: an opacity past 1 is solid, not an overflow");
    expect(onlyColorsDiffer(solid, glass) == false && onlyColorsDiffer(solid, Tokens{ .glass = true }),
           "glass on or off rebuilds nothing; a new glassOpacity does");
    // Glass is for dark islands only: a light theme, or a cover tinting a
    // light theme's island, stays solid even with it picked.
    TokensParse themed = parseTokens(R"({ "themes": { "Midnight": {}, "Paper": { "islandColor": [246, 246, 248] } } })");
    expect(withGlass(withTheme(themed.tokens, "Midnight"), true).glass, "glass: on for a dark theme when picked");
    expect(!withGlass(withTheme(themed.tokens, "Midnight"), false).glass, "glass: off when not picked");
    expect(!withGlass(withTheme(themed.tokens, "Paper"), true).glass, "glass: never on a light theme");
    expect(!withGlass(withGlass(solid, true), false).glass, "glass: picked off again, off");
    expect(pale({ 246, 246, 248 }) && !pale({ 0, 0, 0 }) && !pale({ 24, 9, 42 }) && themed.tokens.themes[1].light,
           "glass: 'light' is the same test Settings' theme list uses");
    expect(scaleTokens(glass, 2).glassOpacity == glass.glassOpacity && scaleTokens(glass, 2).glassPlainOpacity == glass.glassPlainOpacity && scaleTokens(glass, 2).glassClearPlainOpacity == glass.glassClearPlainOpacity && scaleTokens(solid, 2).glassRimWidth == solid.glassRimWidth * 2 * solid.islandScale,
           "glassOpacity is a share, glassRimWidth a length");
    expect(scaleTokens(solid, 2).glassGlowHeight == solid.glassGlowHeight * 2 * solid.islandScale &&
               scaleTokens(solid, 2).glassGlowCurve == solid.glassGlowCurve,
           "the glow's reach is a fixed length (decision 090), its curve unitless");
    expect(scaleTokens(solid, 2).glassDarkenScale == solid.glassDarkenScale && scaleTokens(solid, 2).glassDarkenLift == solid.glassDarkenLift &&
               solid.glassDarkenScale + solid.glassDarkenLift < 0.5f,
           "the darkened glass's range is unitless, and white behind it comes out under half (decision 100)");
    // Liquid glass (decision 165): which glass is the app's pick, and a pick
    // rebuilds nothing; its lengths scale, its shares don't.
    expect(onlyColorsDiffer(glass, [&] { Tokens t = glass; t.glassStyle = GlassStyle::Liquid; return t; }()),
           "liquid glass: picking it rebuilds nothing");
    expect(scaleTokens(solid, 2).glassLiquidRim == solid.glassLiquidRim * 2 * solid.islandScale &&
               scaleTokens(solid, 2).glassLiquidBend == solid.glassLiquidBend * 2 * solid.islandScale &&
               scaleTokens(solid, 2).glassLiquidBlur == solid.glassLiquidBlur * 2 * solid.islandScale &&
               scaleTokens(solid, 2).glassLiquidDim == solid.glassLiquidDim && scaleTokens(solid, 2).glassLiquidSaturation == solid.glassLiquidSaturation &&
               scaleTokens(solid, 2).glassLiquidHighlightOpacity == solid.glassLiquidHighlightOpacity,
           "liquid glass: its rim, bend and blur are lengths; its dim, saturation and highlight shares");
    Tokens shiny = glass;
    shiny.glassLiquidShineOpacity = 0.6f;
    expect(liquidShine(shiny) == 0.6f && liquidShine(solid) == 0.0f, "shiny edges: on frosted glass too (decision 175), not on a solid island");
    shiny.glassStyle = GlassStyle::Liquid;
    shiny.glassLiquidSurfaceShineOpacity = 0.2f;
    expect(liquidShine(shiny) == 0.6f && liquidShine(shiny, true) == 0.2f,
           "shiny edges: a control's glassLiquidShineOpacity bright, on liquid glass as on frosted; a widget's or a toast's fainter");
    shiny.glassRimColor = { 255, 255, 255, 46 };
    shiny.glassLiquidHighlightOpacity = 0.4f;
    expect(glassRimAt(shiny, false) == Color{ 255, 255, 255, 46 } && glassRimAt(shiny, true) == Color{ 255, 255, 255, 102 },
           "the rim's line: glassRimColor's own, or shiny, brighter");
    shiny.glass = false;
    expect(liquidShine(shiny) == 0.0f, "shiny edges: none on a solid island (a light theme), whatever is picked");
    // A recolour's curve (decision 171): for fades as long as a recolour, not the quick ones.
    Tokens fades;
    fades.recolorFast = Ms{ 800 };
    fades.recolorEase = Bezier{ { 0.5f, 0 }, { 0.5f, 1 } };
    expect(recolorCurve(fades, Ms{ 800 }) == fades.recolorEase && recolorCurve(fades, Ms{ 4000 }) == fades.recolorEase,
           "a fade as long as a recolour eases off the mark and in to land");
    expect(!recolorCurve(fades, Ms{ 120 }) && !recolorCurve(fades, Ms{ 799 }), "a quick fade (hover, a switch) keeps the compositor's curve");
    expect(parseTokens(R"({"recolorEase": [0.6, 0, 0.4, 1]})").tokens.recolorEase == Bezier{ { 0.6f, 0 }, { 0.4f, 1 } }, "recolorEase is a token");
    expect(Tokens{}.recolorEase.c1.y == 0 && Tokens{}.recolorEase.c2.y == 1, "by default a recolour starts and ends at rest");
    // A glow going out keeps what was shown, only clear (decision 173).
    GlowLook cardGlow{ Color{ 200, 120, 40, 180 }, 120.0f, 1.5f, Color{ 220, 150, 60, 90 } };
    GlowLook gone{ Color{ 0, 0, 0, 0 }, 40.0f, 2.5f };
    GlowLook leaving = glowTowards(gone, cardGlow);
    expect(leaving.color == Color{ 200, 120, 40, 0 } && leaving.height == 120.0f && leaving.curve == 1.5f && leaving.edge.a == 0,
           "a glow going out: the colour it had, clear; the reach and curve it had; no edge line");
    GlowLook nextCover{ Color{ 40, 90, 200, 160 }, 40.0f, 2.5f };
    GlowLook arriving = glowTowards(nextCover, cardGlow);
    expect(arriving.color == nextCover.color && arriving.height == 40.0f, "another cover's glow: as it is");
    expect(glowTowards(cardGlow, gone).height == 120.0f && glowTowards(gone, gone).height == 40.0f,
           "a glow coming in from none, or none from none: as it is");
    // Acrylic's even brightness at each Transparency pick (decision 100):
    // its colour's opacity times the pick's share, clearer as the pick goes up.
    Tokens lum = solid;
    lum.glassLuminosityColor = { 44, 44, 44, 200 };
    lum.glassDenseLuminosity = 1.0f;
    lum.glassLuminosity = 0.5f;
    lum.glassClearLuminosity = 0.25f;
    lum.glassTransparency = Transparency::Low;
    Color dense = glassLuminosityAt(lum);
    lum.glassTransparency = Transparency::Medium;
    Color medium = glassLuminosityAt(lum);
    lum.glassTransparency = Transparency::High;
    Color clear = glassLuminosityAt(lum);
    expect(dense == Color{ 44, 44, 44, 200 } && medium == Color{ 44, 44, 44, 100 } && clear == Color{ 44, 44, 44, 50 },
           "acrylic's brightness step: the colour's opacity times each pick's share");
    expect(scaleTokens(lum, 2).glassLuminosity == lum.glassLuminosity, "its shares are unitless");
    // The glow's fade (decision 090): full at the edge, gone at the top, smooth.
    bool falling = true;
    for (int i = 1; i < kGlowStops; ++i) falling = falling && glowFade(solid, i / float(kGlowStops - 1)) < glowFade(solid, (i - 1) / float(kGlowStops - 1));
    expect(glowFade(solid, 0) == 1 && glowFade(solid, 1) == 0 && falling, "the glow fades from full at the edge to nothing at its top");
    expect(glowFade(solid, 0.5f) < 0.25f, "the glow hugs the edge: under a quarter halfway up");
    expect(glowFade(solid, 1.0f - 1.0f / (kGlowStops - 1)) < 0.01f, "the glow melts away at its top: no line where it ends");
}

} // namespace cup::test
