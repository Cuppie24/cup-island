#pragma once
// Every number that controls how the island looks and feels. The defaults
// below are the fallback; at runtime the app loads assets/tokens.json over
// them and reloads it on save (core/tokens_json.h). Nothing else hard-codes
// sizes or timings.

#include "core/content.h"
#include "core/geometry.h"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace cup {

using Ms = std::chrono::milliseconds;

// CSS-style cubic-bezier(c1.x, c1.y, c2.x, c2.y): paste from cubic-bezier.com.
struct Bezier {
    Vec2 c1;
    Vec2 c2;
    constexpr bool operator==(const Bezier&) const = default;
};

// An app theme (decision 022): a name, and the colour tokens it changes from
// the values below; every other colour stays as written. Dark and light.
struct ThemeColor {
    std::string token; // a colour token's name: "islandColor"
    Color color;
    bool operator==(const ThemeColor&) const = default;
};
struct Theme {
    std::string name;
    std::vector<ThemeColor> colors;
    // Derived when parsed, from the colours it ends up with (decision 030):
    Color island{ 0, 0, 0 }; // its islandColor
    Color accent;            // its liveColor (progress fills, the waveform)
    bool light = false;      // its island is pale: Settings lists dark and light apart
    bool operator==(const Theme&) const = default;
};

// How fast colours fade (decision 053): the user's pick in Settings.
enum class FadeSpeed { Fast, Medium, Slow };

// How see-through the glass is (decision 096): the user's pick in Settings.
enum class Transparency { Low, Medium, High };

// Which glass (decision 165): Frosted is Windows' blurred desktop (decision
// 089); Liquid bends a filtered picture of it along the island's edge.
enum class GlassStyle { Frosted, Liquid };

struct Tokens {
    // Render layer: as wide as the island's monitor, so the island can move
    // along its top edge (decision 026), and this tall (TR §5, §9.1). The
    // width here is only a minimum, and the width layout() uses until the
    // platform says (tests).
    Vec2 canvas{ 720, 720 }; // room for the largest pill (the search card, a Centred card at its tallest, with tabs) and its shadow

    // One knob for the island's overall size: every length below is
    // multiplied by it, on top of the display's scaling (decision 017).
    // 1 = the sizes as written; below 1 = more compact.
    float islandScale = 0.85f;

    // Pill size per mode (PS §3.1). Height 0 = tucked into the screen edge.
    Vec2 idleSize{ 160, 28 };
    Vec2 compactSize{ 260, 32 };
    Vec2 alertSize{ 320, 64 };
    // Every card: the width a to-do's text needs (decisions 043, 047); one height for all,
    // room for the tallest (the timer's), so switching tabs never resizes the island (decision 107).
    Vec2 expandedSize{ 480, 248 };
    Vec2 receptiveSize{ 380, 84 };
    Vec2 hiddenSize{ 160, 0 };
    float maxCornerRadius = 34; // bottom corners: half the height, capped, so big shapes aren't blobs
    float flareRadius = 8;      // top corners curve outward into the screen edge (decision 025); 0 = square

