#pragma once
// What providers put on the island: a subset of the PS §5 content model
// (decision 004). Providers describe; the host lays out and draws. Pure data.

#include "core/geometry.h"
#include "core/shortcuts.h"

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <utility>
#include <vector>

namespace cup {

using Ms = std::chrono::milliseconds;

// Built-in icons; the renderer maps them to font glyphs.
enum class Glyph { Play, Pause, Next, Previous, Shuffle, Repeat, RepeatOne, Source, Music, Warning, Timer, Stop, Home,
                   Sun, Moon, Copy, Checked, Unchecked, Delete, Edit, OpenApp, Settings, ChevronLeft, ChevronRight, Download, Centre,
                   Minus, Plus, Pin, Pinned, Fire, Chart, ChevronDown, Search, File, Folder, Close, Refresh, Reset,
                   Palette, Sliders, Expand, Maximize, Restore, Minimize, CloseWindow, Grip, More, Gauge, Volume, VolumeLow, VolumeMid, Muted, Lyrics, Sync, Sidebar, Tasks,
                   Success, Failure,
                   StopSolid, PauseSolid, PlaySolid, NextSolid }; // *Solid: the canvas's filled shapes, drawn, not a font's (decision 206)

// Display: a big number, the card's centre (a timer). Heading: a group's label over its rows (Settings'
// "General", "Dark"): small and quiet, since the group's background already sets it apart (decision 090).
// Result and ResultDetail: a search result's name and the line under it (decision 079).
// PageTitle: a window page's name, over its groups (decision 104).
// CardTitle: a card's main line beside its cover, bigger and heavier than Title (media's song, decision 107).
// Hero: the one big number a card is about, heavy (Pomodoro's time); its digits roll as they change (decision 107).
// Window*: Title, Body and Caption a step up in a standalone window (decision 112);
// the window's layout swaps them in, providers write the plain three.
// WindowHero: a window's one big time, in its timer's ring; WindowDigits: a small time beside
// controls, the floating timer's (decision 206). Both tabular, their colons quiet.
// Lyric, LyricSung: a line on a page of lyrics, and the one being sung, bigger and bright; sized so
// the page shows five lines, to be read from across a desk (decision 180).
// WheelValue, WheelPicked: a wheel's options (Button::wheel), and the one in its band, big and bright (decision 213).
enum class TextStyle { Title, Body, Caption, Digits, Display, Heading, Result, ResultDetail, PageTitle, Hero, CardTitle,
                       WindowTitle, WindowBody, WindowCaption, Lyric, LyricSung, WindowHero, WindowDigits, WheelValue, WheelPicked };

// sRGB plus opacity. As an activity's accent (decision 010) it tints only
// live data: progress fills (bar and ring), the current step, waveform bars.
// Never text, icons or the island itself. Every colour the island draws is
// one of these, in tokens.json.
struct Color {
    std::uint8_t r = 255, g = 255, b = 255;
    std::uint8_t a = 255; // opacity
    bool operator==(const Color&) const = default;
};

// Decoded pixels: BGRA, premultiplied alpha, rows of width * 4 bytes.
// Shared and immutable, so state copies are cheap; new pixels = new ImageData.
struct ImageData {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> bgra;
};

// Playback position, extrapolated by the host so providers don't send
// once-a-second updates (PS §4).
struct Timeline {
    Ms position{};
    Ms duration{};
    Ms anchoredAt{}; // app time at which `position` was true
    float rate = 1.0f;
    bool playing = false;

