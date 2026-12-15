#include "core/toast.h"

#include "core/toast_stack.h"
#include "core/item_metrics.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cup {

void startToast(Toast& toast, Ms now)
{
    // A note only says something: read, it may go. One with an action (Undo) waits for it (decision 204).
    toast.duration = toast.actionLabel.empty() ? tokens().toastNoteDuration : tokens().toastDuration;
    toast.until = now + toast.duration;
    toast.heldLeft.reset();
}

void holdToast(Toast& toast, bool held, Ms now)
{
    if (held && !toast.heldLeft) toast.heldLeft = std::max(toast.until - now, Ms{ 0 });
    if (!held && toast.heldLeft) toast.until = now + *std::exchange(toast.heldLeft, std::nullopt);
}

std::optional<Ms> toastEnd(const Toast& toast)
{
    if (toast.heldLeft) return std::nullopt;
    return toast.until;
}

bool toastDone(const Toast& toast, Ms now)
{
    auto end = toastEnd(toast);
    return end && now >= *end;
}

std::optional<Hit> toastHit(const ToastScene& toast, Vec2 point)
{
    if (!toast.frame.contains(point)) return std::nullopt;
    if (auto hit = hitIn(toast.elements, point)) return hit;
    return Hit{ { .actionId = kToastDismiss, .text = std::to_string(toast.id) }, toastKey(toast.id) };
}

Rect toastBarFrame(Vec2 size, float radius)
{
    const Tokens& t = tokens();
    float height = std::min(t.toastBarHeight, size.y);
    if (height <= 0 || size.x <= 0) return {};
    // The edge's inside: a curve of radius r about (edge + r, bottom - edge - r). The bar's round end
    // reaches out at its middle, height / 2 above the edge; how far in the curve is there is its inset.
    float edge = t.dividerThickness;
    float r = std::max(0.0f, radius - edge);
    float up = r - height / 2; // the end's middle, above the curve's centre
    float inset = edge + (up > 0 ? r - std::sqrt(r * r - up * up) : r);
    float length = size.x - 2 * inset;
    if (length <= height) return {}; // too small a pill for one
    return { inset, size.y - edge - height, length, height };
}

ToastScene placeToast(const Toast& toast, const Source& source, Vec2 cardSize, float bottom, Ms now, const MeasureText& measure,
                      TextStyle style)
{
    const Tokens& t = tokens();
    Text text{ .value = toast.text, .style = style, .centred = true };
    Row note{ .items = { text }, .align = Align::Center, .hug = true };
    // A button's height with or without one: a note alone came out shorter than one with Undo (decision 200).
    float width = (measure ? measure(text) : estimateTextWidth(text)) + 1, height = std::max(lineHeight(style), t.smallButtonSize);
    if (toast.kind != ToastKind::Neutral) { // a green ✓ or a red ✕ before its text (decision 208)
        bool worked = toast.kind == ToastKind::Success;
        note.items.insert(note.items.begin(), Icon{ .glyph = worked ? Glyph::Success : Glyph::Failure,
                                                    .tone = worked ? IconTone::Success : IconTone::Danger });
        width += t.iconSize + t.itemSpacing;
    }
    if (!toast.actionLabel.empty()) {
        Button action{ .actionId = toast.actionId, .label = toast.actionLabel, .compact = true };
        width += t.itemSpacing + fixedWidthOf(action, t.smallButtonSize, measure).value_or(0);
        note.items.push_back(action);
    }
    // In whole pixels, padding first, so its button sits as many pixels from the pill's top as from its
    // bottom: frames snapped edge by edge would split an odd spare pixel, a button half a pixel low.
    Vec2 pad{ std::round(t.toastPadding.x), std::round(t.toastPadding.y) };
    height = std::round(height);
    float w = std::round(std::min(width + 2 * pad.x, std::max(0.0f, cardSize.x - 2 * t.expandedPadding)));
    float h = height + 2 * pad.y;
    // Like a toast from a toaster: it comes up from below the card's bottom edge, hidden behind it at first.
    float top = std::round(bottom - h);
    ToastScene scene{ .id = toast.id, .frame = { std::round((cardSize.x - w) / 2), top, w, h }, .radius = h / 2, .slide = cardSize.y - top,
                      .until = toast.until, .duration = toast.duration, .heldLeft = toast.heldLeft,
                      .bar = toast.actionLabel.empty() ? Rect{} : toastBarFrame({ w, h }, h / 2) }; // a note has no bar (decision 204)
    Slot slot{ note };
    Rect inner{ scene.frame.x + pad.x, scene.frame.y + pad.y, std::max(0.0f, w - 2 * pad.x), height };
    placeSlot({ toastKey(toast.id), &slot, inner }, source, std::max(0.0f, scene.radius - pad.y), now, scene.elements, measure);
    return scene;
}

} // namespace cup