    // Content layout inside the pill (PS §5.1 slots). Fonts are in pixels.
    // Each mode has one padding, used on every side; rounded content inside
    // gets the nested radius (pill radius - padding), so corners stay concentric.
    float compactInset = 4;     // compact padding
    float alertPadding = 8;
    float expandedPadding = 18;
    float narrowRowWidth = 300;   // Row::narrow: at most this wide, centred (decision 070)
    float listCardInset = 8;      // CardLayout::List: at least this much more on the left and right (decision 030)
    float listCardWidth = 440;    // ...and its rows no wider than this, centred (a full-width card's, at the shipped sizes)
    float listCardVerticalInset = 6;  // ...this much more above and below its rows
    float listCardVisibleRows = 9.5f; // ...and a page that is one list (Settings' root) scrolls past this many rows (decision 037)
    float listCardMinHeight = 240;    // ...and never shorter than this: room to breathe (decision 030)
    // CardLayout::Search (decision 079): wider than other cards, as tall as
    // its rows (just the field when nothing is typed), and a bigger field.
    float searchCardWidth = 640;
    float wideCardWidth = 640; // a card that asks for more room (Content::wideCard, decision 085); none since the timer moved to its window (decision 106)
    float searchInputHeight = 48;
    float searchInputFontSize = 19;
    float resultIconSize = 32;           // a search result's icon (Button::picture)
    float resultFontSize = 17;           // TextStyle::Result: a search result's name
    float resultDetailFontSize = 14;     // TextStyle::ResultDetail: where it is, under it
    // Windows (decision 104): a provider's own window, apart from the island.
    // Its provider picks a size class; the user resizes it and it's remembered.
    Vec2 windowSmallSize{ 420, 360 };
    Vec2 windowMediumSize{ 640, 480 };
    Vec2 windowLargeSize{ 880, 620 };
    Vec2 windowExtraLargeSize{ 1070, 802 }; // Settings page and native title bar
    Vec2 windowMinSize{ 320, 240 };   // no smaller, by its frame or the provider's ask
    Vec2 settingsWindowMinSize{ 720, 480 }; // Preview beside the settings and one row of tabs
    Vec2 pomodoroWindowMinSize{ 720, 520 }; // Pomodoro's window (decision 149): its rail, a page's padding and one card at windowCardMinWidth (narrower with the sidebar open, decision 202)
    float windowIslandGap = 16;       // WindowStart::NearIsland: this far under the pill
    float windowCascade = 28;         // opening where another one already is: this far right and down from it
    // Inside a window (decision 104): an ordinary window's chrome, a sidebar of pages, groups of rows.
    Vec2 windowPagePadding{ 48, 32 }; // a page's content from the pane's left and top
    float windowTitleBarHeight = 36; // our own title bar: it drags the window; minimize and close at its right
    float windowChromeButtonWidth = 46;
    float windowChromeGlyphSize = 10; // minimize, maximize, close: Windows' caption glyphs at Windows' size (decision 123) // each of those, the bar's height tall, as Windows draws its own
    float windowSidebarWidth = 200; // the pages, with the window's title over them (only with several pages)
    float windowSidebarInset = 14; // the sidebar's items from its edges
    float windowSidebarHeader = 60; // the window's title, over the pages
    float windowNavHeight = 40; // a page's entry in the sidebar
    float windowPageMaxWidth = 600; // a page's content no wider: rows of settings don't need a wide screen
    float windowNavRadius = 8; // the picked page's highlight
    // WindowContent::centred (decision 201): the sidebar and the page as one block in the window's middle.
    float windowCentredSidebarWidth = 220;
    float windowCentredPageMaxWidth = 640;
    float windowRailWidth = 64; // WindowContent::rail: the pages' glyphs alone, the title in the title bar (decision 117)
    // A collapsible sidebar (decision 202): its heading's row, this far up into the title bar's
    // bottom, the toggle at its right (or alone at the rail's top), the pages right under it.
    float windowHeadingHeight = 44;
    float windowHeadingLift = 10;
    float windowNavPadding = 12; // a sidebar entry's icon this far in from its left (decision 206)
    float windowNavGap = 12; // ...and its name this far after the icon
    float windowHeadingToggleNudge = 1; // the toggle this far below the heading's middle, as the canvas has it
    float windowHeroFontSize = 64; // TextStyle::WindowHero: the time in a window's timer ring (decision 206)
    float windowHeroLineHeight = 64; // ...its line: digits only
    float windowHeroFontWeight = 800;
    float windowHeroTightening = 1.6f; // ...its letters this much closer (px; the board's letter-spacing -1.6)
    float windowDigitsFontSize = 17; // TextStyle::WindowDigits: the floating timer's time
    float windowDigitsFontWeight = 700;
    float windowDialSize = 264; // a large Dial (a window's timer, decision 206): across
    float windowDialThickness = 8; // ...its ring's stroke
    float windowDialGap = 4; // ...between its heading, time and label
    float windowStageButtonSize = 40; // the timer page's stop and skip (decision 206)
    float windowStageButtonGlyph = 18;
    float windowStagePrimarySize = 56; // ...its pause / play, a filled circle
    float windowStagePrimaryGlyph = 22;
    // The timer page grows with its pane (decision 209): its ring, time, steps and controls scaled as one, by
    // how many times this room (the pane less its padding) fits, from 1 up to windowStageMaxScale; centred.
    Vec2 windowStageReference{ 560, 480 };
    float windowStageMaxScale = 2;
    float windowStageGap = 32; // ...between its rows, at scale 1
    float windowFloatButtonGlyph = 13; // the floating timer's stop and skip glyphs (decision 206)
    float windowFloatPrimaryGlyph = 14; // ...its pause / play glyph
    float windowFloatDividerMargin = 2; // ...more room either side of its line
    float windowFloatShadowBlur = 16; // ...its shadow, toastShadowColor, toastShadowOffset down
    float windowFloatHoverShadowBlur = 24; // ...wider with the pointer on it, under hoverColor's tint: it opens its page (decision 210)
    // The floating timer (WindowContent::floating, decision 202): a pill this tall, this far in
    // from the pane's bottom-right corner; its ring; padding at its start and end; gaps
    // between its parts, and between its buttons; the line before its buttons this tall.
    float windowFloatHeight = 48;
    float windowFloatInset = 20;
    float windowFloatRingSize = 24;
    float windowFloatPaddingStart = 12;
    float windowFloatPaddingEnd = 8;
    float windowFloatGap = 10;
    float windowFloatButtonGap = 4;
    float windowFloatDividerHeight = 20;
    // WindowPage::cards (decisions 117, 120): no narrower, sharing the row's width; rows windowCardPadding inside.
    float windowCardMinWidth = 560;
    float windowCardPadding = 8;
    float windowHeaderBarHeight = 3; // WindowPage::headerProgress: the bar under a page's header (decision 122)
    float dashedBorderWidth = 1.5f; // GroupFill::dashed: a card offering to add one (decision 122)
    float windowCardRadius = 18;
    // A movable card's handle at its top's middle (decisions 129, 134, 139): a box this wide and tall,
    // this far under the card's top, lit under the pointer and held anywhere in it; one rounded line in it.
    float windowDragHandleWidth = 64;
    float windowDragHandleHeight = 20;
    float windowDragHandleTop = 2;
    float windowDragLineWidth = 24;
    float windowDragLineThickness = 3;
    float windowDropOutlineWidth = 1.5f; // where a carried card or task lands: a soft outline (decision 134)
    float windowDialogWidth = 400;   // a window's question (decision 122): its panel, at most this wide
    float windowDialogPadding = 20;  // ...its content this far in // its corners; its rows' backgrounds nest in them (radius less padding, decision 121)
    float windowCardGap = 16; // between cards, across and down
    float expandedArtSize = 108; // expanded leading square: the cover, filling the card's shared height with its controls (decisions 094, 107, 119)
    float widePillWidth = 420;   // Content::widePill: the pill with a line of lyrics in it (decision 180)
    float smallCoverSize = 84;   // ...on a card that asks (Content::smallCover): room for a line of lyrics over the bar (decision 180)
    float slotGap = 10;         // between leading and center/bottom slots
    float rowSpacing = 4;
    float itemSpacing = 8;
    float looseItemSpacing = 24; // Row::loose, e.g. media controls
    float titleFontSize = 17;   // the type ramp steps 2 px: caption 13, body 15, title 17 (decision 024)
    float bodyFontSize = 15;
    float captionFontSize = 13; // the smallest text: ~11 px on screen at 100% after islandScale
    float displayFontSize = 48; // TextStyle::Display: a timer in a dial (decision 065)
    float cardTitleFontSize = 20; // TextStyle::CardTitle: a card's main line beside its cover (media's song, decision 107)
    float heroFontSize = 56;    // TextStyle::Hero: the one big number a card is about (Pomodoro's time, decision 107)
    float heroLineHeight = 52;  // ...its line: digits only, no descenders, so tighter than other text's
    float headingFontSize = 15; // TextStyle::Heading: a group's label, in the caption colour, a little over caption size (decision 090)
    float pageTitleFontSize = 26; // TextStyle::PageTitle: a window page's name (decisions 104, 112)
    // A window's own step of the ramp (decision 112): a little over the island's lists, under a card's.
    float windowTitleFontSize = 18;
    float windowBodyFontSize = 16;   // a setting's name, a sidebar entry (decision 219)
    float windowCaptionFontSize = 14; // a setting's value under its name, a page's subtitle, a dialog's message (decision 219)
    // Font weights, 100..900 (400 regular, 600 semibold; decision 024). Segoe UI Variable
    // (Windows 11) takes any value in between; other fonts use the nearest weight they have.
    float titleFontWeight = 700;   // bold: Segoe UI Variable's heaviest
    float bodyFontWeight = 600;    // semibold: text on the island reads heavier than on a page (decision 024)
    float captionFontWeight = 600;
    float displayFontWeight = 300; // big and still the lightest, like a clock face
    float cardTitleFontWeight = 800;
    // A page of lyrics (decision 180): its lines, and the one being sung; five lines to the page.
    float lyricFontSize = 24;
    float lyricFontWeight = 600;
    float lyricSungFontSize = 28;
    float lyricSungFontWeight = 800;
    float wheelValueFontSize = 16;   // a wheel's options (decision 213)
    float wheelValueFontWeight = 700;
    float wheelPickedFontSize = 24;  // ...and the one in its band
    float wheelPickedFontWeight = 800;
    float heroFontWeight = 800;    // heavy: the card's timer reads from across the desk (decision 107)
    float headingFontWeight = 600; // a group's label is quiet: its group's background sets it apart (decision 090)
    float pageTitleFontWeight = 800; // heavier: the page's one name (decision 112)
    // A window's text at its own weights again (decision 219): the blockiness was the island's edge
    // contrast (decision 218), not the weight.
    float windowTitleFontWeight = 700;
    float windowBodyFontWeight = 600;
    float windowCaptionFontWeight = 600;
    // Darkens antialiased text strokes (DirectWrite's grayscale enhanced
    // contrast): 0 = none, 1 = Windows' usual, higher = bolder-looking edges.
    float textContrast = 1.5f;
    // ...for a provider's windows, either theme (decisions 216, 218): 1.5 is for the island's light
    // text on dark glass, and in a window it turned edges hard and blocky. Also any dark text.
    float windowTextContrast = 0.5f;
    // A window's icons and checkboxes beside its semibold labels (decision 221): the icon font has
    // one thin weight. Unitless: an icon grows by this share of its size on every side (0: as the
    // font draws it); a checkbox's border in pixels at the font's 16 px (1: as the font's).
    float windowIconEmbolden = 0.01f;
    float windowCheckboxStroke = 1.5f;
    float inputFontSize = 15;   // a TextInput's text and placeholder: noticeable even when it isn't focused
    float iconSize = 18;
    float buttonSize = 36;
    float primaryButtonSize = 50;  // Button::primary: the card's main action, a filled circle (decision 064)
    float primaryGlyphSize = 22;
    float compactPrimaryButtonSize = 44; // a compact primary: the main action in a row of controls (media's ▶, decision 094)
    float compactPrimaryGlyphSize = 18;
    float playGlyphNudge = 0.08f;  // a primary ▶ moved right by this share of its width: a triangle's optical centre (decision 071)
    Vec2 toastPadding{ 14, 6 };    // a toast: room around its text and button inside its pill (decision 071)
    float toastBarHeight = 2;      // ...its countdown bar, along the pill's bottom (decision 199); 0: none
    std::size_t toastStackMax = 3;         // ...at most this many stacked; a new one past it pushes the oldest out (decision 208)
    float toastStackGap = 8;       // ...between them, one above the other
    float toastPressScale = 0.94f; // ...held down on its pill, it shrinks to this; let go there, it goes (decision 200)
    // A row's menu (decision 086): drawn in islandColor, its lit item in buttonHoverColor, its lines in trackColor.
    float menuMinWidth = 200;      // ...at least this wide, at most menuMaxWidth: as its longest label and shortcut
    float menuMaxWidth = 340;
    float menuItemHeight = 34;
    float menuPadding = 6;         // ...room around its items, inside it
    float menuItemInset = 12;      // ...an item's label and shortcut this far in from its lit band's ends
    float menuRadius = 14;
    float menuGap = 6;             // ...opened by the keys: this far beside its row
    float menuLineGap = 9;         // ...the room a line between groups takes
    float dividerThickness = 1;    // a Divider's line
    float dialInset = 10;          // a Dial: room between its time (and label) and its ring (decision 065)
    float groupGap = 20;           // Row::apart: space above a card's group (decision 066)
    float primaryHoverOpacity = 0.8f; // Button::primary under the pointer: its fill this much as strong (decision 066)
    float smallButtonSize = 32;   // Button::compact: list rows (a to-do's checkbox)
    float revealGlyphSize = 14;   // Button::revealOnHover (a to-do's delete): a smaller glyph, the same button and hover shape
    float iconFieldHeight = 26;   // TextInput::icon: a field that reads as a button ("+ Add task", decision 124)
    float inputHeight = 36;       // a TextInput: a little taller than the rows, easy to click into
    float listItemPadding = 6;    // Row::listItem: above and below its content; = listItemInset, so a checkbox's corners nest in the row's (decision 006)
    float listItemInset = 6;      // Row::listItem: its content in from the hover background's edges
    float sectionGap = 16;        // Row::section: space above a group's heading (decision 037)
    float groupItemPadding = 11;  // Row::grouped: above and below each row's content, in place of listItemPadding (decision 090)
    float groupRadius = 14;       // ...the group's background's corners (its colour: tileColor)
    float keyCapHeight = 26;      // Keys: a key cap's height; a one-character cap is at least this wide (decision 092)
    float keyCapPadding = 7;      // ...its label's room on each side
    float keyCapGap = 4;          // ...between caps, and around the words between them
    float segmentHeight = 32;     // Segments: the track's height (decision 093)
    float segmentInset = 3;       // ...the picked pill in from the track's edge
    float segmentPadding = 12;    // ...an option's room on each side of its label
    float keyCapRadius = 6;       // ...its corners (fill: tileColor over the group's; edge: trackColor)
    float listItemTextInset = 14; // ...where the edge item is text: clear of the background's rounded end (decision 030)
    float editInset = 6;          // editable Text is drawn this far in from its stretch, which its field fills when edited (decision 043)
    float buttonLabelPadding = 10; // a text button: its label plus this on each side        // hover circle; the click area also takes in half the gaps around it
    float buttonGlyphSize = 16;
    float pillButtonHeight = 36;   // Button::pill (decision 202): a glyph and a label on a rounded fill, a window question's answers
    float pillButtonPadding = 16;  // ...its content this far in from each end, at least
    float pillGlyphSize = 16;      // ...its glyph
    float pillGlyphGap = 8;        // ...between its glyph and its label
    float chipPadding = 14;        // a chip (Button::dot/value, decision 213): its content this far in from each end
    float chipDotSize = 8;         // ...its dot
    float chipGap = 8;             // ...between its dot, its name and its value
    float largeButtonSize = 40;      // Button::large: a card's main controls beside its ▶ (media's skips, decision 107)
    float largeButtonGlyphSize = 20;
    float buttonPressScale = 0.85f;
    float progressHeight = 4;
    float progressHitHeight = 16; // taller than drawn, so it's easy to click
    float progressKnobSize = 12;  // the scrub handle shown on hover
    // Buttons over a card's list (Content::overTop, decision 180): the list is hidden under each
    // and fades back in over this far past its edge (InList::holeFade).
    float overTopFade = 24;
    // A button opened into the control beside it (Row::leadingOpen, decision 180): a level's bar
    // (Progress::level) this wide, the pill under the two reaching this far past the bar.
    float levelBarWidth = 64;
    float openButtonPadding = 17; // past the bar's end and its knob, which reaches half its width over it
    // Progress::level: a volume's bar beside a card's title (decision 180)
    // A wavy bar (Progress::wavy, decision 167): one wave's length, how far it swings to each side of
    // the bar's line, how far back from its head it straightens out, how long one wave takes to
    // pass, and how long it takes to lie flat or rise again.
    float progressWaveLength = 28;
    float progressWaveAmplitude = 3;
    float progressWaveTaper = 26;
    // ...the least its ripples run past its knob, as a share of their own speed: playing, they
    // stay on the bar unless the knob is that close to their speed (decision 202).
    float progressWaveSlip = 0.5f;
    // ...and its knob, when it can be dragged: an upright pill at the head, always there,
    // progressPinGrow times bigger under the pointer or dragged; the track starts progressPinGap past it.
    float progressPinWidth = 4;
    float progressPinHeight = 12;
    float progressPinGrow = 1.3f;
    float progressPinGap = 3;
    Ms progressWavePeriod{ 1500 };
    Ms progressWaveSettle{ 900 };
    float timeLabelWidth = 56;  // fits "-1:02:05" at captionFontSize
    float ringThickness = 3;      // progress ring stroke (decision 010)
    float stepDotSize = 9;        // Steps: one dot per step; a pill step's height
    float stepDotGap = 8;
    float stepShortWidth = 14;    // StepLength::Short: a pill a little longer than a dot (the long break, decision 107)
    float stepLongWidth = 30;     // StepLength::Long: a long pill (a focus)
    float stepHaloWidth = 3;      // the current step's ring of its accent, faint, around it
    float stepHaloOpacity = 0.35f;
    float badgeSize = 8;          // a notification dot (decision 038)
    float badgeInset = 7;         // ...at least this far in from a widget's or tab's edges (its corner's rounding sets it, decision 038)
    float swatchSize = 24;        // Swatch: a colour sample (a theme on Settings' list, decision 030)
    Vec2 switchSize{ 40, 22 };    // Switch: an on/off setting's track (decision 053); the knob is its height, inset
    float switchKnobInset = 3;    // ...the knob this far inside the track
    float tagHeight = 18;         // Tag: "New" beside a setting not seen yet (decision 048)
    float tagPadding = 7;         // ...its text this far in from the pill's ends

