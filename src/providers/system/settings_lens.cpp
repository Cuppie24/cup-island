#include "providers/system/settings_lens.h"
#include "core/liquid_profile.h"
#include <algorithm>
#include <cmath>

namespace cup::settings {
namespace {
struct Bgr {
    float b, g, r;
};

// Match the shader's mirrored crop and linear texture sampling.
Bgr sample(const ImageData& src, float x, float y, int w, int h)
{
    auto coord = [](float point, int size, int count) {
        float edge = std::clamp(point, .5f, size - .5f);
        return std::clamp((2 * edge - point) * count / size - .5f, 0.f, float(count - 1));
    };
    float u = coord(x, w, src.width), v = coord(y, h, src.height);
    int a = int(u), b = int(v);
    const auto* first = src.bgra.data() + 4 * (b * src.width + a);
    const auto* second = b + 1 < src.height ? first + 4 * src.width : first;
    int next = a + 1 < src.width ? 4 : 0;
    auto channel = [&](int c) {
        float top = first[c] + (first[c + next] - first[c]) * (u - a);
        float bottom = second[c] + (second[c + next] - second[c]) * (u - a);
        return (top + (bottom - top) * (v - b)) / 255;
    };
    return {channel(0), channel(1), channel(2)};
}

void shade(uint8_t* out, Bgr rgb, float spec, const Tokens& t)
{
    float lum = rgb.b * .0722f + rgb.g * .7152f + rgb.r * .2126f;
    profile::Lens lens;
    float transmit = lens.liquidTransmit(lum, t.glassLiquidDim);
    float highlight = lens.liquidHighlight(lum * transmit, t.glassLiquidLipOpacity);
    auto channel = [&](float c) {
        float col = std::clamp(lum + (c - lum) * t.glassLiquidSaturation, 0.f, 1.f);
        return uint8_t(255 * std::clamp(col * transmit + highlight * spec, 0.f, 1.f));
    };
    out[0] = channel(rgb.b);
    out[1] = channel(rgb.g);
    out[2] = channel(rgb.r);
}
} // namespace

void PreviewLens::prepare(const ImageData& src, int w, int h)
{
    const int nx = (w + 3) / 4, ny = (h + 3) / 4;
    auto& low = frosted_;
    low = {nx, ny};
    low.bgra.resize(nx * ny * 4, 255);
    float scale = std::min(float(src.width) / nx, float(src.height) / ny);
    for (int y = 0; y < ny; y++)
        for (int x = 0; x < nx; x++) {
            int sum[3]{};
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    int u = int(src.width * .5f + (x - nx * .5f + (i + .5f) / 4) * scale);
                    int v = int(src.height * .5f + (y - ny * .5f + (j + .5f) / 4) * scale);
                    for (int c = 0; c < 3; c++) sum[c] += src.bgra[4 * (v * src.width + u) + c];
                }
            for (int c = 0; c < 3; c++) low.bgra[4 * (y * nx + x) + c] = uint8_t(sum[c] / 16);
        }
    detail_ = low;
    auto temp = low;
    auto blur = [&](bool across) {
        for (int y = 0; y < ny; y++)
            for (int x = 0; x < nx; x++)
                for (int c = 0; c < 3; c++) {
                    constexpr int kernel[] = {1, 8, 28, 56, 70, 56, 28, 8, 1};
                    int total = 0;
                    for (int d = -4; d <= 4; d++) {
                        int u = std::clamp(x + (across ? d : 0), 0, nx - 1), v = std::clamp(y + (across ? 0 : d), 0, ny - 1);
                        total += low.bgra[4 * (v * nx + u) + c] * kernel[d + 4];
                    }
                    temp.bgra[4 * (y * nx + x) + c] = uint8_t(total / 256);
                }
        temp.bgra.swap(low.bgra);
    };
    for (int n = 0; n < 4; n++) {
        blur(true);
        blur(false);
        if (n == 1) diffuse_ = low;
    }
    for (auto& channel : low.bgra) channel = uint8_t(channel * .55f);
    for (size_t i = 3; i < low.bgra.size(); i += 4) low.bgra[i] = 255;
    centre_ = {w, h};
    output_ = {};
}

const ImageData& PreviewLens::liquid(Rect r, float radius, float ear, float scale)
{
    const int w = centre_.width, h = centre_.height;
    const auto& t = tokens();
    if (centre_.bgra.empty()) {
        centre_.bgra.resize(w * h * 4, 255);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) shade(&centre_.bgra[4 * (y * w + x)], sample(diffuse_, x + .5f, y + .5f, w, h), 0, t);
    }
    output_ = centre_;
    const float rim = t.glassLiquidRim * scale, past = ear > 0 ? radius + rim : 0;
    const int left = std::max(0, int(std::floor(r.x - ear - 1)));
    const int right = std::min(w, int(std::ceil(r.x + r.width + ear + 1)));
    const int bottom = std::min(h, int(std::ceil(r.y + r.height + 1)));
    profile::Lens lens;
    const float margin = std::max(rim, 1.5f) + radius + 1;
    for (int y = std::max(0, int(std::floor(r.y - 1))); y < bottom; ++y) {
        float dy = y + .5f - r.y;
        const bool middle = dy + past > margin && dy < r.height - margin;
        for (int x = left; x < right; ++x) {
            if (middle && x > r.x + margin && x < r.x + r.width - margin) {
                x = int(r.x + r.width - margin);
                if (x >= right) break;
            }
            auto edge = lens.liquidEdge(x + .5f - r.x, dy + past, r.width, r.height + past, radius, dy, ear);
            if (edge.depth < -1 || edge.depth >= std::max(rim, 1.5f)) continue;
            float slope = lens.liquidSlope(edge.depth, rim);
            float bend = t.glassLiquidBend * scale * slope;
            float u = x + .5f + edge.nx * bend, v = y + .5f + edge.ny * bend;
            auto c = sample(diffuse_, u, v, w, h);
            auto d = sample(detail_, u, v, w, h);
            float clarity = lens.liquidClarity(slope);
            c.b += (d.b - c.b) * clarity;
            c.g += (d.g - c.g) * clarity;
            c.r += (d.r - c.r) * clarity;
            shade(&output_.bgra[4 * (y * w + x)], c, lens.liquidSpecular(edge), t);
        }
    }
    return output_;
}
} // namespace cup::settings
