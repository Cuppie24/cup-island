#pragma once
// A chip (decision 213): a pill showing a setting where it's used, "● Focus 25 min": a dot in its
// colour, its name quiet, its value bright. Core lays its parts out; the platform paints them
// there, so a click and the drawing agree. Pure.

#include "core/content.h"
#include "core/layout.h"

namespace cup {

bool isChip(const Button& button); // a pill with a dot or a value

// Its parts, in its own coordinates (its height is pillButtonHeight × scale).
struct ChipParts {
    float width = 0;
    float dotX = 0, dot = 0; // the dot's left and diameter; 0: none
    float labelX = 0, labelWidth = 0;
    float valueX = 0, valueWidth = 0; // as wide as its widest option: it doesn't change size as it's picked
    Text label, value;                // in their styles, grown by the chip's scale
};
ChipParts chipParts(const Button& button, const MeasureText& measure);

// What a chip with a wheel shows for option `i`: "25 min".
std::string chipValueOf(const Wheel& wheel, std::size_t i);

} // namespace cup
