#include "platform/blob_shape.h"

namespace cup::platform {

using namespace winrt::Windows::UI::Composition;

CubicBezierEasingFunction easingFor(Compositor const& c, Bezier curve)
{
    return c.CreateCubicBezierEasingFunction(toFloat2(curve.c1), toFloat2(curve.c2));
}

void bindToBlob(Compositor const& c, CompositionObject const& target, std::wstring const& property,
                std::wstring const& expression, ShapeVisual const& body, CompositionPropertySet const& shape)
{
    auto anim = c.CreateExpressionAnimation(expression);
    anim.SetReferenceParameter(L"pill", body);
    anim.SetReferenceParameter(L"shape", shape);
    target.StartAnimation(property, anim);
}

// Background (blob_shape.h): only the bottom corners are rounded (a notch hanging from the
// screen edge). The geometry has one radius for all corners, so it's made a
// radius taller and shifted up; ShapeVisual clips the top corners away.
// Radius = half the height, capped by maxCornerRadius: the same curve as core
// pillCornerRadius(), which content radii are nested in. Dragged off the edge
// (Attached 0) the top corners round too: the square bubble becomes a circle
// (decision 025). Built on `target`, whose Size is the body's.
// Standing on a window's top edge (shape.Up 1, decision 181) it's the other
// way up: the spare radius hangs below, clipped there, and the top is round.
CompositionRoundedRectangleGeometry addBackground(Compositor const& c, ShapeVisual const& target, CompositionPropertySet const& shape,
                                                  CompositionBrush const& fill)
{
    auto background = c.CreateRoundedRectangleGeometry();
    bindToBlob(c, background, L"CornerRadius",
        L"Vector2(Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius), Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius))",
        target, shape);
    bindToBlob(c, background, L"Offset", L"Vector2(0, -(1 - shape.Up) * shape.Attached * Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius))",
               target, shape);
    bindToBlob(c, background, L"Size",
        L"Vector2(pill.Size.X, pill.Size.Y + shape.Attached * Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius))", target, shape);
    auto backgroundShape = c.CreateSpriteShape(background);
    backgroundShape.FillBrush(fill);
    target.Shapes().Append(backgroundShape);
    return background;
}

CompositionRoundedRectangleGeometry insetOutline(Compositor const& c, ShapeVisual const& body, CompositionPropertySet const& shape,
                                                 std::wstring const& inset)
{
    const std::wstring radius = L"Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius)";
    auto outline = c.CreateRoundedRectangleGeometry();
    bindToBlob(c, outline, L"CornerRadius", L"Vector2(Max(" + radius + L" - " + inset + L", 0), Max(" + radius + L" - " + inset + L", 0))", body, shape);
    bindToBlob(c, outline, L"Offset", L"Vector2(" + inset + L", " + inset + L" - (1 - shape.Up) * shape.Attached * " + radius + L")", body, shape);
    bindToBlob(c, outline, L"Size",
               L"Vector2(Max(pill.Size.X - 2 * " + inset + L", 0), Max(pill.Size.Y + shape.Attached * " + radius + L" - 2 * " + inset + L", 0))",
               body, shape);
    return outline;
}

void coverBodyAndEars(Compositor const& c, Visual const& visual, ShapeVisual const& body, CompositionPropertySet const& shape)
{
    bindToBlob(c, visual, L"Size", L"Vector2(pill.Size.X + 2 * " + kEarSize + L", pill.Size.Y)", body, shape);
    bindToBlob(c, visual, L"Offset", L"pill.Offset - Vector3(" + kEarSize + L", 0, 0)", body, shape);
    bindToBlob(c, visual, L"CenterPoint", L"pill.CenterPoint + Vector3(" + kEarSize + L", 0, 0)", body, shape);
    bindToBlob(c, visual, L"Scale", L"pill.Scale", body, shape);
}

void addEars(Compositor const& c, ShapeVisual const& body, CompositionPropertySet const& shape, CompositionBrush const& leftFill,
             CompositionBrush const& rightFill, std::wstring const& overlap)
{
    // Each ear is an E×E square beside the top edge, minus a quarter circle of
    // radius E centred on its bottom outer corner: the edge curving down into
    // the body's side. Composition has no concave corners, and a path needs
    // Direct2D interop, so it's built from plain shapes instead: a ring
    // around that corner whose inner edge is the curve, thick enough (E) to
    // cover the whole square (its far corner is 1.41 E away), clipped to the
    // square by its ShapeVisual. Sized in pixels, not scaled, so the curve is
    // tessellated at the size it's shown. Each ear reaches shape.Overlap px
    // into the body: 1 while the island's colours are opaque, so no seam shows
    // where two antialiased edges would meet at a fractional size; 0 as glass
    // (decision 089), where a see-through overlap would draw a darker line.
    // The twin under the glass always overlaps (`overlap` 1, decision 097):
    // it's the glass's mask, which mustn't have that seam.
    // Standing (shape.Up 1, decision 181) the ears are beside the bottom edge,
    // each curving up into the body's side: the square at the bottom, the
    // circle centred on its top outer corner.
    // Follow the intersection of the rounded corner with the top edge.
    // At radius r its centre is r*(1-A) below that edge, so the horizontal
    // inset is r*(1-sqrt(A*(2-A))). This keeps the taper connected throughout.
    const std::wstring inset = L"(Min(Min(pill.Size.X, pill.Size.Y) / 2, shape.MaxRadius) * "
                               L"(1 - Sqrt(Max(0, shape.Attached * (2 - shape.Attached)))))";
    for (bool left : { true, false }) {
        const std::wstring e = earSize(left);
        auto ring = c.CreateEllipseGeometry();
        const std::wstring centreY = L"(1 - shape.Up) * " + e;
        bindToBlob(c, ring, L"Center",
                   left ? L"Vector2(0, " + centreY + L")" : L"Vector2(Min(" + e + L", " + overlap + L") + " + e + L", " + centreY + L")", body, shape);
        bindToBlob(c, ring, L"Radius", L"Vector2(1.5 * " + e + L", 1.5 * " + e + L")", body, shape); // the stroke's middle
        auto stroke = c.CreateSpriteShape(ring);
        stroke.StrokeBrush(left ? leftFill : rightFill);
        bindToBlob(c, stroke, L"StrokeThickness", e, body, shape);

        auto ear = c.CreateShapeVisual(); // clips the ring to the ear's square
        ear.BorderMode(CompositionBorderMode::Soft); // smooth in the twin's snapshot too (decision 133)
        ear.Shapes().Append(stroke);
        // Min(E, Overlap): no sliver of an ear when there's no flare.
        bindToBlob(c, ear, L"Size", L"Vector2(" + e + L" + Min(" + e + L", " + overlap + L"), " + e + L")", body, shape);
        const std::wstring top = L"shape.Up * (pill.Size.Y - " + e + L")";
        bindToBlob(c, ear, L"Offset",
                   left ? L"Vector3(" + inset + L" - " + e + L", " + top + L", 0)"
                        : L"Vector3(pill.Size.X - " + inset + L" - Min(" + e + L", " + overlap + L"), " + top + L", 0)",
                   body, shape);
        body.Children().InsertAtBottom(ear);
    }
}

} // namespace cup::platform
