#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {
Tokens g_tokens;
}

const Tokens& tokens() { return g_tokens; }
void setTokens(const Tokens& tokens) { g_tokens = tokens; }

std::optional<Bezier> recolorCurve(const Tokens& t, Ms duration)
{
    if (duration < std::min({ t.recolorFast, t.recolorMedium, t.recolorSlow })) return std::nullopt;
    return t.recolorEase;
}

Ms recolorDuration(const Tokens& t)
{
    if (t.recolorFor) return *t.recolorFor; // with the morph (decision 193)
    switch (t.fadeSpeed) {
    case FadeSpeed::Fast: return t.recolorFast;
    case FadeSpeed::Slow: return t.recolorSlow;
    case FadeSpeed::Medium: break;
    }
    return t.recolorMedium;
}

float glassShare(const Tokens& t, bool evenBlur)
{
    if (!t.glass) return 1.0f;
    float share = t.glassTransparency == Transparency::Low    ? (evenBlur ? t.glassDenseOpacity : t.glassDensePlainOpacity)
                  : t.glassTransparency == Transparency::High ? (evenBlur ? t.glassClearOpacity : t.glassClearPlainOpacity)
                                                              : (evenBlur ? t.glassOpacity : t.glassPlainOpacity);
    return std::clamp(share, 0.0f, 1.0f);
}

float liquidShine(const Tokens& t, bool surface)
{
    if (!t.glass) return 0.0f; // either glass (decision 175)
    return std::clamp(surface ? t.glassLiquidSurfaceShineOpacity : t.glassLiquidShineOpacity, 0.0f, 1.0f);
}

Color glassRimAt(const Tokens& t, bool liquid)
{
    Color c = t.glassRimColor;
    if (liquid) c.a = static_cast<std::uint8_t>(std::lround(255 * std::clamp(t.glassLiquidHighlightOpacity, 0.0f, 1.0f)));
    return c;
}

Color glassLuminosityAt(const Tokens& t)
{
    float share = t.glassTransparency == Transparency::Low    ? t.glassDenseLuminosity
                  : t.glassTransparency == Transparency::High ? t.glassClearLuminosity
                                                              : t.glassLuminosity;
    Color c = t.glassLuminosityColor;
    c.a = static_cast<std::uint8_t>(std::lround(c.a * std::clamp(share, 0.0f, 1.0f)));
    return c;
}

Color islandFill(const Tokens& t, Color color, bool evenBlur)
{
    color.a = static_cast<std::uint8_t>(std::lround(color.a * glassShare(t, evenBlur)));
    return color;
}

float glowFade(const Tokens& t, float up)
{
    return glowFade(t.glassGlowCurve, up);
}

float glowFade(float curve, float up)
{
    return std::pow(1.0f - std::clamp(up, 0.0f, 1.0f), std::max(curve, 0.0f));
}

GlowLook glowLook(const Tokens& t, bool card)
{
    // No card colour set (a test's tokens, a cover gone): the pill's, everywhere.
    if (!card || t.islandCardGlowColor.a == 0) return { t.islandGlowColor, t.glassGlowHeight, t.glassGlowCurve };
    return { t.islandCardGlowColor, t.glassCardGlowHeight, t.glassCardGlowCurve, t.islandGlowEdgeColor };
}

GlowLook glowTowards(const GlowLook& next, const GlowLook& shown)
{
    if (next.color.a != 0 || shown.color.a == 0) return next;
    GlowLook out = shown;
    out.color.a = 0;
    out.edge = next.edge; // the edge line goes back to the rim's own, as before
    return out;
}

ArtShadow artShadow(const Tokens& t)
{
    if (t.artGlowColor.a == 0) return { t.artShadowColor, t.artShadowBlur, t.artShadowOffset };
    return { t.artGlowColor, t.artGlowBlur, {} };
}

bool pale(Color c)
{
    return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b > 127.5f;
}

Tokens withGlass(Tokens t, bool picked)
{
    t.glass = picked && !pale(t.islandColor);
    return t;
}

} // namespace cup
