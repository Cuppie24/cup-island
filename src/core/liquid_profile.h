#pragma once

#include <algorithm>
#include <cmath>

// Shared by the pixel shader and the native Settings preview. Only scalar
// arithmetic here so the same definition compiles as both C++ and HLSL.
// Let darker colours through, compress bright backgrounds and use only
// the remaining brightness below the readability limit for reflections.
#define CUP_LIQUID_PROFILE \
struct LiquidEdge { float depth, nx, ny; }; \
LiquidEdge liquidEdge(float x, float y, float w, float h, float r, float topY, float ear) { \
    LiquidEdge edge; \
    float side = x < w * 0.5f ? -1.0f : 1.0f; \
    float inset = min(x, w - x); \
    if (ear > 0 && topY < ear) { \
        float dx = inset + ear, dy = topY - ear; \
        float d = sqrt(dx * dx + dy * dy); \
        edge.depth = d - ear; \
        edge.nx = side * dx / max(0.001f, d); \
        edge.ny = -dy / max(0.001f, d); \
    } else { \
        float a = r - inset, b = r - min(y, h - y); \
        float u = max(a, 0.0f), v = max(b, 0.0f); \
        float len = sqrt(u*u + v*v); \
        edge.depth = r - len - min(max(a, b), 0.0f); \
        edge.nx = side * (len > 0 ? u / len : (a > b ? 1.0f : 0.0f)); \
        edge.ny = (y < h * 0.5f ? -1.0f : 1.0f) * (len > 0 ? v / len : (b >= a ? 1.0f : 0.0f)); \
    } \
    return edge; \
} \
float liquidSlope(float depth, float rim) { \
    float t = min(1.0f, max(0.0f, 1.0f - depth / max(0.001f, rim))); \
    return t*t*(2.0f-t); \
} \
float liquidClarity(float slope) { \
    return 0.92f * slope * (2.0f - slope); \
} \
float liquidSpecular(LiquidEdge edge) { \
    float l = edge.nx * 0.62f + edge.ny * 0.7846f; \
    float d = min(1.0f, max(0.0f, 1.0f - edge.depth / 1.5f)); \
    return l*l*l*l*d; \
} \
float liquidTransmit(float luminance, float dim) { \
    return dim / (1.0f + max(0.0f, luminance - 0.375f) * 2.4f); \
} \
float liquidHighlight(float transmitted, float opacity) { \
    return min(opacity, max(0.0f, 0.345f - transmitted)); \
}
namespace cup {
namespace profile {
using std::min;
using std::max;
using std::sqrt;
// Class members are implicitly inline.
struct Lens {
    CUP_LIQUID_PROFILE
};
// A separable Gaussian at quarter resolution. Pair adjacent taps and
// sample at their weighted centre so linear filtering covers every texel,
// even at fractional display scales. Two pairs per side at 100% DPI.
struct BlurKernel {
    float centre = 0;
    float weights[4]{}, offsets[4]{};
};
inline BlurKernel blurKernel(float pixels)
{
    float sigma = std::clamp(pixels, 2.f, 16.f) / 4;
    int pairs = sigma <= 1.75f ? 2 : sigma <= 2.6f ? 3 : 4;
    auto weight = [sigma](float x) { return std::exp(-.5f*x*x/(sigma*sigma)); };
    BlurKernel k;
    float total = 1;
    for (int i=0; i<pairs; ++i) {
        float x = 2.f*i+1;
        float a=weight(x), b=weight(x+1);
        k.weights[i] = a+b;
        k.offsets[i] = x+b/(a+b);
        total += 2*(a+b);
    }
    k.centre = 1/total;
    for (auto& w : k.weights) w /= total;
    return k;
}
} // namespace profile
} // namespace cup