    // Hover on buttons and the progress bar (decision 002: content only, not the pill).
    Ms hoverFadeDuration{ 120 };
    float artHoverGlyphSize = 22; // clickable art (media: opens its app): the "open" glyph shown on hover

    // Swimming (marquee) text: pauses at the start, then scrolls left in a loop.
    float marqueeSpeed = 30;      // pixels per second
    Ms marqueePause{ 1800 };
    float marqueeGap = 32;        // between the end of the text and its repeat
    float marqueeFadeWidth = 12;  // soft edges where text enters and leaves

    // Waveform ("now playing" bars). Paused, the bars rest as dots.
    std::size_t waveformBarCount = 3;
    float waveformBarWidth = 3;
    float waveformBarGap = 3;
    Ms waveformPeriod{ 1100 };    // one bar's rise-and-fall; neighbours are a bit slower

    // Split bubble (PS §3.1) and dragging it onto the pill to swap (decision 007).
    float bubbleSize = 32;        // width and height; shaped like the pill (straight top, rounded bottom)
    float bubbleGap = 8;          // pill to bubble at rest without flares; with them, the gap is both flares (decision 025)
    float dragStartDistance = 4;  // a press on the bubble that moves less is a click
    float bridgeThickness = 20;   // liquid neck between pill and bubble, at its thickest
    float bridgeReach = 6;        // edge gap at which the neck has thinned to nothing (< bubbleGap: none at rest)

