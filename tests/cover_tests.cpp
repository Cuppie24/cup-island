// The island in the playing cover's colours (decisions 051, 054): the cover's
// colours and vividness, the palette built from it in every shipped theme, and when it shows.

#include "core/cover_palette.h"
#include "core/island_tint.h"
#include "core/tokens_json.h"
#include "providers/media/now_playing.h"
#include "expect.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

namespace cup::test {
namespace {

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

// Covers' main colours around the wheel: red, orange, yellow, green, cyan, light blue, blue, purple, magenta.
const Color kHues[] = { { 220, 30, 40 }, { 240, 130, 20 }, { 240, 210, 20 }, { 40, 200, 60 }, { 40, 200, 220 },
                        { 90, 170, 240 }, { 30, 60, 220 }, { 130, 40, 200 }, { 210, 40, 190 } };

// Glass at its brightest (decision 089): its luminosity layer over a white desktop.
Color glassLuminosityOverWhite(const Tokens& t)
{
    Color l = t.glassLuminosityColor;
    auto over = [&](std::uint8_t c) { return static_cast<std::uint8_t>(std::lround((c * l.a + 255.0 * (255 - l.a)) / 255.0)); };
    return { over(l.r), over(l.g), over(l.b) };
}

// A 10x10 cover: `share` of its pixels (the first ones) in `main`, the rest in `rest`.
ImageData cover(Color main, Color rest, double share)
{
    ImageData image{ .width = 10, .height = 10 };
    for (int i = 0; i < 100; ++i) {
        Color c = i < share * 100 ? main : rest;
        image.bgra.insert(image.bgra.end(), { c.b, c.g, c.r, 255 });
    }
    return image;
}

// The colour's dominant channel: 0 red, 1 green, 2 blue.
int strongest(Color c) { return c.r >= c.g && c.r >= c.b ? 0 : c.g >= c.b ? 1 : 2; }

double brightness(Color c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

Color tokenColor(const std::vector<ThemeColor>& colors, const std::string& name)
{
    for (const ThemeColor& c : colors)
        if (c.token == name) return c.color;
    return {};
}

void coverColorTests()
{
    Color red{ 220, 30, 40 }, blue{ 30, 60, 220 }, grey{ 128, 128, 128 }, black{ 0, 0, 0 }, white{ 255, 255, 255 };
    auto solid = coverTint(cover(red, red, 1));
    expect(solid && strongest(solid->main) == 0 && !solid->second, "a red cover is red, one colour");
    expect(!coverTint(cover(grey, grey, 1)), "a grey cover has no colour: the theme stays");
    expect(!coverTint(cover(black, white, 0.5)), "black and white: no colour");
    auto logo = coverTint(cover(blue, grey, 0.2));
    expect(logo && strongest(logo->main) == 2 && !logo->second, "a blue logo on grey: blue, not grey");
    auto text = coverTint(cover(red, black, 0.3));
    expect(text && strongest(text->main) == 0, "a red picture with black around it: red");
    expect(!coverTint(cover(red, grey, 0.01)), "a speck of colour isn't enough");
    expect(!coverTint(ImageData{}), "no pixels: no colour");
    expect(!coverTint(ImageData{ .width = 10, .height = 10 }), "too few bytes for its size: no colour");

    ImageData clear = cover(red, red, 1);
    for (std::size_t i = 3; i < clear.bgra.size(); i += 4) clear.bgra[i] = 0;
    expect(!coverTint(clear), "see-through pixels don't count");

    // Two colours (decision 054): a real second hue makes a gradient; a stray one doesn't.
    auto duo = coverTint(cover(red, blue, 0.6));
    expect(duo && strongest(duo->main) == 0 && duo->second && strongest(*duo->second) == 2, "red and blue: red, then blue");
    auto stray = coverTint(cover(red, blue, 0.9));
    expect(stray && !stray->second, "a little blue in a red cover: one colour");
    Color orange{ 230, 110, 30 };
    auto neighbours = coverTint(cover(red, orange, 0.5));
    expect(neighbours && !neighbours->second, "red and orange are one hue's neighbourhood: no gradient");

    // Vividness: a neon cover is fully vivid, a dusty one much less.
    auto neon = coverTint(cover({ 255, 0, 60 }, { 255, 0, 60 }, 1));
    auto dusty = coverTint(cover({ 150, 110, 105 }, { 150, 110, 105 }, 1));
    expect(neon && neon->vividness > 0.9f, "a neon cover: fully vivid");
    expect(dusty && dusty->vividness < 0.5f, "a dusty cover: muted");
}

void paletteTests()
{
    std::ifstream in(CUP_TOKENS_FILE);
    std::string shipped{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    TokensParse parsed = parseTokens(shipped);
    expect(parsed.ok(), "assets/tokens.json parses");

    // Every shipped theme, around every hue: dark stays dark, light stays
    // light, the island leans to the cover's hue, and text stays readable.
    for (const Theme& theme : parsed.tokens.themes) {
        Tokens themed = withTheme(parsed.tokens, theme.name);
        for (Color c : { Color{ 230, 40, 40 }, Color{ 240, 200, 30 }, Color{ 40, 200, 70 }, Color{ 30, 200, 220 },
                         Color{ 40, 70, 230 }, Color{ 200, 40, 220 } }) {
            Tokens tinted = withColors(themed, coverColors({ .main = c, .second = Color{ c.b, c.r, c.g }, .vividness = 1 }, themed));
            std::string what = theme.name + " around " + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b);
            expect((brightness(tinted.islandColor) > 127.5) == theme.light, "keeps its lightness: " + what);
            for (Color under : { tinted.islandColor, tinted.islandSecondColor }) // both ends of the gradient
                expect(contrast(tinted.titleTextColor, under) >= 7 && contrast(tinted.bodyTextColor, under) >= 4.5 &&
                           contrast(tinted.captionTextColor, under) >= 3,
                       "readable text: " + what);
            expect(contrast(tinted.liveColor, tinted.islandColor) >= 2, "the accent shows on the island: " + what);
            expect(tinted.shadowColor == themed.shadowColor && tinted.dangerColor == themed.dangerColor,
                   "the shadow and danger red stay the theme's: " + what);
        }
    }

    Tokens midnight = withTheme(parsed.tokens, "Midnight");
    auto red = coverColors({ .main = { 220, 30, 40 }, .vividness = 1 }, midnight);
    Color island = tokenColor(red, "islandColor");
    expect(island.r > island.b && island.r > island.g && brightness(island) < 60, "a dark theme: a near-black tinted red");
    expect(tokenColor(red, "bodyTextColor").a == midnight.bodyTextColor.a, "opacities stay the theme's");
    expect(strongest(tokenColor(red, "liveColor")) == 0, "the accent is the cover's colour");

    Tokens scaled = scaleTokens(parsed.tokens, 2);
    expect(scaled.coverDarkIsland == parsed.tokens.coverDarkIsland && scaled.coverIslandChroma == parsed.tokens.coverIslandChroma,
           "lightnesses and chromas aren't lengths: not scaled");
    expect(tokenColor(red, "islandSecondColor") == island, "one colour: the island's ends match");

    // Vividness sets the strength: a vivid cover, a richer island than a muted one of the same hue.
    auto chromaOf = [](Color c) { return std::max({ c.r, c.g, c.b }) - std::min({ c.r, c.g, c.b }); };
    Color vividIsland = tokenColor(coverColors({ .main = { 220, 30, 40 }, .vividness = 1 }, midnight), "islandColor");
    Color mutedIsland = tokenColor(coverColors({ .main = { 220, 30, 40 }, .vividness = 0 }, midnight), "islandColor");
    expect(chromaOf(vividIsland) > chromaOf(mutedIsland), "vivid cover, richer island");
    auto duo = coverColors({ .main = { 220, 30, 40 }, .second = Color{ 30, 60, 220 }, .vividness = 1 }, midnight);
    expect(strongest(tokenColor(duo, "islandSecondColor")) == 2 && strongest(tokenColor(duo, "islandColor")) == 0,
           "two colours: the island runs from red to blue");
    expect(withColors(midnight, duo).islandGlowColor.a == 0, "solid: no glow");

    // Glass (decision 090): a Midnight island, one colour, the cover's main
    // hue glowing from the bottom; text and accents still the cover's.
    for (const Theme& theme : parsed.tokens.themes) {
        if (theme.light) continue; // light themes have no glass
        Tokens themed = withTheme(parsed.tokens, theme.name);
        CoverTint tint{ .main = { 220, 30, 40 }, .second = Color{ 30, 60, 220 }, .vividness = 1 };
        auto glass = glassCoverColors(tint, themed, parsed.tokens);
        auto solidColours = coverColors(tint, themed);
        Tokens tinted = withColors(themed, glass);
        Color glow = tinted.islandGlowColor;
        expect(tinted.islandColor == parsed.tokens.islandColor && tinted.islandSecondColor == parsed.tokens.islandColor &&
                   tinted.islandHighlightColor == parsed.tokens.islandHighlightColor,
               "glass: a Midnight island, one colour, under " + theme.name);
        expect(strongest(glow) == 0 && glow.a == static_cast<std::uint8_t>(std::lround(parsed.tokens.glassGlowOpacity * 255)),
               "glass: the glow is the cover's main colour, glassGlowOpacity strong: " + theme.name);
        expect(tokenColor(glass, "liveColor") == tokenColor(solidColours, "liveColor") &&
                   tokenColor(glass, "titleTextColor") == tokenColor(solidColours, "titleTextColor"),
               "glass: the accent and text still follow the cover: " + theme.name);
        // Every hue (decision 098): text reads over the glow at its strongest
        // (its alpha, at the bottom edge) over glass at its brightest (the
        // luminosity layer over a white desktop).
        Color backdrop = glassLuminosityOverWhite(parsed.tokens);
        for (Color main : kHues) {
            CoverTint one{ .main = main, .vividness = 1 };
            Tokens over = withColors(themed, glassCoverColors(one, themed, parsed.tokens));
            Color under = over.islandGlowColor;
            auto blend = [&](std::uint8_t f, std::uint8_t b) { return static_cast<std::uint8_t>(std::lround((f * under.a + b * (255 - under.a)) / 255.0)); };
            Color seen{ blend(under.r, backdrop.r), blend(under.g, backdrop.g), blend(under.b, backdrop.b) };
            expect(contrast(over.titleTextColor, seen) >= 4.5 && contrast(over.captionTextColor, seen) >= 2,
                   "glass: text reads over the glow: " + theme.name + " " + std::to_string(main.r) + "," + std::to_string(main.g) + "," + std::to_string(main.b));
        }
    }

    // A hue only vivid when light glows lighter (decision 098): yellow,
    // green and cyan; red, purple and blue keep coverDarkGlow.
    auto glowOf = [&](Color main) {
        return withColors(parsed.tokens, glassCoverColors({ .main = main, .vividness = 1 }, parsed.tokens, parsed.tokens)).islandGlowColor;
    };
    auto lightness = [](Color c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; };
    Tokens unlifted = parsed.tokens;
    unlifted.coverDarkGlowLifted = unlifted.coverDarkGlow;
    auto plainGlowOf = [&](Color main) {
        return withColors(unlifted, glassCoverColors({ .main = main, .vividness = 1 }, unlifted, unlifted)).islandGlowColor;
    };
    for (Color dark : { Color{ 220, 30, 40 }, Color{ 130, 40, 200 }, Color{ 30, 60, 220 } })
        expect(glowOf(dark) == plainGlowOf(dark), "glass: red, purple and blue glow at coverDarkGlow");
    for (Color light : { Color{ 240, 210, 20 }, Color{ 40, 200, 60 }, Color{ 40, 200, 220 }, Color{ 120, 70, 30 } })
        expect(lightness(glowOf(light)) > lightness(plainGlowOf(light)) + 20, "glass: yellow, green, cyan and brown glow lighter");
    expect(Tokens{}.islandGlowColor.a == 0, "no cover: no glow");

    // An open card's glow (decision 166): the same hue, lighter than the
    // pill's, reaching higher and fading slower, a lighter line along its edge.
    for (Color main : kHues) {
        Tokens over = withColors(parsed.tokens, glassCoverColors({ .main = main, .vividness = 1 }, parsed.tokens, parsed.tokens));
        GlowLook pill = glowLook(over, false), card = glowLook(over, true);
        std::string hue = std::to_string(main.r) + "," + std::to_string(main.g) + "," + std::to_string(main.b);
        expect(pill.color == over.islandGlowColor && pill.height == over.glassGlowHeight && pill.edge.a == 0,
               "glass: the pill's glow is as it was, no line: " + hue);
        expect(lightness(card.color) > lightness(pill.color) + 15 && lightness(card.edge) > lightness(card.color),
               "glass: a card's glow is lighter, its edge line lighter again: " + hue);
        expect(strongest(card.color) == strongest(pill.color) && card.color.a == pill.color.a, "glass: a card's glow keeps the hue and strength: " + hue);
        expect(card.height > pill.height && glowFade(card.curve, 0.5f) > glowFade(pill.curve, 0.5f), "glass: a card's glow reaches higher and fades slower");
        // The lowest thing read on a card (a control's glyph, a widget's line) sits a
        // quarter of the reach up or more: white reads over the glow there, on glass at its brightest.
        Color backdrop = glassLuminosityOverWhite(parsed.tokens);
        double a = card.color.a / 255.0 * glowFade(card.curve, 0.25f);
        auto blend = [&](std::uint8_t f, std::uint8_t b) { return static_cast<std::uint8_t>(std::lround(f * a + b * (1 - a))); };
        Color seen{ blend(card.color.r, backdrop.r), blend(card.color.g, backdrop.g), blend(card.color.b, backdrop.b) };
        expect(contrast(over.titleTextColor, seen) >= 4.5, "glass: white reads over a card's glow where its controls are: " + hue);
    }
    // Glass off (decision 169): a dark theme glows just the same; a light one takes the cover's colours whole.
    for (const Theme& theme : parsed.tokens.themes) {
        Tokens themed = withTheme(parsed.tokens, theme.name);
        CoverTint tint{ .main = { 220, 30, 40 }, .second = Color{ 30, 60, 220 }, .vividness = 1 };
        expect(!withGlass(themed, false).glass, "glass off: " + theme.name);
        auto colours = islandCoverColors(tint, themed, parsed.tokens);
        Tokens tinted = withColors(themed, colours);
        if (theme.light)
            expect(colours == coverColors(tint, themed) && tinted.islandGlowColor.a == 0, "a light theme: the cover's colours whole, no glow: " + theme.name);
        else
            expect(colours == glassCoverColors(tint, themed, parsed.tokens) && tinted.islandColor == parsed.tokens.islandColor &&
                       tinted.islandGlowColor.a > 0 && glowLook(tinted, true).edge.a > 0,
                   "a dark theme, solid: a Midnight island with the glow and a card's line: " + theme.name);
    }
    // The cover itself glows while its colours are on (decision 169): its shadow turns into
    // a glow of the card glow's colour, softer, straight under it; without them, its plain shadow.
    {
        Tokens over = withColors(parsed.tokens, glassCoverColors({ .main = { 40, 200, 220 }, .vividness = 1 }, parsed.tokens, parsed.tokens));
        ArtShadow glow = artShadow(over), shade = artShadow(parsed.tokens);
        Color card = glowLook(over, true).color;
        expect(glow.color.r == card.r && glow.color.g == card.g && glow.color.b == card.b &&
                   glow.color.a == static_cast<std::uint8_t>(std::lround(parsed.tokens.coverArtGlow * 255)),
               "a playing cover glows in the card glow's colour, coverArtGlow strong");
        expect(glow.blur == over.artGlowBlur && glow.blur > shade.blur && glow.offset == Vec2{}, "the glow is softer than the shadow, and all round");
        expect(shade == ArtShadow{ parsed.tokens.artShadowColor, parsed.tokens.artShadowBlur, parsed.tokens.artShadowOffset },
               "no cover colours: the cover's plain shadow");
        Tokens paper = withTheme(parsed.tokens, "Paper");
        expect(artShadow(withColors(paper, islandCoverColors({ .main = { 40, 200, 220 }, .vividness = 1 }, paper, parsed.tokens))).color == paper.artShadowColor,
               "a light theme: no glow round the cover");
    }
    Tokens plain;
    expect(glowLook(plain, true).color.a == 0 && glowLook(plain, true).edge.a == 0, "no cover: no card glow, no line");
}

void tintTests()
{
    Ms t{ 10000 };
    CoverTint red{ .main = { 200, 0, 0 } }, blue{ .main = { 0, 0, 200 } };
    IslandState state;
    state.activities.push_back({ .id = "timer" });
    state.activities.push_back({ .id = "media", .content = { .tint = red } });
    expect(wantedTint(state, true) == WantedTint{ red }, "the best-ranked activity asking for a tint gets it, past ones that don't");
    expect(wantedTint(IslandState{}, true) == WantedTint{}, "nothing playing: no tint");
    state.activities[1].content = { .tintComing = true };
    expect(wantedTint(state, true) == WantedTint{ .coming = true }, "a new track's cover not read yet: a colour is coming");

    // Not in the small island (decision 192): the small pill keeps the theme's colours, opened it's the music's.
    IslandState playing = reduce({}, ActivityStarted{ { .id = "media", .content = { .tint = red } } }, t);
    expect(mode(playing) == Mode::Compact && wantedTint(playing, true) == WantedTint{ red }, "small island: the music's colour by default");
    expect(wantedTint(playing, false) == WantedTint{}, "small island, switched off: the theme's");
    IslandState both = reduce(playing, ActivityStarted{ { .id = "timer" } }, t);
    expect(mode(both) == Mode::Split && wantedTint(both, false) == WantedTint{}, "split in two, switched off: the theme's too");
    IslandState open = reduce(playing, PillClicked{}, t);
    expect(mode(open) == Mode::Expanded && wantedTint(open, false) == WantedTint{ red }, "opened, switched off: still the music's");
    IslandState closed = reduce(open, ClickedOutside{}, t);
    expect(mode(closed) == Mode::Compact && nextTint({ red, std::nullopt }, wantedTint(closed, false), t) == IslandTint{},
           "small again, switched off: the theme at once");
    // ...over the morph's time, not the fade's (decision 193): only when it's opened or closed with the small island off.
    expect(recolourWithMorph(Mode::Compact, Mode::Expanded, false) && recolourWithMorph(Mode::Expanded, Mode::Split, false),
           "small island off: opened or closed, the colour changes with the morph");
    expect(!recolourWithMorph(Mode::Compact, Mode::Expanded, true), "small island on: no colour change, the usual fade");
    expect(!recolourWithMorph(Mode::Expanded, Mode::Expanded, false) && !recolourWithMorph(Mode::Compact, Mode::Split, false),
           "a new track while open, or split in two: the usual fade");
    Tokens withMorph;
    withMorph.recolorFor = Ms{ 420 };
    expect(recolorDuration(withMorph) == Ms{ 420 } && recolorDuration(Tokens{}) == Tokens{}.recolorMedium,
           "with the morph: its time; otherwise the picked speed's");

    IslandTint tint = nextTint({}, { red }, t);
    expect(tint.shown == red && !tintDeadline(tint), "a cover's colour shows at once");
    tint = nextTint(tint, { blue }, t);
    expect(tint.shown == blue, "the next track's colour too");
    expect(nextTint(tint, {}, t) == IslandTint{}, "paused (decision 058): the theme at once, no wait");

    // Skipping: the new track shows before its cover is read.
    IslandTint skipping = nextTint(tint, { .coming = true }, t);
    expect(skipping.shown == blue && tintDeadline(skipping) == t + tokens().coverTintLinger,
           "a new track's colour coming: the old one stays meanwhile");
    expect(nextTint(skipping, { red }, t + Ms{ 500 }) == IslandTint{ red, std::nullopt }, "its cover read: its colour, no flash");
    expect(nextTint(skipping, { .coming = true }, t + Ms{ 500 }) == skipping, "still coming: the wait doesn't restart");
    expect(!nextTint(skipping, { .coming = true }, t + tokens().coverTintLinger).shown, "never came: the theme's colours");
    expect(nextTint(skipping, {}, t + Ms{ 500 }) == IslandTint{}, "paused while waiting: the theme at once");
    expect(nextTint({}, { .coming = true }, t) == IslandTint{} && nextTint({}, {}, t) == IslandTint{}, "no tint stays none");

    // The content side.
    NowPlaying track{ .title = "A" };
    track.timeline.playing = true;
    expect(nowPlayingContent(track).tintComing && !nowPlayingContent(track).tint, "playing, no cover yet: a tint is coming");
    track.timeline.playing = false;
    expect(!nowPlayingContent(track).tintComing, "paused: nothing coming");
}

void nowPlayingTests()
{
    auto art = std::make_shared<const ImageData>(cover({ 220, 30, 40 }, { 220, 30, 40 }, 1));
    NowPlaying playing{ .title = "T", .art = art };
    playing.timeline.playing = true;
    expect(nowPlayingContent(playing).tint.has_value(), "playing with a coloured cover: the island takes it on");
    NowPlaying paused = playing;
    paused.timeline.playing = false;
    expect(!nowPlayingContent(paused).tint, "paused: the theme");
    NowPlaying bare = playing;
    bare.art = nullptr;
    expect(!nowPlayingContent(bare).tint, "no cover: the theme");
}

} // namespace

void runCoverTests()
{
    coverColorTests();
    paletteTests();
    tintTests();
    nowPlayingTests();
}

} // namespace cup::test
