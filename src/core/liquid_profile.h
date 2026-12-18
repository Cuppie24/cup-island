#pragma once

#include <algorithm>
#include <cmath>

// Shared by the pixel shader and the native Settings preview. Only scalar
// arithmetic here so the same definition compiles as both C++ and HLSL.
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
float liquidSpecular(LiquidEdge edge) { \
    float l = edge.nx * 0.62f + edge.ny * 0.7846f; \
    float d = max(0.0f, 1.0f - edge.depth / 1.5f); \
    return l*l*l*l*d; \
} \
float liquidTransmit(float luminance, float dim) { \
    return dim / (1.0f + max(0.0f, luminance - 0.40f) * 1.65f); \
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
} // namespace profile
} // namespace cup