    // Pull down to detach. A narrower return zone prevents chatter.
    float liftStartDistance = 8;  // allow more click jitter on the pill than on the bubble
    float liftDetach = 144;       // the first third of this pull stays anchored
    float liftAttach = 96;
    Ms liftFollowDuration{ 36 };
    Ms handleRevealDelay{ 350 };
    Ms handleHideDelay{ 220 };
    Ms handleWidthDuration{ 380 };
    Ms handleHeightDuration{ 320 };
    Ms handleFillDuration{ 220 };
    Ms handleContentDelay{ 120 };
    float handleShadowBlur = 4;
    Vec2 handleShadowOffset{ 0, 1 };
    Vec2 handleSize{ 54, 6 };
    Vec2 handleHoverSize{ 80, 9 };
    float handleInset = 5;
    Ms liftCatchDuration{ 180 };
    float floatingGap = 10;       // Floating: space above the island at rest
    float centreSnap = 48;        // let go this close to the screen's centre: back to dead centre
    float edgeSnap = 24;          // ...this close to a side edge: flush with it (never less than flareRadius)

    // The island's shadow, under the pill and the bubble (decision 018); colour in shadowColor.
    float shadowBlur = 16;
    Vec2 shadowOffset{ 0, 4 };    // down: the island hangs from the top edge
    // Under the expanded card's cover (decision 094), colour in artShadowColor: it sits on the card, not in it.
    float artShadowBlur = 12;
    Vec2 artShadowOffset{ 0, 3 };
    // ...and while its music plays on a dark island, a glow of its colour all round it instead
    // (artGlowColor, decision 169): this soft, straight under it.
    float artGlowBlur = 22;
    // Under a toast (decision 151), colour in toastShadowColor: it floats over the page, apart from it.
    float toastShadowBlur = 10;
    Vec2 toastShadowOffset{ 0, 6 }; // well down: a shadow below the pill, not a haze around it (decision 171)

    // Glass (decision 089): the blurred desktop behind the island, at one
    // brightness (glassLuminosityColor) like Windows' own acrylic, the island's
    // colours over it, and a light rim inside its edge, brightest along the
    // bottom. Windows 11 and dark islands only; colours in glassLuminosityColor,
    // glassRimColor, glassShadowColor.
    bool glass = false;           // drawn as glass now (withGlass): set by the app, not tokens.json
    // How strong the island's colours are over the blur, 1 solid, 0 none
    // (acrylic's tint opacity), at each Transparency pick (decision 096):
    // Low is dense, Medium as written, High clear. Over the plain blur, where
    // Windows won't even out its brightness, it needs more (Plain).
    // Cover part of the live backdrop while the Windows 11 Snap bar can appear.
    float glassSnapOpacity = 0.32f; // share of the remaining transparency
    Ms glassSnapIn{ 120 };
    Ms glassSnapHold{ 100 };
    Ms glassSnapOut{ 250 };
    float glassDenseOpacity = 0.3f;
    float glassOpacity = 0.1f;
    float glassClearOpacity = 0.04f;
    float glassDensePlainOpacity = 0.75f;
    float glassPlainOpacity = 0.45f;
    float glassClearPlainOpacity = 0.3f;
    Transparency glassTransparency = Transparency::Medium; // the user's pick: set by the app from Settings, not by tokens.json
    // Where Windows refuses acrylic's even brightness, the blurred desktop is
    // squeezed into a darker range instead (decision 100): each channel times
    // glassDarkenScale, plus glassDarkenLift. White comes out at their sum,
    // black at the lift; the clearer opacities (not Plain) go over it.
    float glassDarkenScale = 0.35f;
    float glassDarkenLift = 0.08f;
    // How much of the desktop's own brightness acrylic's even brightness
    // replaces, as a share of glassLuminosityColor's opacity, at each
    // Transparency pick (decision 100): it, more than the tint, sets how
    // see-through the glass looks. 1 keeps the colour's opacity (0.96: barely
    // any of the desktop's light and dark shows); lower lets more through.
    float glassDenseLuminosity = 1.0f;
    float glassLuminosity = 0.85f;
    float glassClearLuminosity = 0.7f;
    // Glass with the cover's colours (decision 090): the island stays
    // Midnight, and the cover's colour glows up from its bottom edge.
    float glassGlowHeight = 40.0f;  // px: the glow's reach up from the bottom edge, the same on the pill and a tall card
    float glassGlowOpacity = 0.8f;  // how strong the glow is along the bottom edge
    float glassGlowCurve = 2.5f;    // how it fades up its reach (glowFade): higher hugs the edge more; past 1, it melts away at the top
    // ...on an open card it's light, not a stain (decision 166): lighter (coverCardGlowLift), reaching
    // higher and fading slower, with a bright line of it along the bottom edge. Nothing a card has to
    // be read sits that low; the pill's text does, so the pill keeps the dark glow.
    float glassCardGlowHeight = 48.0f;
    float glassCardGlowCurve = 1.6f;
    float glassGlowEdgeOpacity = 0.9f; // the line's strength; 0: none, the rim as it is
    float glassRimWidth = 1;      // the rim's width, inside the edge
    // Liquid glass (decision 165): the user's other pick. The desktop behind
    // the island, blurred glassLiquidBlur px (a Gaussian's sigma, 2 to 16), bent in a rim
    // glassLiquidRim wide inside the edge: there it shows what's further
    // out, up to glassLiquidBend px past the edge at the edge itself, so
    // what's beside the island wraps into its lip. Its brightness times
    // glassLiquidDim, so white text reads over a white window; its colours
    // glassLiquidSaturation as strong; the lip lighter by up to
    // glassLiquidLipOpacity. The frosted fallback uses the compositor
    // highlight at glassLiquidHighlightOpacity until a liquid frame arrives.
    GlassStyle glassStyle = GlassStyle::Frosted; // the user's pick: set by the app from Settings, not by tokens.json
    Ms glassLiquidInterval{ 33 }; // ask Windows for at most ~30 desktop updates/s (morphs remain display-paced)
    float glassLiquidDispersion = 0.033f;
    float glassLiquidControlOpacity = 0.28f;
    float glassLiquidBlur = 8;
    float glassLiquidRim = 20;
    float glassLiquidBend = 34;
    float glassLiquidDim = 0.80f;
    float glassLiquidSaturation = 1.26f;
    float glassLiquidHighlightOpacity = 0.35f;
    float glassLiquidLipOpacity = 0.06f;
    // What's on glass, frosted or liquid (decision 175), has a shiny edge: a hairline round two of its
    // corners, the top left and the bottom right, this bright at its
    // brightest (liquidShine): a control's, and fainter, a
    // surface's (a Home widget, a toast).
    float glassLiquidShineOpacity = 0.45f;
    float glassLiquidSurfaceShineOpacity = 0.32f;

