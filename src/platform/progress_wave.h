#pragma once
// A wavy progress bar's wave (Progress::wavy, decision 167): a sine line over
// the bar's filled part, a path, so it's a shape like the bar's own.
//
// Three things move it, each on the compositor (TR §5):
// - Its head. The line hangs from its head (the path's x = 0), and its
//   shape's offset is the fill's live end: playback and a drag move it.
// - Its ripples. The path itself changes, from one phase of the wave to the
//   next (a path animation), and the swing of every phase shrinks to nothing
//   at the head, so the line straightens into it wherever the head is.
// - Which phase shows. Not the animation's own time: its progress is an
//   expression of a clock that loops once a ripple and of the head's place,
//   so the ripples stay on the bar and run along it at their own speed while
//   the head, played or dragged, goes through them (decision 202). Only where
//   the knob moves close to their speed, and they'd stand still against it,
//   do they take some of its travel, to run past it after all (wavePull).
// Rising is the first stretch of the same animation: the swing grows while
// the ripples already run at their speed, so nothing starts or stops with a
// jerk. Lying down is a path animation of its own, from the line as it is
// then, running on as its swing dies away, to flat. Its start shows through
// a round-ended window.

#include "platform/win.h"

#include <chrono>
#include <d2d1_1.h>
#include <optional>
#include <vector>

namespace cup::platform {

struct WaveParts {
    wuc::ShapeVisual visual{ nullptr };        // over the bar, the frame's size; null: no wave (it couldn't be made)
    wuc::CompositionSpriteShape line{ nullptr };
    wuc::CompositionPathGeometry geometry{ nullptr };
    wuc::CompositionRoundedRectangleGeometry fill{ nullptr }; // the bar's filled part: its width is the head
    std::vector<wuc::CompositionPath> phases;  // the line at each step of one ripple
    std::vector<wuc::CompositionPath> rising;  // ...and at each step of rising: its swing growing as it already runs
    wuc::CompositionPath flat{ nullptr };      // ...and lying flat
    // Rise 0..1: how far it has risen. Clock 0..1, looping: how far into a ripple. Pull: how much of
    // the head's travel the phase takes (wavePull, -1: none, the ripples stay on the bar). Shift: what
    // keeps the phase where it was when Pull changes or a drag moves the head (decision 202).
    wuc::CompositionPropertySet state{ nullptr };
    ID2D1Factory* factory = nullptr;           // makes the one path lying down starts from
    Vec2 frame;
    std::optional<bool> rippling;              // what it was last told: a tick of the clock doesn't restart it
    // What the compositor is showing can't be read back (decision 001): kept here to work out
    // the line as it is when it's told to lie down.
    std::chrono::steady_clock::time_point roseAt{};
    Ms rise{};          // how long that rise takes; the clock starts when it ends
    bool runs = false;  // the clock runs (not with reduced motion)
    float pull = -1;
    float shift = 0;
};

// Where the head is now (px from the bar's start) and how fast playback moves it (px a second).
struct WaveHead {
    float at = 0;
    float speed = 0;
};
// A bar `width` wide playing `timeline`: its head where the pointer holds it (`held`) or playback has it.
WaveHead waveHead(const Timeline& timeline, float width, std::optional<float> held, Ms now);

// `frame`: the bar's, the wave's line through its middle. `accent`: the
// bar's brush, so a recolour fades both. `fill`: the bar's filled part,
// whose live end is the wave's head. Flat and still until ripple().
WaveParts createWave(wuc::Compositor const& c, ID2D1Factory* factory, Vec2 frame, wuc::CompositionColorBrush const& accent,
                     wuc::CompositionRoundedRectangleGeometry const& fill);
// Playing: it rises and its ripples run along the bar; not: it straightens into a flat line and
// stops. `atOnce`: with no rising or lying down, as it's made. Called again as it plays, it only
// takes the head's speed, if that changed (a new rate, another width).
void ripple(wuc::Compositor const& c, WaveParts& wave, bool playing, bool atOnce, WaveHead head);
// The head was moved `moved` by the pointer (a drag, a click on the bar, let go of), not by
// playback: on the bar the ripples stay where they are (decision 202).
void dragWave(WaveParts& wave, float moved);

} // namespace cup::platform
