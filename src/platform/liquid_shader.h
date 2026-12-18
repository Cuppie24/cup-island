#pragma once
// Liquid glass's shader (decision 165), compiled when it's first turned on.
// One pass over the island's pixels: for each, how deep inside the nearest
// shape it is, and from that where in the desktop's picture to look. Its
// numbers were tuned on a copy of it run in a browser (decision 165).

namespace cup::platform {

// Mirrors the shader's Params, register for register.
struct LiquidParams {
    float screen[4];   // the picture's size (the render layer's: it's the layer's part of the desktop)
    float shape[2][4]; // each shape's x, y, width, height (render-layer pixels); no width: none
    float radius[4];   // each shape's corner radius
    float lens[4];     // unused, rim, bend (pixels); dim
    float light[4];    // saturation, the lip's light
    float ears[4];     // each shape's flared top corners: its left one's size, its right one's (0: none)
    float tops[4];     // each shape's real top (its frame's is carried past the screen edge)
    float blur[4];     // a blur pass: one tap's step (in the source's 0..1), the Gaussian's sigma (taps), the source's mip level
    float quarter[4];  // a blur pass: its target's size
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
};

// One triangle over the whole target; the scissor keeps it to the island.
float4 vs(uint id : SV_VertexID) : SV_Position
{
    float2 corner = float2((id << 1) & 2, id & 2);
    return float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);
}

// Clamp the sharp taps to the capture. At the screen edge reflect the
// scene back into the lip, instead of stretching the outer pixel into a line.
float2 scene(float2 pointPx)
{
    float2 edge = clamp(pointPx, blur.xy, blur.zw);
    return clamp(2 * edge - pointPx, blur.xy, blur.zw) / screen.xy;
}

float4 ps(float4 at : SV_Position) : SV_Target
{
    // Only the open card refracts. Its rounded rectangle gives both depth
    // and the analytic normal, no neighbouring distance queries. Composition
    // clips the exact silhouette, including the two flared ears.
    float2 p = at.xy;
    float2 halfBox = shape[0].zw * 0.5;
    float2 local = p - shape[0].xy - halfBox;
    float2 q = abs(local) - halfBox + radius.x;
    float2 corner = max(q, 0);
    float len = length(corner);
    float depth = radius.x - len - min(max(q.x, q.y), 0);
    float flare = max(ears.x, ears.y);
    float share = flare > 0 ? smoothstep(0, max(0.001, 3 * flare), p.y - tops.x) : 1;
    float t = saturate(1 - max(depth, 0) / max(lens.y, 0.001));
    float bend = t * t * share;
    float3 c = desktop.SampleLevel(clamped, p / screen.xy, 0).rgb;
    [branch] if (bend > 0 && lens.y > 0) {
        float2 axis = q.x > q.y ? float2(1, 0) : float2(0, 1);
        float2 n = sign(local) * (len > 0 ? corner / max(len, 0.001) : axis);
        float2 offset = n * lens.z * bend;
        float2 split = offset * light.z;
        float2 ray = p + offset;
        float3 sharp;
        sharp.r = detail.SampleLevel(clamped, scene(ray + split), 0).r;
        sharp.g = detail.SampleLevel(clamped, scene(ray), 0).g;
        sharp.b = detail.SampleLevel(clamped, scene(ray - split), 0).b;
        c = lerp(c, sharp, smoothstep(0, 0.58, t) * share);
    }
    float grey = dot(c, float3(0.2126, 0.7152, 0.0722));
    // Transmit more of the original scene at the edge. No additive white.
    return float4(saturate(lerp(grey.xxx, c, light.x) * (lens.w + light.y * bend)), 1);
}

float4 blurps(float4 at : SV_Position) : SV_Target
{
    float2 uv = at.xy / quarter.xy;
    float2 d = blur.xy;
    float2 e = float2(d.x, -d.y);
    return 0.25 * (desktop.SampleLevel(clamped, uv + d, 0) + desktop.SampleLevel(clamped, uv - d, 0)
                 + desktop.SampleLevel(clamped, uv + e, 0) + desktop.SampleLevel(clamped, uv - e, 0));
}
)hlsl";

} // namespace cup::platform