    // Expanded's page row along the top of the card (decisions 047, 165): an icon per page,
    // the shown one lit; panels' buttons in the corners.
    float tabHeight = 32;      // the row: its buttons' height, their hover shapes
    float tabRowInset = 12;    // from the card's edge: just inside the top band (collapseZoneHeight), not the card's padding
    float tabRowGap = 6;       // between the row and the card's content
    float tabIconSize = 32;    // a page's icon in the row's list: its button's square, lit for the shown page (decision 165)
    float tabIconGap = 4;      // ...between two of them, and between the buttons at the row's ends
    float rowButtonWidth = 44;    // a panel's button at one of the row's ends (Settings, Search; decision 113)
    float tabMutedOpacity = 0.5f; // a page-row icon not shown: grey and this strong until hovered (decision 072)

    float largeIconSize = 20;     // Icon::large: the icon over a window's question
    float focusRingWidth = 2;     // the keyboard's focus ring (decision 033), drawn inside what has focus

    // Smaller transitions: the ears and corners folding, a lift sinking, a
    // list's rows (ease-out, TR §5). The pill's own morph is a spring, below.
    Ms morphDuration{ 300 };
    Ms islandStyleDuration{ 86 }; // time the notch corners took to retract
    Bezier morphEase{ { 0.16f, 1.0f }, { 0.30f, 1.0f } };
    // The pill's morph (decision 080, core/motion.h): a spring, settled by the
    // end of its time. Bounce 0 never goes past; 0.25 goes about 3% past and
    // back. Shrinking overshoots horizontally only. Its time grows with
    // the square root of how far it goes: the shortest for none, the reference
    // at morphReferenceDistance, never more than the max (only a guard).
    Ms morphGrowShortest{ 220 };
    Ms morphGrowReference{ 400 };
    Ms morphGrowMax{ 600 };
    float morphGrowBounce = 0.27f;
    Ms morphShrinkShortest{ 240 };
    Ms morphShrinkReference{ 390 };
    Ms morphShrinkMax{ 480 };
    float morphShrinkBounce = 0.42f;
    float pillCompressionLimit = 0.10f; // fraction of resting width on card collapse
    float handleCompressionLimit = 0.07f;
    float morphShrinkSettle = 4.53f; // first rebound halfway through the collapse
    float morphReferenceDistance = 500;
    float morphSpringSettle = 7; // how front-loaded the spring is: 8.5 felt rushed on big morphs, 6 slow on all
    // Small things settling with a hint of overshoot: the tab marker gliding,
    // a toast coming up, a switch's knob, content arriving.
    Bezier settleEase{ { 0.3f, 1.3f }, { 0.5f, 1.0f } };
    float contentArriveScale = 0.96f; // new content grows from this while fading in
    Ms contentArriveDuration{ 200 };  // ...over this, settling with the pill, not after it
    Ms contentStagger{ 14 };          // ...each row this long after the one above
    std::size_t contentStaggerRows = 4; // rows past this arrive with the last
    // A new alert in a pill that keeps its size: it swells this much and springs back.
    float alertPulseScale = 1.05f;
    Ms alertPulseDuration{ 420 };
    // Let go mid-drag, the island or bubble carries the pointer's speed into its landing.
    float flingMaxSpeed = 2;  // pixels per ms
    Ms flingStale{ 80 };      // the pointer still this long before letting go: no fling
    // Windows' "Animation effects" off (decision 080): morphs are this short, with
    // no overshoot, stagger, fling or pulse. Set by the app, not by tokens.json.
    bool reducedMotion = false;
    Ms reducedMotionDuration{ 120 };

    // Content crossfades slightly after the pill starts morphing.
    Ms contentFadeDuration{ 150 };
    // A Hero time's digits roll as they change (decision 107): the new one
    // falls in from above as the old one drops out below, over this long.
    Ms digitRollDuration{ 380 };
    // The line being sung (Text::drops, decision 180): the new one falls in
    // from above as the old one drops out below, over this long.
    Ms lyricDropDuration{ 420 };
    // A line too long for its frame (Text::scrollUntil): of the time it has, it holds still at
    // its start this share and at its end this share, and scrolls between; with less than
    // lyricScrollLeast in all it isn't scrolled (it would only rush past).
    float lyricScrollHoldStart = 0.3f;
    float lyricScrollHoldEnd = 0.2f;
    Ms lyricScrollLeast{ 1200 };
    Ms followScrollDuration{ 650 }; // a list kept on a row that moves on (Host::centre): each step a slow glide
    Ms lyricLead{ 350 };
    float noteHoverScale = 1.3f;  // ...a break's note sign, one small glyph: by this much, to show at all
    float lineHoverScale = 1.02f; // a text that takes a click (Text::actionId), under the pointer: this much bigger, and bright // ...and it's shown this long before it's sung: time to read its first words
    // A card's cover changing size (Content::smallCover coming or going,
    // decision 180): it grows or shrinks, and what's around it glides, over this long.
    Ms coverResizeDuration{ 320 };
    Ms openButtonDuration{ 260 }; // Row::leadingOpen's pill growing out of its button, and back
    // New content starts arriving once the growing pill is this share of the
    // way to its new size (decision 080): with the spring that's early, and it
    // follows the morph's own timing. A shrinking pill shows it at once.
    float contentRevealAt = 0.6f;
    // Colours easing to new ones (a cover's tint, a theme pick; decision 051):
    // the island's fill, the shadow, marks and content shapes. Text switches
    // at once. One duration per speed the user can pick in Settings (decision 053).
    // How a recolour moves (decision 171): slow off the mark, slow to land.
    // With no curve of ours Windows eases a fade its own way, quick at the
    // start: over seconds, a cover's colours leaving looked like a jump.
    Ms islandThemeDuration{480};
    Bezier islandThemeEase{{.2f, 0}, {.2f, 1}};
    Bezier recolorEase{ { 0.55f, 0.0f }, { 0.45f, 1.0f } };
    Ms recolorFast{ 800 };
    Ms recolorMedium{ 2000 };
    Ms recolorSlow{ 4000 };
    FadeSpeed fadeSpeed = FadeSpeed::Medium; // the user's pick: set by the app from Settings, not by tokens.json
    std::optional<Ms> recolorFor; // this one recolour over the morph's time, not the fade's (decision 193): set by the app for one commit, not by tokens.json

