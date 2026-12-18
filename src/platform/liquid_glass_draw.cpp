// Liquid glass's frames (decision 165): the desktop's part copied, blurred
// across and down, then bent into the island's shapes. Either thread, with
// LiquidGlass's lock held.

#include "platform/liquid_glass.h"

#include "platform/liquid_shader.h"
#include "platform/watchdog.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace cup::platform {
namespace {

using Clock = std::chrono::steady_clock;

} // namespace

void LiquidGlass::pass(ID3D11RenderTargetView* target, SIZE size, D3D11_RECT scissor, ID3D11PixelShader* shader, ID3D11ShaderResourceView* source,
                       const LiquidParams& params, ID3D11ShaderResourceView* detail)
{
    context_->UpdateSubresource(params_.get(), 0, nullptr, &params, 0, 0);
    context_->OMSetRenderTargets(1, &target, nullptr);
    D3D11_VIEWPORT viewport{ 0, 0, static_cast<float>(size.cx), static_cast<float>(size.cy), 0, 1 };
    context_->RSSetViewports(1, &viewport);
    context_->RSSetScissorRects(1, &scissor);
    context_->RSSetState(raster_.get());
    context_->IASetInputLayout(nullptr);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vertex_.get(), nullptr, 0);
    context_->PSSetShader(shader, nullptr, 0);
    ID3D11Buffer* buffer = params_.get();
    context_->PSSetConstantBuffers(0, 1, &buffer);
    ID3D11ShaderResourceView* inputs[]{source, detail};
    context_->PSSetShaderResources(0, 2, inputs);
    ID3D11SamplerState* sampler = sampler_.get();
    context_->PSSetSamplers(0, 1, &sampler);
    context_->Draw(3, 0);
    ID3D11ShaderResourceView* none[2]{};
    context_->PSSetShaderResources(0, 2, none); // unbound: the next pass may draw into it
}

