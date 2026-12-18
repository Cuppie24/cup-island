#pragma once
#include "core/tokens.h"
#include <algorithm>

namespace cup {
inline constexpr Bezier kWaveBreath{{.45f, 0}, {.55f, 1}};
inline float waveformPeak(std::size_t i, float height, float width)
{
    constexpr float peaks[] = {.6f, 1.f, .78f};
    return std::max(width, height * peaks[i % 3]);
}
inline Ms waveformPeriod(std::size_t i, const Tokens& t)
{
    return std::max(Ms{1}, t.waveformPeriod + t.waveformPeriod * static_cast<Ms::rep>(i) / 6);
}
} // namespace cup