    Ms positionAt(Ms now) const;   // clamped to [0, duration]
    float fractionAt(Ms now) const; // 0..1, 0 if duration unknown
    bool operator==(const Timeline&) const = default;
};

// --- Items: the leaves a row is made of ------------------------------------
struct Text {
    std::string value;
    TextStyle style = TextStyle::Body;
    bool alignEnd = false; // right-aligned in its frame
    bool marquee = false;  // too long: scrolls ("swims") in a loop instead of ending in "…"
    bool centred = false;  // centred in its frame (wins over alignEnd)
    float scale = 1;       // drawn this many times its style's size: set by the host only (a grown timer's time, decision 212)
    bool struck = false;   // struck through: a solved to-do
    // Its numbers (every run of digits) in the brightest text colour, the rest
    // in its style's: values picked out among quiet words, in one text, so
    // the spacing is the font's ("2 cycles · 3 h 20 min", decision 068).
    bool brightDigits = false;
    // Editable in place (decisions 029, 043): a click on it, or a Button with
    // `editsText` and this actionId, turns it into a field holding its text;
    // Enter sends the provider Action{editAction, text}, Esc leaves it as it was.
    std::string editAction;
    std::size_t editMaxLength = 0; // ...and edited, at most this many characters (decision 045). 0: no limit
    // Wraps onto as many lines as it needs instead of ending in "…" (a
    // to-do, decision 045). The only stretching item in its row.
    bool wrap = false;
    // Laid out as wide as this text would be instead of its own (at a row's
    // edges, or in a hugging row): a value that changes keeps one column, and
    // rows with it line up ("120 min" for "5 min" and "25 min", decision 063).
    std::string sizedAs;
    // A second line under it, in caption style: a search result's folder
    // (decision 079). Too long, it loses its start, not its end
    // ("…\\projects\\cwatis\\Debug"): for a path, the end tells two apart.
    std::string detail;
    // ...and too long, the detail ends in "…" instead: a description
    // ("Version 0.6.14"), where the start says the most (decision 090).
    bool detailTrimsEnd = false;
    // Parts drawn brighter and bolder: (byte offset, byte length) into
    // `value`, what a search matched (decision 079).
    std::vector<std::pair<std::size_t, std::size_t>> bright;
    // Short of room in its row, this text gives up its width before the row's
    // other texts do: a file's folder beside its name, so the name stays
    // readable and the path takes the "…" (search, decision 079).
    bool yields = false;
    // A new value comes in from above as the old one goes out below (or the other way: `rises`), the
    // whole line at once: the line being sung (Lyrics, decision 180).
    bool drops = false;
    // ...or the other way (with `drops`): it rises in from below as the old one leaves at
    // the top. Rows of these back to back, each taking the text of the one under it, read
    // as one list scrolling up (a page of lyrics, decision 180).
    bool rises = false;
    // Too long for its frame (with `drops`), it's scrolled once from its start to its end
    // by this moment (app time), holding still at each for a while, instead of ending in
    // "…": a line of lyrics read whole before the next one (decision 180). None: it ends in "…".
    std::optional<Ms> scrollUntil;
    // Clickable: sent to its provider like a button's (the line being sung opens its page, decision 180).
    std::string actionId;
    // Slanted: words being sung, told apart from the song's name and artist over them (decision 180).
    bool italic = false;
    // Host-filled: `value` with the spaces where its lines break turned into
    // '\n' (same length, so offsets hold). Empty: one line.
    std::string wrapped;
    bool operator==(const Text&) const = default;
};
struct Image {
    std::shared_ptr<const ImageData> data;
    std::string actionId; // clickable when set: sent back to the provider (media art opens its app)
    bool operator==(const Image&) const = default;
};
// An icon's colour: the usual, or what it says (a toast's ✓ or ✕, decision 208): successColor, dangerColor.
enum class IconTone { Plain, Success, Danger };
struct Icon {
    Glyph glyph = Glyph::Music;
    IconTone tone = IconTone::Plain;
    bool large = false; // largeIconSize: the icon over a window's question (window_dialog)
    bool disabled = false; // buttonDisabledColor: the glyph of a button with nothing to do (the tab row's arrows with one page, decision 118)
    bool designSize = false; // drawn at the icon font's nearest design size: Productivity's sidebar (decision 211)
    bool operator==(const Icon&) const = default;
};
// Options picked on a wheel that opens over a chip (Button::wheel, decision 213): a short column
// of them in a raised panel, the picked one in a band in its middle, scrolled through.
struct Wheel {
    std::vector<std::string> options; // "15", "20", ... in order
    std::size_t picked = 0;
    std::string unit;                 // "min": beside the picked one in its band
    bool operator==(const Wheel&) const = default;
};

struct Button {
    Glyph glyph = Glyph::Play;
    std::string actionId; // sent back to the provider when clicked
    bool enabled = true;
    std::optional<bool> on; // toggles only (shuffle, repeat): on a soft pill when on, dimmed when off (decision 094)
    std::string label;      // a text button ("Clear all") instead of the glyph; as wide as its text
    bool compact = false;   // smallButtonSize: list rows (a to-do's checkbox), not main controls. Not "small": windows.h #defines it
    // Compact, but lowButtonHeight tall: a whole-row button lower than the rows under it, its glyph
    // still where theirs are ("+ Add task", decision 141).
    bool low = false;
    bool large = false;     // largeButtonSize, a bigger glyph: a card's main controls beside its ▶ (media's skips, decision 107)
    bool revealOnHover = false; // hidden until the pointer is on its row: a list item's delete (decision 020)
    bool revealWithSlot = false; // hidden until the pointer is anywhere on its slot: a window card's drag handle (decision 129)
    bool destructive = false;   // its label in dangerColor: a dialog's "Clear"
    bool editsText = false;     // starts editing the Text whose editAction is this button's actionId (decision 029)
    bool badge = false;         // a dot on it: something new behind it, an update to install (decision 038)
    // A circle buttonSize wide with a short label ("Mo") instead of a glyph,
    // filled when `on` like a Switch: one of a set picked together (Pomodoro's days off, decision 061).
    bool round = false;
    // A label button that's a way into more, not a main control: its label in
    // Caption style and colour, like the text it stands in for (Pomodoro's statistics line, decision 063).
    bool quiet = false;
    // Secondary: a glyph in buttonOffColor that brightens to buttonColor under
    // the pointer: settings, steppers, less-used controls (decision 064).
    bool secondary = false;
    // Its glyph in iconColor, as bright as the icons beside it: a sidebar's
    // toggle among its pages' icons (decision 202); drawn at the icon font's design size, as they are (decision 211).
    bool iconInk = false;
    // Primary: the card's one main action (Pomodoro's ▶ / ⏸), a filled circle
    // primaryButtonSize wide, its glyph in the island's colour (decision 064).
    // Compact too: compactPrimaryButtonSize, in a row of controls (media's ▶, decision 094).
    bool primary = false;
    // A pill (decision 202): its glyph, then its label, on a rounded fill pillButtonHeight tall, in
    // tileColor; `filled`, in buttonColor with its glyph and label in islandColor (the one to press).
    // In a Row::even, as wide as its share: a window question's answers side by side.
    bool pill = false;
    bool filled = false;
    // A chip (decision 213): a pill with a dot in this colour where its glyph is, its label quiet
    // and `value` after it bright ("● Focus 25 min"). A setting shown where it's used.
    std::optional<Color> dot;
    std::string value;
    // A click opens this wheel over it instead of sending its action; an option picked there sends
    // Action{actionId, value = its index}. Not with `filled`.
    std::optional<Wheel> wheel;
    // A pill drawn this many times its size, text and all: grown with its page (decision 209). Host-set.
    float scale = 1;
    // Sizes of its own, from tokens, where a design gives them (decision 206): its circle or
    // square, and its glyph. 0: its kind's (compact, large, primary...).
    float size = 0;
    float glyphSize = 0;
    // Drawn instead of the glyph, resultIconSize square (the glyph stays the
    // fallback): a search result's own icon from Windows (decision 079).
    std::shared_ptr<const ImageData> picture;
    bool operator==(const Button&) const = default;
};

// A one-line text field the host draws and edits (decisions 016, 043).
// Clicking it focuses it; typing goes to IslandState::draft, with a caret and
// a selection. Enter sends the text to the provider as Action{actionId, text};
// a paste of several lines sends them the same way (the provider splits
// them). Stretches across its row.
struct TextInput;
// A field whose box covers what's under it on the island (decision 176): a
// search card's (TextInput::large). That card is little more than its
// field, and the glow along the card's bottom edge showed through the
// field's see-through box, tinting it.
bool solidBacked(const TextInput& input);

struct TextInput {
    std::string actionId;
    std::string placeholder; // shown dim while empty
    // Host-filled from the draft: providers leave these.
    std::string value;
    bool focused = false;
    std::size_t caret = 0, anchor = 0; // byte offsets into `value`; equal: nothing selected
    bool inPlace = false;    // a Text being edited (Text::editAction): drawn like it, so it doesn't jump
    TextStyle style = TextStyle::Body; // ...in its style's size: a window's text is a step up (decisions 112, 120)
    // Before its placeholder while it's empty and not focused: a field that
    // reads as a button ("+ Add task", decision 122). Focused, a plain field.
    std::optional<Glyph> icon;
    // ...or, focused, the row it will add, being written (decision 125): this
    // glyph where a row's checkbox is, smallButtonSize square, its text where
    // a row's text is, in `style`, with no box; a row's height.
    std::optional<Glyph> focusedIcon;
    std::string wrapped;     // ...a wrapping one (Text::wrap): `value` broken into lines, like Text::wrapped
    // Set by the provider: at most this many characters (decision 045). 0: no limit.
    std::size_t maxLength = 0;
    // searchInputHeight tall, its text searchInputFontSize: a search card's field (decision 079).
    bool large = false;
    // A live field (search, decision 079): set, every edit sends this action
    // with the field's whole text, not just Enter (which still sends
    // actionId). Typing, erasing, pasting and cutting all count.
    std::string changeAction;
    // A row being written (decision 132): left (a click elsewhere, Tab,
    // another field) or Esc'd, this is sent with what's in it, blank or not
    // (Esc: blank), instead of keeping it for later; the provider adds it if
    // there's anything and takes the row away. Enter still sends actionId
    // and keeps the keys, for the next one. "": an ordinary field (decision 050).
    std::string leaveAction;
    // Has the keys as it appears, if nothing else has them: a row just opened to be written (decision 132).
    bool autoFocus = false;
    bool operator==(const TextInput&) const = default;
};
inline bool solidBacked(const TextInput& input) { return input.large; }

// A bar stretches across its row. A ring is a square: alone in its row it
// fills the slot's height (like art); next to other items it matches the
// row's height (a ring beside a big timer). Drawn as an arc from the top,
// clockwise (decision 010).
// Both fill from the Timeline on the compositor: no updates while it runs.
enum class ProgressShape { Bar, Ring };
struct Progress {
    Timeline timeline;
    bool seekable = false; // bars only
    ProgressShape shape = ProgressShape::Bar;
    // Bars only: its filled part a wave that ripples along while the timeline
    // plays and lies flat, a plain bar, when it doesn't, straightening into its
    // head; the rest a straight track. Seekable, an upright knob is always at its
    // head, bigger under the pointer (decision 167). Its row is at least the wave's height.
    bool wavy = false;
    // Bars only: a level set by hand, not a place in time (a volume, decision
    // 180). levelBarWidth wide instead of stretching (it sits beside the button that opens
    // it), and its action is sent as it's dragged, not only when it's let go.
    // `timeline`: its level as a position, not playing (levelTimeline).
    bool level = false;
    // What a click or drag on a seekable bar sends, its value the 0..1 fraction. Empty: "seek".
    std::string actionId;
    bool operator==(const Progress&) const = default;
};
// A level 0..1 as a Progress's timeline: a bar filled that far, standing still.
Timeline levelTimeline(float level);
// Elapsed "1:23"; `remaining` "-2:05" (media, right-aligned); `countdown`
// "2:05", time left without the "-", centred (a timer). Digits labels sit in
// a fixed column (timeLabelWidth); larger styles are as wide as their digits.
struct TimeLabel {
    Timeline timeline;
    bool remaining = false;
    bool countdown = false;
    TextStyle style = TextStyle::Digits; // a countdown that is the main thing shown can be Body or Title
    // Digits: as wide as the longest time its timeline can show, not the
    // shared column (timeLabelWidth), so it sits close to the bar beside it
    // (media, decision 107). Larger styles always are.
    bool fitted = false;
    bool operator==(const TimeLabel&) const = default;
};
struct Waveform { bool active = false; bool operator==(const Waveform&) const = default; };              // "now playing" bars; still dots when inactive
// How long a step is drawn (decision 107): a dot, or a pill, so steps that
// last longer read longer (Pomodoro: a focus long, a break a dot).
enum class StepLength { Dot, Short, Long };
// A row of steps: `done` filled, the current one (index `done`) in the
// accent with a faint ring of it, the rest faint. Pomodoro's phases, a
// multi-step task (decisions 010, 107).
struct Steps {
    int count = 0;
    int done = 0;
    std::vector<StepLength> lengths; // per step; past its end (or empty): dots
    // The current one in the accent with its ring. Off: like the ones to come,
    // a timer not running (dormant or paused, decision 122).
    bool lit = true;
    float scale = 1; // grown with its page (the timer's, decision 209): dots, gaps and ring
    bool operator==(const Steps&) const = default;
};

// One line of a song's words, and when in the song it starts.
struct LyricLine {
    Ms at{};
    std::string text; // empty: a break with nothing sung
    bool operator==(const LyricLine&) const = default;
};
// The line being sung (decision 180): the host picks it from the Timeline,
// like a TimeLabel's time, so the provider sends the words once per song.
// One line of text, centred, stretching across its row; each new line falls
// in from above as the last drops out below (Text::drops), lyricLead before
// it's sung, so its first words can be read in time. No lines (still
// being looked up): an empty line, so the row keeps its place.
struct Lyrics {
    Timeline timeline;
    std::shared_ptr<const std::vector<LyricLine>> lines; // by time; shared and immutable, like ImageData
    // A click on the line sends this to the provider (it opens the lyrics' page). Empty: not clickable.
    std::string actionId;
    // Its words slanted (Text::italic): on a card, under the song's name and artist, so it
    // doesn't read as a third line of them. Not in the pill, where it's the only text.
    bool italic = false;
    bool operator==(const Lyrics&) const = default;
};
// The text shown at `now`: the last line begun, or kLyricBreak where nothing is sung (before the first, a break).
std::string lyricAt(const Lyrics& lyrics, Ms now);
// Which of `lines` that is; none before the first (or with no lines).
std::optional<std::size_t> lyricIndexAt(const Lyrics& lyrics, Ms now);
// A note sign: there are words, none right now. Shown big (CardTitle): at a line's size it was a speck.
inline constexpr const char* kLyricBreak = "\u266A";
// When (app time) the shown line next changes; nothing while it doesn't play or after the last line.
std::optional<Ms> nextLyricChange(const Lyrics& lyrics, Ms now);

// A colour sample: a circle of `fill` with a dot of `mark` in it, ringed
// faintly so a pale one still shows on a pale island. A theme in Settings'
// list (its island and accent, decision 030).
struct Swatch {
    Color fill;
    Color mark;
    bool operator==(const Swatch&) const = default;
};

// A short label in a filled pill beside a row's name: "New" on a setting
// not seen yet (decision 048). As wide as its text.
struct Tag {
    std::string text;
    bool operator==(const Tag&) const = default;
};

// An on/off switch (decision 053): a pill-shaped track with a knob that
// slides to the end that's on. Its action is sent on a click; the provider
// flips `on` and republishes.
struct Switch {
    bool on = false;
    std::string actionId;
    bool enabled = true;
    bool operator==(const Switch&) const = default;
};

// A thin line across its row, in the track colour: sets a group apart more
// than a gap does (Pomodoro's records under today, decision 064). Stretches.
struct Divider {
    bool faint = false; // in windowFloatDividerColor: the floating timer's line (decision 206)
    bool operator==(const Divider&) const = default;
};

// A ring filling with its Timeline (in the accent, like a Progress ring),
// the time left big in its middle and a short label under it ("Focus").
// One item, not a ring holding other items: the content model stays flat.
// Its size follows from its digits: as wide as the widest the time can be,
// with the label, inside the circle, dialInset in (decision 065).
struct Dial {
    Timeline timeline;
    std::string label;
    // Large (decision 206): a window's timer, windowDialSize across, its ring windowDialThickness;
    // `heading` over the time in the accent ("Focus"), `label` under it, quiet ("Round 2 of 4").
    bool large = false;
    std::string heading;
    float scale = 1; // a large one grown with its page (decision 209): its size, ring, text and gaps
    std::string shown; // host-filled: the time left at layout, like a TimeLabel's text
    // Sized for this long a time instead of its own (at least "00:00"), so it
    // stays one size from phase to phase: a 5:00 break in a 25:00 focus's ring.
    Ms sizedFor{};
    bool operator==(const Dial&) const = default;
};

// A key combination drawn as key caps (decision 092): "Ctrl+Shift+Tab" as
// three caps, words between them ("or", "to", "Double") as plain text.
// As wide as its caps (core/keycaps.h splits it); keyCapHeight tall.
struct Keys {
    std::string text;
    bool operator==(const Keys&) const = default;
};

// One of a few options, picked in place (decision 093): a pill-shaped track
// with the options side by side, the picked one on a filled pill. Each
// option is as wide as the widest. A click on option i sends
// `actionId` + i ("tabrow.pick:1"); the provider moves `picked` and republishes.
struct Segments {
    std::vector<std::string> options;
    std::size_t picked = 0;
    std::string actionId; // a prefix: the option's index is appended
    bool enabled = true;
    bool wide = false; // in a Row::even, as wide as its share: a window question's format (decision 202)
    bool operator==(const Segments&) const = default;
};

// The host's, never a provider's: a group's background behind one of its
// rows (Row::grouped, decision 090), tileColor. Rounded only at the
// group's ends, so its rows' pieces join into one shape.
struct GroupFill {
    bool roundTop = true;
    bool roundBottom = true;
    // No fill, a dashed outline in trackColor: a card that offers to make one
    // ("New group"), quieter than the cards it adds to (decision 122).
    bool dashed = false;
    // No fill, a soft solid outline in trackColor: where a card or task being
    // dragged in a window lands if let go now (decision 134).
    bool outline = false;
    // It appears by growing from its start, a square of its height, to its full width, and goes
    // back the same way: a button opening into the control beside it (Row::leadingOpen, decision 180).
    bool unrolls = false;
    bool operator==(const GroupFill&) const = default;
};

using Item = std::variant<Text, Image, Icon, Button, Progress, TimeLabel, Waveform, Steps, TextInput, Swatch, Tag, Switch, Divider, Dial,
                          GroupFill, Keys, Segments, Lyrics>;

enum class Align { Start, Center, End };

// How wide a row lays out (decision 014): the slot, or exactly the span of
// the row above's / below's content, centred with it (a bar as wide as the
// countdown above it, or the dots below it). The host works out the width.
enum class RowSpan { Slot, MatchAbove, MatchBelow };

// How the Expanded card arranges its slots (decision 014). Providers pick a
// preset; the host owns the geometry.
//  Standard: art square left, title centre, corner button, bottom rows (media).
//  Centred:  only `expandedCenter`, full width, rows stacked and centred: a
//            control panel or a timer, nothing to put in an art square.
//  List:     like Centred, with wider sides (listCardInset): a page of
//            settings, rows edge to edge (decision 030).
//  Search:   like List, but searchCardWidth wide with rows across all of it,
//            and only as tall as its rows: the field alone until there are
//            results (decision 079).
enum class CardLayout { Standard, Centred, List, Search };

// One entry of a row's menu (decision 086). The provider says what's in it;
// the host opens it (a right-click, Right, the row's ›), places it, draws it
// and moves through it with the keys. Chosen, `actionId` goes to the row's
// provider like a button's.
struct MenuItem {
    std::string label;
    std::string actionId;
    // Its shortcut, shown at its right: it works on the lit row with the menu
    // closed too (search: Ctrl+Shift+E reveals the lit result).
    std::optional<Chord> chord;
    bool bold = false;        // the row's own action (Enter's): first, in bold
    bool destructive = false; // reads as dangerous (red)
    bool enabled = true;      // dim, skipped by the keys, a click does nothing
    int group = 0;            // items of one group sit together; a thin line between groups
    bool operator==(const MenuItem&) const = default;
};

// The host's name for a row's › (decision 086): the Button it ends a row with
// a menu in. A click opens that row's menu beside it. Never a provider's action.
inline constexpr const char* kMenuOpen = "menu.open";

// A horizontal row of items. Text and Progress stretch; everything else has a fixed size.
struct Row {
    std::vector<Item> items;
    Align align = Align::Start;
    bool loose = false; // wider gaps between items (controls: easier to hit, harder to mis-hit)
    float gap = 0;      // its items this far apart instead (a grown timer's controls, decision 209); 0: as above
    // Fixed-size items (or texts, as wide as they are) pinned to the row's
    // start / end edge, e.g. shuffle and repeat around centred media controls. `items` still centre across the
    // full width. Keys number items, then trailing, then leading.
    std::vector<Item> leading;
    std::vector<Item> trailing;
    RowSpan span = RowSpan::Slot;
    // The row's button takes clicks anywhere on the row, not just on itself:
    // a row of Settings. (A to-do's text edits it instead, decision 043.)
    bool clickAnywhere = false;
    // A list (decision 029): rows with the same `list`, back to back, scroll
    // together in a window listVisibleRows rows tall; the host scrolls it
    // with the wheel, smoothly. Host::reveal keeps a row in view.
    std::string list;
    // The list's window in rows, read from its first row; 0: listVisibleRows.
    // A list that is the whole card (Settings' root page) sizes it to the card.
    // Negative: the window fills what's left of the slot under the rows above
    // it (the list must be the slot's last): a page of settings in a card
    // whose height is set by another view (Content::sizedLike, decision 070).
    float visibleRows = 0;
    // Drag to reorder (decision 029): pressed and dragged, the row moves among
    // the list's rows of the same `sortGroup`; dropped in a new place, its
    // provider gets this action with Action::value = the row's new index in the list.
    std::string moveAction;
    int sortGroup = 0;
    // Names the row in element keys instead of its index ("<slot>/<id>/<item>"),
    // so its visuals follow it when the list reorders. No '/'.
    std::string id;
    // A list item (a to-do): listItemPadding above and below, so items stand
    // apart, its content inset by listItemInset, and a faint background across
    // the whole row under the pointer. Its first and last items' click areas
    // reach the row's edges (a to-do's checkbox: easy to hit, decision 043).
    bool listItem = false;
    // Starts a group (a Heading under other rows): sectionGap of space above
    // it, so groups stand apart (decision 037).
    bool section = false;
    // Its content inset like a list item's, without being one (no padding,
    // nothing lit): a heading over list items lines up with their text.
    bool inset = false;
    // Its texts as wide as they are, not stretched, so the row is centred as
    // one line (with Align::Center): a few short statistics (decision 061).
    // Too wide for the slot: laid out as usual.
    bool hug = false;
    // Its `leading` and `trailing` sit right beside its centred items, the
    // row's gap away, instead of at its edges: a window card's name with
    // what's at its end (decision 123). The items stay centred.
    bool edgesBeside = false;
    // Columns: its items share the row's width equally, each centred in its
    // share. Rows of the same count line up: a table, value rows over caption
    // rows (Pomodoro's statistics, decision 064).
    bool even = false;
    // Starts one of a card's groups (the timer, its progress, its controls):
    // groupGap of space above it, more than between rows (decision 066).
    // A list's first row: the gap is above the list's window, outside its
    // scrolling and its rows' lit backgrounds (search's results, decision 079).
    bool apart = false;
    // At most narrowRowWidth wide, centred: short columns kept together in the
    // middle while the rows around it (a page's title, its back arrow at the
    // card's edge) keep the card's width (Pomodoro's statistics, decision 070).
    bool narrow = false;
    // One of a group's rows (decision 090): rows back to back with this sit
    // on one background (tileColor, groupRadius), like Windows' own Settings,
    // each groupItemPadding above and below, its content inset like a list
    // item's. A row set apart (section, apart) starts a new group.
    // core/groups.h builds them.
    bool grouped = false;
    // Its `leading` items sit on one pill (the host's GroupFill, tileColor), which grows out of the
    // first of them as it appears and back into it as it goes: a button opened into the control
    // beside it (media's speaker and its volume bar, decision 180). The row lays out as without it.
    bool leadingOpen = false;
    // Its context menu (decision 086): every row may have its own. The host
    // ends the row in a › that opens it, beside the row.
    std::vector<MenuItem> menu;
    bool operator==(const Row&) const = default;
};

Row row(std::initializer_list<Item> items, Align align = Align::Start);

// A slot is a vertical stack of rows, centred vertically in the slot's frame.
using Slot = std::vector<Row>;

// What a cover asks the island to look like (decisions 051, 054): its main
// colour, a second one when the cover clearly has two (the island is then a
// gradient between them), and how vivid it is (0 muted .. 1 vivid), which
// sets how strongly the island takes them on.
struct CoverTint {
    Color main;
    std::optional<Color> second;
    float vividness = 0.5f;
    bool operator==(const CoverTint&) const = default;
};

// One activity's content for every presentation (PS §5.1). Empty slots are fine.
struct Content {
    std::string label; // accessible name, also used in logs and tests
    std::optional<Color> accent; // none: white (decision 010)
    // The island takes on this colour's palette while this is the best-ranked
    // activity asking (media playing: its cover's colour, decision 051).
    std::optional<CoverTint> tint;
    // No tint yet, but one is coming (playing, its cover not read yet): the
    // colour shown stays a moment instead of flashing the theme (decision 058).
    bool tintComing = false;
    CardLayout card = CardLayout::Standard;
    // Something new needs a look (a setting not seen yet, decision 038): a dot on
    // its icon or its button in the page row, so the way to it is marked.
    bool badge = false;
    // ...in the theme's accent (liveColor), not red: something to act on, an
    // update waiting in Settings (decision 152).
    bool badgeAccent = false;
    // Its card stays open when a click lands between its controls: a page of
    // settings, where a near miss shouldn't close it. Esc, a click outside
    // the island or the idle timeout still do (decision 030).
    bool keepOpen = false;
    // ...and doesn't close when left alone either (expandedIdleTimeout): a
    // timer kept in view while working (Pomodoro, decision 062), the player
    // while listening (media, decision 177).
    bool noIdleTimeout = false;
    // A card that is its field (search, decision 079): the TextInput with this
    // actionId has the keys whenever the card is shown, with no click first,
    // and Esc closes the card instead of first stopping the typing. Empty: a
    // field is clicked into, as usual (decision 016).
    std::string fieldFirst;
    // Shown, it has no tab row over it: a card you come to for one thing and
    // leave (search, decision 079); Esc or a click outside leaves it. Its pin
    // goes with the row. Content, not a Host call: whether there's a row is worked
    // out from what's shown on every layout, so it can't be left on.
    bool hidesTabs = false;
    // Its card has no top band that closes it (decision 108): the island
    // showing it hangs from a window, whose edge is no band to click (decision 181).
    bool noTopBand = false;
    // A card on one of its own pages (Settings' Theme page): the action Esc
    // sends, as a click on its back arrow would. Empty: Esc closes,
    // as anywhere else (decision 033).
    std::string backAction;
    // A page within the card (its statistics, its settings): the card keeps
    // the height these rows, its main view, give it, and the page lays out in
    // that height, centred, instead of setting its own (decision 070). Empty: not a page.
    Slot sizedLike;
    // ...and the page starts at the top instead of centred: a page that
    // scrolls (a fill list, Row::visibleRows < 0) rather than one that fits.
    bool pageAtTop = false;
    // Its card is wideCardWidth wide, not every card's expandedSize (decision
    // 085): room for what it shows side by side (the timer). Its pages too.
    bool wideCard = false;
    // Its pill (Compact, and Split's) is widePillWidth wide, not compactSize: room between
    // its ends for a line to read, not a name to glance at (media's line being sung, decision 180).
    bool widePill = false;
    // A Standard card's cover is smallCoverSize, not expandedArtSize: room
    // under it for one more row in the same height (media with the line being
    // sung, decision 180). Coming or going, the cover resizes and the rest glides.
    bool smallCover = false;
    Slot compactLeading;
    Slot compactCenter;  // between the two compact squares, e.g. a swimming title
    Slot compactTrailing;
    Slot minimal;
    Slot alertLeading;
    Slot alertCenter;
    Slot expandedLeading;
    Slot expandedCenter;
    // A stacked card's top corners (Centred, List): one row whose `leading` sits at the card's
    // left corner and `trailing` at its right, over the card's rows, which start at its top
    // under them. For a page that is all one thing to read, with a way back (a page of lyrics:
    // its back and sync buttons, decision 180). Only those two take clicks there, not the strip between.
    // A list under them fades out round each (InList::holes).
    Slot overTop;
    Slot expandedTrailing; // a button-sized square in the top-right corner; the centre narrows only when it's used
    Slot expandedBottom;
    bool operator==(const Content&) const = default;
};

// "1:23", or "1:02:03" past an hour.
std::string formatDuration(Ms duration);

// Time of day: "14:05", or "2:05" on a 12-hour clock (no AM/PM: a glance, decision 009).
std::string formatClock(Ms timeOfDay, bool hour24);

// Any expanded slot filled: there's a card to open (a toggle's panel has none).
bool hasCard(const Content& content);

} // namespace cup