void LiquidGlass::draw()
{
    if (!active_) {
        moving_ = false;
        return;
    }
    const Tokens& t = look_;
    auto now = Clock::now();
    const Moving& body = shapes_[0];
    moving_ = now - body.started < body.motion.duration;
    const auto shape = liquidShape(where(body, now), body.attached, body.leftEar, body.rightEar, t);
    if (!capture_.picture()) return; // the first picture hasn't come yet

    // Around the shapes, their ears included: all a frame shades.
    Rect bounds = liquidBounds({shape}, t.flareRadius + 2);
    D3D11_RECT scissor{ std::max(0L, static_cast<LONG>(std::floor(bounds.x))), std::max(0L, static_cast<LONG>(std::floor(bounds.y))),
                        std::min(layerSize_.cx, static_cast<LONG>(std::ceil(bounds.x + bounds.width))),
                        std::min(layerSize_.cy, static_cast<LONG>(std::ceil(bounds.y + bounds.height))) };
    bool any = scissor.right > scissor.left && scissor.bottom > scissor.top;

    // The part of the desktop the glass may show: the island's pixels and as
    // far past them as the bend and the blur reach. Only what's both on the
    // screen and in the layer.
    float blur = std::clamp(t.glassLiquidBlur, 2.0f, 16.0f);
    LONG reach = static_cast<LONG>(std::ceil(std::abs(t.glassLiquidBend) + 3 * blur)) + 24;
    POINT shift{ layerOrigin_.x - capture_.origin().x, layerOrigin_.y - capture_.origin().y }; // the layer's corner in the picture
    // Each way: from `low` to `high` in the picture, kept to where the layer and the screen overlap.
    auto span = [reach](LONG low, LONG high, LONG corner, LONG layer, float screen, UINT& from, UINT& to) {
        LONG first = std::max(0L, corner), last = std::min(static_cast<LONG>(screen), corner + layer);
        if (last <= first) return false; // the layer is off the screen
        from = static_cast<UINT>(std::clamp(low - reach + corner, first, last));
        to = static_cast<UINT>(std::clamp(high + reach + corner, first, last));
        return to > from;
    };
    D3D11_BOX part{};
    part.back = 1;
    any = any && span(scissor.left, scissor.right, shift.x, layerSize_.cx, capture_.size().x, part.left, part.right) &&
          span(scissor.top, scissor.bottom, shift.y, layerSize_.cy, capture_.size().y, part.top, part.bottom);

    LiquidParams p{};
    const auto& cache = cachedRegion_;
    if (any && (cachedFrame_ != capture_.generation() || blur != cachedBlur_ ||
                part.left < cache.left || part.top < cache.top || part.right > cache.right || part.bottom > cache.bottom)) {
        UINT left = part.left - static_cast<UINT>(shift.x), top = part.top - static_cast<UINT>(shift.y); // in the layer
        context_->CopySubresourceRegion(desktop_.get(), 0, left, top, 0, capture_.picture(), 0, &part);
        cachedRegion_ = part;
        capture_.sampled(part);
        cachedFrame_ = capture_.generation();
        cachedBlur_ = blur;

        // Downsample first, then blur at quarter resolution. Over that part and
        // a little more, so the glass never reads a pixel the blur didn't reach.
        LONG right = static_cast<LONG>(left + (part.right - part.left)), bottom = static_cast<LONG>(top + (part.bottom - part.top));
        D3D11_RECT quarter{ std::max(0L, static_cast<LONG>(left) / 4 - 2), std::max(0L, static_cast<LONG>(top) / 4 - 2),
                            std::min(smallSize_.cx, right / 4 + 3), std::min(smallSize_.cy, bottom / 4 + 3) };
        p.quarter[0] = static_cast<float>(smallSize_.cx);
        p.quarter[1] = static_cast<float>(smallSize_.cy);
        // Four bilinear reads average each 4x4 block, only over the crop.
        p.blur[0] = 1.0f / layerSize_.cx;
        p.blur[1] = 1.0f / layerSize_.cy;
        p.screen[0] = (left + .5f) * p.blur[0];
        p.screen[1] = (top + .5f) * p.blur[1];
        p.screen[2] = (right - .5f) * p.blur[0];
        p.screen[3] = (bottom - .5f) * p.blur[1];
        pass(downsample_.target.get(), smallSize_, quarter, blur_.get(), view_.get(), p);
        p.quarter[2] = 1;
        p.screen[0] = (quarter.left + .5f) / p.quarter[0];
        p.screen[1] = (quarter.top + .5f) / p.quarter[1];
        p.screen[2] = (quarter.right - .5f) / p.quarter[0];
        p.screen[3] = (quarter.bottom - .5f) / p.quarter[1];
        const auto kernel = profile::blurKernel(blur);
        p.quarter[3] = kernel.centre;
        std::copy_n(kernel.weights, 4, p.weights);
        std::copy_n(kernel.offsets, 4, p.offsets);
        p.blur[0] = 1.f / p.quarter[0];
        p.blur[1] = 0;
        pass(across_.target.get(), smallSize_, quarter, blur_.get(), downsample_.view.get(), p);
        p.blur[0] = 0;
        p.blur[1] = 1.f / p.quarter[1];
        pass(blurred_.target.get(), smallSize_, quarter, blur_.get(), across_.view.get(), p);
    }

    ID3D11RenderTargetView* target = target_.get();
    context_->OMSetRenderTargets(1, &target, nullptr);
    const float clear[4]{ 0, 0, 0, 0 };
    context_->ClearRenderTargetView(target, clear);
    if (any) {
        p.screen[0] = static_cast<float>(layerSize_.cx);
        p.screen[1] = static_cast<float>(layerSize_.cy);
        const auto& f = shape.frame;
        p.shape[0][0] = f.x; p.shape[0][1] = f.y; p.shape[0][2] = f.width; p.shape[0][3] = f.height;
        p.radius[0] = shape.radius;
        p.ears[0] = shape.leftEar; p.ears[1] = shape.rightEar;
        p.tops[0] = shape.top;
        // Clamp to this screen's copied pixels, including at the taskbar
        // and on monitors with negative origins. Never sample an old crop.
        p.blur[0] = float(LONG(part.left) - shift.x) + 0.5f;
        p.blur[1] = float(LONG(part.top) - shift.y) + 0.5f;
        p.blur[2] = float(LONG(part.right) - shift.x) - 0.5f;
        p.blur[3] = float(LONG(part.bottom) - shift.y) - 0.5f;
        p.light[2] = std::clamp(t.glassLiquidDispersion, 0.0f, 0.1f);
        p.lens[1] = std::max(t.glassLiquidRim, 0.0f);
        p.lens[2] = t.glassLiquidBend;
        p.lens[3] = std::clamp(t.glassLiquidDim, 0.0f, 1.0f);
        p.light[0] = std::max(t.glassLiquidSaturation, 0.0f);
        p.light[1] = std::clamp(t.glassLiquidLipOpacity, 0.0f, 1.0f);
        pass(target, layerSize_, scissor, pixel_.get(), blurred_.view.get(), p, downsample_.view.get());
    }
    // No waiting for the screen: a frame the compositor doesn't get to is replaced by the next.
    winrt::check_hresult(swapChain_->Present(0, 0));
    if (any && !ready_) { // the first picture since it was turned on: the island may show it
        ready_ = true;
        // Guarded: out of a queued task an exception ends the process, unlogged (decision 158).
        queue_.TryEnqueue([this] {
            guardedTask("showing liquid glass", [this] {
                if (onReady) onReady();
            });
        });
    }
}

} // namespace cup::platform
