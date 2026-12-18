#pragma once
// Liquid glass's shader (decision 165), compiled when it's first turned on.
// One pass over the island's pixels: for each, how deep inside the nearest
// shape it is, and from that where in the desktop's picture to look. Its
// numbers were tuned on a copy of it run in a browser (decision 165).

#include "core/liquid_profile.h"

#define CUP_HLSL_EXPAND(...) #__VA_ARGS__
#define CUP_HLSL(...) CUP_HLSL_EXPAND(__VA_ARGS__)
namespace cup::platform {

// Mirrors the shader's Params, register for register.
struct LiquidParams {
    float screen[4];   // the picture's size (the render layer's: it's the layer's part of the desktop)
    float shape[2][4]; // each shape's x, y, width, height (render-layer pixels); no width: none
    float radius[4];   // each shape's corner radius
    float lens[4];     // unused, rim, bend (pixels); dim
    float light[4];    // saturation, transmission at the lip, dispersion
    float ears[4];     // each shape's flared top corners: its left one's size, its right one's (0: none)
    float tops[4];     // each shape's real top (its frame's is carried past the screen edge)
    float blur[4];     // blur tap step (UV), then the sampled crop bounds (pixels)
    float quarter[4];  // target size, blur flag and centre weight
    float weights[4], offsets[4];
};

inline constexpr char kLiquidShader[] = R"hlsl(
Texture2D desktop : register(t0);
Texture2D detail : register(t1);

SamplerState clamped : register(s0);
cbuffer Params : register(b0) {
    float4 screen;
    float4 shape[2];
    float4 radius;
    float4 lens;
    float4 light;
    float4 ears;
    float4 tops;
    float4 blur;
    float4 quarter;
    float4 weights, offsets;
};

// One triangle over the whole target; the scissor keeps it to the island.
float4 vs(uint id : SV_VertexID) : SV_Position
{
    float2 corner = float2((id << 1) & 2, id & 2);
    return float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);
}

// Clamp the filtered taps to the capture. At the screen edge reflect the
// scene back into the lip, instead of stretching the outer pixel into a line.
float2 scene(float2 pointPx)
{
    float2 edge = clamp(pointPx, blur.xy, blur.zw);
    return clamp(2 * edge - pointPx, blur.xy, blur.zw) / screen.xy;
}

)hlsl" CUP_HLSL(CUP_LIQUID_PROFILE) R"hlsl(

float4 ps(float4 at : SV_Position) : SV_Target
{
    float2 p = at.xy, local = p - shape[0].xy;
    float ear = local.x < shape[0].z * .5 ? ears.x : ears.y;
    LiquidEdge edge = liquidEdge(local.x, local.y, shape[0].z, shape[0].w,
                                 radius.x, p.y - tops.x, ear);
    float slope = liquidSlope(edge.depth, lens.y);
    float2 offset = float2(edge.nx, edge.ny) * lens.z * slope;
    float2 ray = p + offset;
    float2 uv = scene(ray);
    float3 c = desktop.SampleLevel(clamped, uv, 0).rgb;
    // A clear curved rim around a diffuse core. Even at the lip each
    // sample is a filtered 4x4 block, never full-resolution desktop text.
    [branch] if (slope > 0) {
        float3 rim = detail.SampleLevel(clamped, uv, 0).rgb;
        if (light.z > 0) {
            float2 split = offset * light.z;
            rim.r = detail.SampleLevel(clamped, scene(ray + split), 0).r;
            rim.b = detail.SampleLevel(clamped, scene(ray - split), 0).b;
        }
        c = lerp(c, rim, liquidClarity(slope));
    }
    float grey = dot(c, float3(0.2126, 0.7152, 0.0722));
    float3 tint = saturate(lerp(grey.xxx, c, light.x));
    float transmit = liquidTransmit(grey, lens.w);
    float highlight = liquidHighlight(grey * transmit, light.y);
    return float4(tint * transmit + highlight * liquidSpecular(edge), 1);
}

float4 tap(float2 uv) {
    return desktop.SampleLevel(clamped, clamp(uv, screen.xy, screen.zw), 0);
}

float4 blurps(float4 at : SV_Position) : SV_Target
{
    float2 uv = at.xy / quarter.xy;
    float2 d = blur.xy;
    if (quarter.z > 0) {
        float4 sum = quarter.w * tap(uv);
        [unroll] for (int i = 0; i < 4; ++i) {
            [branch] if (weights[i] > 0) {
                float2 delta = d * offsets[i];
                sum += weights[i] * (tap(uv+delta) + tap(uv-delta));
            }
        }
        return sum;
    }
    float2 e = float2(d.x, -d.y);
    return 0.25 * (tap(uv+d) + tap(uv-d) + tap(uv+e) + tap(uv-e));
}
)hlsl";
#undef CUP_HLSL
#undef CUP_HLSL_EXPAND

} // namespace cup::platform