    // Press feedback: squash on mouse-down, spring back with overshoot (y > 1) on release.
    float pressScale = 0.96f;
    Ms pressDownDuration{ 100 };
    Bezier pressDownEase{ { 0.4f, 0.0f }, { 0.2f, 1.0f } };
    Ms pressReleaseDuration{ 220 };
    Bezier pressReleaseEase{ { 0.34f, 1.56f }, { 0.64f, 1.0f } };

    // Arbitration (PS §6).
    Ms alertDuration{ 3000 };
    // The top band of an expanded island (decision 108): a click there always
    // closes it; under the pointer, a soft glow fades down from the top edge.
    float collapseZoneHeight = 12;
    float collapseGlowHeight = 28;
    // It spreads in from the top edge's middle (this share of its width, a sliver
    // tall) to its full size as it fades in, over collapseGlowDuration; it fades out shrinking back.
    float collapseGlowSpread = 0.3f;
    Ms collapseGlowDuration{ 280 };
    float collapseGlowOpacity = 0.12f; // the theme's text colour, this strong at the edge: a light glow on a dark island, a shade on a light one
    Ms toastDuration{ 5000 }; // a toast at a card's bottom goes after this (decision 071)
    Ms toastNoteDuration{ 2500 }; // ...one with no button, only a note ("Copied as Markdown"), sooner, with no bar (decision 204)
    Ms toastSlideDuration{ 260 }; // ...and slides up from below the card's edge, fading in, and back down, over this
    Ms menuOpenDuration{ 140 };   // a row's menu grows and fades in from where it opens, over this (decision 086); it goes at once
    // A chip's wheel (decision 213): a raised panel over its chip, wheelGap above it (below where
    // there's no room), wheelWidth wide, wheelRows options wheelRowHeight apart in it, wheelPadding
    // in from its edges; the picked one in a band wheelBandHeight tall across its middle.
    float wheelWidth = 140;
    float wheelRowHeight = 32;
    float wheelBandHeight = 40;
    std::size_t wheelRows = 5;
    float wheelPadding = 8;
    float wheelRadius = 16;
    float wheelGap = 12;
    Ms wheelOpenDuration{ 200 };   // it grows and fades in from its chip over this...
    Ms wheelCloseDuration{ 150 };  // ...and shrinks back into it, fading out, over this
    Ms wheelScrollDuration{ 220 }; // a step of the wheel glides its options over this
    Ms stepFadeDuration{ 300 };    // a step's new colour, a chip's new value, a window's timer ring paused or running: faded over this
    // A provider may open a window, or bring one to the front, only this
    // soon after the user acted on it (decision 104): nothing pops up by itself.
    Ms windowOpenGrace{ 3000 };
    std::size_t windowsPerProvider = 4; // open at once; past it, opening another is refused
    std::size_t commandsPerProvider = 24; // published at once (decision 160); past it, the rest are dropped
    Ms windowRevealLatest{ 250 }; // a new window shows once its first frame is drawn, or this long after it was asked to, whichever is first

    Ms expandedIdleTimeout{ 8000 };
    Ms heldAlertMaxAge{ 30000 };
    std::size_t alertQueueCapacity = 5;

    // After any app starts/stops playing, ask Windows again this much later:
    // its "current session" can switch slightly after the playback event.
    Ms mediaSessionRecheck{ 300 };
    // With no session left, what's shown stays this long before it ends:
    // some apps drop theirs for a moment on every track change (decision 074).
    Ms mediaSessionGoneGrace{ 1500 };
    // A track that comes within this long of a skip asked from the card shows
    // without an alert: the user chose it, and saw it come (decision 189).
    Ms mediaSkipQuiet{ 5000 };
    // Lyrics (decision 180): a record's length may differ from the track's by
    // this much and still be the same cut of the song; and how many songs'
    // lyrics (or the lack of them) are remembered, so going back asks nothing.
    // Media's volume bar opens this long after the pointer comes onto its speaker (decision 180):
    // passing over it opens nothing.
    Ms volumeOpenDelay{ 150 };
    Ms lyricsDurationTolerance{ 3000 };
    std::size_t lyricsRemembered = 20;
    // A track shows at once; its cover fades in over this when it's read (decision 056).
    Ms mediaArtFade{ 400 };
    // After a track change, the cover is read again this much later: apps
    // (Chrome) can send the title first and the right picture after.
    Ms mediaArtRecheck{ 800 };
    // A track still without a cover is read again this many times, each wait
    // one mediaArtRecheck longer (0.8, 1.6, 2.4 s...): Spotify can add the
    // picture seconds after the title, with no event, or hand out one that
    // can't be read yet (decision 056).
    std::size_t mediaArtRechecks = 5;
    // Reads of a session go one at a time (decision 005); one still running
    // after this is taken as stuck, and doesn't hold the next one back.
    Ms mediaReadStuck{ 2000 };
    // Hidden for a fullscreen app, the island checks again this often: Windows'
    // exclusive-fullscreen flag can clear without any window event (decision 059).
    Ms fullscreenRecheck{ 2000 };
    // Display changes come in bursts (a game's mode changes, a monitor waking):
    // the island is put back on its monitor once they've been quiet this long (decision 187).
    Ms displaySettle{ 500 };
    // A session read that fails (an app mid-switch) is retried this many times.
    std::size_t mediaReadRetries = 3;

    // The island in the playing cover's colours (decision 051): the cover's
    // hue at these OKLCH lightnesses (0..1) and chromas, in the theme's own
    // recipe (decision 022): a dark theme gets a tinted near-black, a light one a pale tint.
    Ms coverTintLinger{ 1500 };          // nothing plays any more: the cover's colours stay this long (a track change pauses for a moment)
    float coverVividSaturation = 0.25f;  // a cover's pixel counts as coloured from this saturation (0..1) up
    float coverMinVivid = 0.05f;         // ...and a cover needs this share of them, or it's grey and the theme stays
    float coverDarkIsland = 0.24f;       // dark themes: the island's lightness
    float coverDarkAccent = 0.72f;       // ...the accent's (progress, waveform, tiles, hover)
    float coverDarkInk = 0.94f;          // ...text and icons'
    float coverLightIsland = 0.92f;      // light themes: the same three
    float coverLightAccent = 0.58f;
    float coverLightInk = 0.3f;
    // How coloured the island and the accent are (OKLCH chroma, 0: grey), from
    // a muted cover to a vivid one (decision 054): [muted, vivid].
    Vec2 coverIslandChroma{ 0.04f, 0.12f };
    Vec2 coverAccentChroma{ 0.12f, 0.22f };
    float coverFullChroma = 0.2f;        // a cover's main colour this vivid (chroma) or more counts as fully vivid
    float coverSecondShare = 0.3f;       // a second hue needs this share of the main one's weight to make a gradient
    float coverInkChroma = 0.03f;        // ...text and icons: barely, so they read as white or ink
    float coverDarkGlow = 0.45f;         // glass (decision 090): the glow's lightness; its chroma is the accent's
    // ...lighter for a hue whose most vivid lightness (its cusp) is high (decision 098):
    // from coverDarkGlow at a cusp of .x (red, purple, blue stay) to coverDarkGlowLifted at .y and up (yellow, green, cyan).
    Vec2 coverGlowLiftCusp{ 0.64f, 0.74f };
    float coverDarkGlowLifted = 0.56f;
    float coverCardGlowLift = 0.15f;     // an open card's glow: this much lighter than the pill's (decision 166)
    float coverGlowEdgeLift = 0.1f;      // ...and the line along its bottom edge, this much lighter again
    float coverArtGlow = 0.75f;          // how strong the glow round the cover itself is (artGlowColor, decision 169)

    // Colours: every colour the island draws. tokens.json writes [r, g, b] or
    // [r, g, b, alpha], channels 0..255 and alpha 0..1, like CSS rgba().
    Color islandColor{ 0, 0, 0 };
    Color islandHighlightColor{ 46, 46, 46 }; // the pill while the dragged bubble is over it (decision 007)
    // The island's right end: a gradient from islandColor (decision 054). Not
    // in tokens.json: islandColor's, unless a two-colour cover sets it.
    Color islandSecondColor{ 0, 0, 0 };
    // The glow along the island's bottom edge (decision 090): glass with the
    // cover's colours. Not in tokens.json: none (clear) unless a cover sets it.
    Color islandGlowColor{ 0, 0, 0, 0 };
    // ...an open card's, lighter, and the line along its bottom edge (decision 166). Set the same way.
    Color islandCardGlowColor{ 0, 0, 0, 0 };
    Color islandGlowEdgeColor{ 0, 0, 0, 0 };
    // The glow round the card's cover while it plays (decision 169): the card glow's colour,
    // coverArtGlow strong. Set the same way; clear: the cover's plain shadow (artShadowColor).
    Color artGlowColor{ 0, 0, 0, 0 };
    Color titleTextColor{ 255, 255, 255 };
    Color bodyTextColor{ 255, 255, 255, 179 };
    Color captionTextColor{ 255, 255, 255, 140 }; // also Digits
    Color iconColor{ 255, 255, 255, 230 };
    Color buttonColor{ 255, 255, 255, 242 };       // glyph, and a toggle's "on" dot
    Color buttonOffColor{ 255, 255, 255, 128 };    // a toggle that's off
    Color buttonDisabledColor{ 255, 255, 255, 77 };
    Color buttonHoverColor{ 255, 255, 255, 41 };   // the shape behind a hovered button
    Color artHoverColor{ 0, 0, 0, 115 };           // dims clickable art under the pointer, behind its "open" glyph
    Color artHoverGlyphColor{ 255, 255, 255, 242 }; // that glyph: over dimmed art, so light in every theme (decision 022)
    Color trackColor{ 255, 255, 255, 61 };         // a progress bar's or ring's empty part
    Color liveColor{ 255, 255, 255, 230 };         // progress fill, waveform: when the content has no accent
    Color knobColor{ 255, 255, 255 };
    Color stepDoneColor{ 255, 255, 255, 191 };
    Color stepTodoColor{ 255, 255, 255, 51 };
    Color tabSelectedColor{ 255, 255, 255, 41 };
    Color hoverColor{ 255, 255, 255, 20 };         // a page-row button or a list row under the pointer
    Color windowFloatDividerColor{ 255, 255, 255, 31 }; // the floating timer's line (decision 206)
    Color windowFloatEdgeColor{ 255, 255, 255, 15 }; // ...and its edge (decision 206)
    Color tileColor{ 255, 255, 255, 20 };          // grouped rows' background (decision 090); a window's groups
    Color windowPaneColor{ 255, 255, 255, 8 };     // a window's page pane, over islandColor (its sidebar's): a shade lighter (decision 104)
    Color focusRingColor{ 255, 255, 255, 153 };    // around what the keyboard has focus on (decision 033): a theme's accent
    Color inputColor{ 255, 255, 255, 26 };         // a text field's background (decision 016)
    Color placeholderTextColor{ 255, 255, 255, 128 }; // "Add a to-do…": like body text, a little dimmer
    Color tagTextColor{ 255, 255, 255 };           // a Tag's text; its pill is badgeColor, like the dots it goes with (decision 048)
    Color selectionColor{ 10, 132, 255, 115 };     // selected text in a field (decision 043): readable on dark and light themes
    Color windowScrimColor{ 0, 0, 0, 115 };       // under a window's question: the window dimmed (decision 122)
    Color dangerColor{ 255, 69, 58 };              // a destructive button's label: a dialog's "Clear all" (decision 020); a failed toast's ✕ (decision 208)
    Color successColor{ 48, 209, 88 };             // a toast saying it worked: its ✓ (decision 208)
    Color badgeColor{ 255, 69, 58 };               // a notification dot (decision 038): the red every OS uses for "new"
    Color imagePlaceholderColor{ 255, 255, 255, 31 }; // art that hasn't arrived
    Color shadowColor{ 0, 0, 0, 115 };             // under the island in every mode; its alpha is the shadow's strength
    Color artShadowColor{ 0, 0, 0, 102 };          // under the expanded card's cover (decision 094)
    Color toastShadowColor{ 0, 0, 0, 140 };        // under a toast (decision 151): dark enough to show on a dark page
    Color glassShadowColor{ 0, 0, 0, 51 };         // ...as glass (decision 089): fainter, since it also shows through the island
    Color pickerOutlineColor{ 255, 255, 255, 89 }; // the file dialog's island's outline, all the way round (decision 181)
    Color glassRimColor{ 255, 255, 255, 46 };      // glass's rim (decision 089), at its brightest along the bottom
    // Glass's brightness (decision 089): the blur takes this colour's
    // lightness, keeping the desktop's hue, this strongly (alpha), as Windows'
    // acrylic does; 0 alpha: the desktop's own brightness shows, lighter.
    Color glassLuminosityColor{ 28, 28, 28, 245 };
    Color pomodoroFocusColor{ 255, 99, 71 };       // accents (decision 010)
    Color pomodoroBreakColor{ 52, 199, 89 };

    // Pomodoro (decision 009): focus rounds with short breaks, a long break after the last round.
    Ms pomodoroFocus{ 1500000 };
    Ms pomodoroBreak{ 300000 };
    // Setting the plan on the dormant card (decision 044): each − / + moves by a step, from one step up to the max.
    Ms pomodoroFocusStep{ 300000 };
    Ms pomodoroFocusMax{ 7200000 };
    Ms pomodoroBreakStep{ 60000 };
    Ms pomodoroBreakMax{ 3600000 };
    Ms pomodoroLongBreak{ 900000 };
    std::size_t pomodoroRounds = 4;
    // A session counts as finished (decision 061) with at most this many focus phases skipped.
    std::size_t pomodoroFocusSkipsAllowed = 1;
    std::size_t todoMaxLength = 150; // characters in a to-do: wraps onto a few lines at most (decision 045)
    std::size_t taskGroupNameMaxLength = 40; // a task group's name, edited in place (decision 117)
    // Lists (Row::list, decision 029): the window shows this many rows (the
    // half says there's more), the wheel moves scrollStep per notch, easing
    // over scrollDuration; a press dragged dragStartDistance picks a row up.
    float listVisibleRows = 4.5f;
    float scrollStep = 40;
    Ms scrollDuration{ 180 };
    Ms windowSidebarDuration{ 300 }; // a sidebar collapsing or opening, and the page making room (decision 206)

    // Updates (decision 036): the first check this long after start (not in
    // the middle of starting up), then one per interval, kept across restarts;
    // a check that failed (offline) tries again after updateRetry.
    Ms updateFirstCheckDelay{ 15000 };
    Ms updateCheckInterval{ 86400000 };
    Ms updateRetry{ 3600000 };
    // File search (decision 076): this long after start, the app looks for
    // the service, sets it up if missing, and asks it to update if older.
    Ms searchSetupDelay{ 20000 };
    // An older service asked to update is looked at again this long after
    // (just past the service's own 10 min between updates); still old, it's
    // asked again, at most serviceUpdateTries times per start (decision 076),
    // waiting twice as long each time, up to serviceUpdateRetryMax: 11, 22,
    // 44, 88 and 120 min, so the tries outlast the hour GitHub turns a
    // service away for (decision 190).
    Ms serviceUpdateRetry{ 660000 };
    Ms serviceUpdateRetryMax{ 7200000 };
    std::size_t serviceUpdateTries = 5;
    // A double-tap shortcut ("Double Ctrl", decision 079): the second press
    // within doubleTap of the first letting go; each press at most
    // doubleTapHold long (a held Ctrl is someone about to press Ctrl+C).
    Ms doubleTap{ 350 };
    Ms doubleTapHold{ 300 };
    // A shortcut that can't bring the island forward at once (Start or
    // search still closing, decision 089) tries again this often, this many times.
    Ms foregroundRetry{ 30 };
    std::size_t foregroundRetries = 20;
    // Search's card (decision 079): at most this many rows of each group, so
    // a hundred files never push the app you meant off the list; the list's
    // window in rows; and how old the list of apps may get before the card
    // reads it again (decision 077).
    std::size_t searchAppRows = 5;
    std::size_t searchSettingRows = 3;
    std::size_t searchCommandRows = 3; // providers' commands, after the apps (decision 160)
    std::size_t searchFileRows = 8;
    std::size_t searchIconCache = 400; // result icons kept in memory; past it, they're all read again
    float searchVisibleRows = 8.5f;
    Ms launcherRefresh{ 600000 };
    // By a file dialog (decision 181): its island's card keeps pickerCardRoom
    // above the taskbar, moving up over the dialog if it must; the island
    // fades in and out over pickerFade. A dialog whose file view isn't built
    // yet is looked at again after pickerRecheck; the dialog gets
    // pickerSendTimeout to take a path.
    float pickerCardRoom = 460;
    float pickerPullMax = 22;  // dragged toward the list's other end, the pill leans this far at most before it goes (decision 186)
    Ms pickerLean{ 140 };      // ...following the pointer this far behind,
    Ms pickerSettle{ 320 };    // ...and let go, it's back upright over this
    Ms pickerMove{ 280 };      // sent to the list's other end, it glides there over this,
    float pickerMoveSnap = 11; // ...setting off sharply (a spring's settle, as morphSpringSettle: higher does more of its moving early)
    float pickerFloatGap = 24; // floating inside a screen-tall dialog: this far above the file list's bottom, clear of its scrollbar
    Ms pickerFade{ 150 };
    Ms pickerRecheck{ 150 };
    Ms pickerSendTimeout{ 500 };

    // The app themes the Settings card offers, in its order; the first is the
    // default (decision 022). tokens() already has the picked one applied.
    std::vector<Theme> themes;

    bool operator==(const Tokens&) const = default;
};

// The colour fade's duration at the picked speed (recolorFast/Medium/Slow).
Ms recolorDuration(const Tokens& t);

// The curve a colour fade `duration` long runs along (decision 171):
// recolorEase if it's as long as a recolour (the shortest of the three
// speeds); none for the quick ones (hover, a switch), which answer a click
// and keep the compositor's own.
std::optional<Bezier> recolorCurve(const Tokens& t, Ms duration);

// The island's fill as drawn (decision 089): `color`, or as glass, see-through
// by glassOpacity; by glassPlainOpacity over the plain blur (`evenBlur`
// false: Windows refused to even out its brightness); the Dense or Clear
// ones at a Low or High Transparency pick (decision 096). The pill, the
// bubble and the neck between them all use it.
Color islandFill(const Tokens& t, Color color, bool evenBlur = true);
// ...the share it keeps of a colour's opacity: 1 when not glass. The island
// over the glass applies it to a whole layer (decision 097).
float glassShare(const Tokens& t, bool evenBlur = true);

// How bright a shiny edge is (decision 165): a control's
// (glassLiquidShineOpacity) or, `surface`, a widget's or a toast's
// (glassLiquidSurfaceShineOpacity), while the island is glass, frosted or
// liquid (decision 175: first liquid glass's alone), within 0..1; none on a
// solid island.
float liquidShine(const Tokens& t, bool surface = false);

// The rim's line at its brightest (decision 089): glassRimColor, or `shiny`
// (the island is glass, decision 175) that colour at
// glassLiquidHighlightOpacity: the pane's bright edge.
Color glassRimAt(const Tokens& t, bool shiny);

// The colour acrylic's even brightness takes its lightness from:
// glassLuminosityColor, its opacity times the Transparency pick's share
// (glassDense/-/ClearLuminosity, decision 100).
Color glassLuminosityAt(const Tokens& t);

// The glow's fade (decision 090): at `up` of its reach (0 the bottom edge, 1
// its top), the share of its colour left: (1 - up)^glassGlowCurve. Steep at
// the edge, so the colour hugs it; flat at the top, so it melts into the card
// with no line. Drawn as kGlowStops gradient stops sampling it, evenly.
float glowFade(const Tokens& t, float up);
float glowFade(float curve, float up); // ...along another curve (a card's)
constexpr int kGlowStops = 9;

// How the glow is drawn on the pill, alerts and the bubble, or on an open
// card (decision 166): its colour at the bottom edge, how far up it reaches
// and along which curve it fades, and the line along the edge (clear: none,
// the glass's rim as it is).
struct GlowLook {
    Color color;
    float height = 0;
    float curve = 1;
    Color edge{ 0, 0, 0, 0 };
};
GlowLook glowLook(const Tokens& t, bool card);

// The glow a fade heads for, from the one `shown` (decision 173). Going
// out (`next` is clear, `shown` wasn't), it keeps what was shown, only
// clear: the same colour, reach and curve. Without that a cover's glow
// leaving jumped as its fade began: an open card's reach and curve snapped
// to the pill's, and its colour headed for clear *black*, which darkens a
// glow long before it thins it. Anything else: `next` as it is.
GlowLook glowTowards(const GlowLook& next, const GlowLook& shown);

// The shadow under the card's cover (decision 094), or, while a cover's glow
// is set (artGlowColor, decision 169), that glow: its colour, how soft, and
// where it falls (a glow: straight under the cover, so it shows all round).
struct ArtShadow {
    Color color;
    float blur = 0;
    Vec2 offset;
    bool operator==(const ArtShadow&) const = default;
};
ArtShadow artShadow(const Tokens& t);

// A pale colour: perceived brightness past half. A theme whose island is pale
// is a light theme (decision 030).
bool pale(Color color);

// `t` as glass if the user picked it (decision 089), except on a pale island
// (a light theme, or its cover tint): glass there turns its dark text grey on
// whatever the desktop shows.
Tokens withGlass(Tokens t, bool picked);

// The active tokens: defaults until the app applies a loaded tokens.json.
const Tokens& tokens();

// App only, on the UI thread. The one piece of global state in core/: config
// that everything reads and only the tokens.json reload writes.
void setTokens(const Tokens& tokens);

} // namespace cup
