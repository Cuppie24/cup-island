#include "core/slot_layout.h"

#include "core/item_metrics.h"
#include "core/card_overlays.h"
#include "core/lists.h"
#include "core/text_wrap.h"
#include "core/tokens.h"

#include <algorithm>
#include <cmath>

namespace cup {
namespace {

Item resolve(const Item& item, Ms now, const Source& source)
{
    if (auto* input = std::get_if<TextInput>(&item)) {
        TextInput shown = *input;
        const Draft* d = source.draft;
        shown.focused = d && d->activityId == source.activityId && d->actionId == input->actionId;
        // Not focused: the text it was left with, if any (decision 050).
        if (shown.focused) shown.value = d->text;
        else if (source.keptText)
            if (auto kept = source.keptText->find(keptKey(source.activityId, input->actionId)); kept != source.keptText->end())
                shown.value = kept->second;
        if (shown.focused) shown.caret = d->caret, shown.anchor = d->anchor;
        return shown;
    }
    if (auto* label = std::get_if<TimeLabel>(&item)) {
        Ms position = label->timeline.positionAt(now);
        std::string left = formatDuration(label->timeline.duration - position);
        std::string value = label->countdown ? left : label->remaining ? "-" + left : formatDuration(position);
        return Text{ .value = value, .style = label->style, .alignEnd = label->remaining, .marquee = false, .centred = label->countdown };
    }
    // The line being sung at `now` (decision 180): a centred text that drops in as it changes.
    // A break's note sign is drawn bigger than words: the title's size (the row is that tall, item_metrics).
    if (auto* lyrics = std::get_if<Lyrics>(&item)) {
        std::string line = lyricAt(*lyrics, now);
        bool note = line == kLyricBreak;
        // It rises: the next line comes up from below, the last leaves at the top.
        // Too long to fit, it's scrolled through by the time the next one comes.
        return Text{ .value = line, .style = note ? TextStyle::CardTitle : TextStyle::Body, .centred = true, .drops = true, .rises = true,
                     .scrollUntil = nextLyricChange(*lyrics, now), .actionId = lyrics->actionId, .italic = lyrics->italic && !note }; // the note always upright
    }
    if (auto* dial = std::get_if<Dial>(&item)) { // the time left at `now`, for the renderer to draw (decision 065)
        Dial shown = *dial;
        shown.shown = formatDuration(dial->timeline.duration - dial->timeline.positionAt(now));
        return shown;
    }
    // A Text being edited in place is a focused field with the draft (decisions 029, 043).
    if (auto* text = std::get_if<Text>(&item); text && !text->editAction.empty()) {
        const Draft* d = source.draft;
        if (d && d->activityId == source.activityId && d->actionId == text->editAction)
            return TextInput{ .actionId = text->editAction, .value = d->text, .focused = true, .caret = d->caret, .anchor = d->anchor,
                              .inPlace = true, .style = text->style };
    }
    return item;
}

// The part of `r` inside `clip` (nothing left: zero size at its corner).
Rect clipped(Rect r, Rect clip)
{
    float left = std::max(r.x, clip.x), top = std::max(r.y, clip.y);
    float right = std::min(r.x + r.width, clip.x + clip.width), bottom = std::min(r.y + r.height, clip.y + clip.height);
    return { left, top, std::max(0.0f, right - left), std::max(0.0f, bottom - top) };
}

// Rounded content (art, button hover shapes, text fields) only.
float radiusFor(const Item& item, Rect frame, float nestedRadius)
{
    if (std::holds_alternative<Segments>(item)) return frame.height / 2; // a pill: its focus ring too (decision 093)
    if (auto* b = std::get_if<Button>(&item); b && b->pill) return frame.height / 2; // its fill, hover and focus ring (decision 202)
    if (!std::holds_alternative<Image>(item) && !std::holds_alternative<Button>(item) && !std::holds_alternative<TextInput>(item)) return 0;
    if (auto* b = std::get_if<Button>(&item); b && (b->primary || b->round || (b->secondary && b->label.empty())))
        return std::min(frame.width, frame.height) / 2; // circles: their hover and press follow the circle (decisions 066, 067)
    return std::min(nestedRadius, std::min(frame.width, frame.height) / 2);
}


// A list item's extra height: room above and below its content (Row::listItem),
// more in a group (Row::grouped, decision 090).
float listPadding(const Row& row)
{
    const Tokens& t = tokens();
    return row.grouped ? 2 * t.groupItemPadding : row.listItem ? 2 * t.listItemPadding : 0;
}

// Whether row r's group goes on into the next row (decision 090): both
// grouped, in the same list (or none), and the next not set apart.
bool groupGoesOn(const Slot& rows, std::size_t r)
{
    if (r + 1 >= rows.size()) return false;
    const Row &a = rows[r], &b = rows[r + 1];
    return a.grouped && b.grouped && a.list == b.list && !b.section && !b.apart;
}

// Room above a group's first row (Row::section, decision 037). A list's
// row set apart has it above the list's window instead (planRows), so it
// doesn't scroll away or sit inside the row's lit background.
float sectionGap(const Row& row)
{
    return row.section ? tokens().sectionGap : row.apart && row.list.empty() ? tokens().groupGap : 0; // Row::apart: decision 066
}

// Each row's ring side (a ring matches the other items in its row; alone, it
// fills the slot's square) and natural height.
struct RowSizes {
    std::vector<float> ringSides, heights;
};

RowSizes rowSizes(const Slot& rows, Rect frame, const MeasureText& measure)
{
    RowSizes sizes;
    for (const Row& r : rows) {
        float others = 0;
        for (const auto* items : { &r.items, &r.leading, &r.trailing })
            for (const Item& item : *items)
                if (!isRing(item)) others = std::max(others, heightOf(item, frame, 0, measure));
        float ringSide = others > 0 ? others : std::min(frame.width, frame.height);
        float h = 0;
        for (const auto* items : { &r.items, &r.leading, &r.trailing })
            for (const Item& item : *items) h = std::max(h, heightOf(item, frame, ringSide, measure));
        // A group's rows are one height whatever they end in: a switch or no control
        // is shorter than a compact button, and its row looked squashed (decision 090).
        if (r.grouped) h = std::max(h, tokens().smallButtonSize);
        sizes.ringSides.push_back(ringSide);
        sizes.heights.push_back(h + listPadding(r) + sectionGap(r));
    }
    return sizes;
}

// A row with a menu ends in the host's › (decision 086): a quiet button that
// opens it beside the row, and says the Right key does. After its own
// trailing items, so their keys stay as they were.
bool hasMenus(const Slot& slot)
{
    return std::any_of(slot.begin(), slot.end(), [](const Row& r) { return !r.menu.empty(); });
}
Slot withMenuButtons(Slot slot)
{
    for (Row& r : slot)
        if (!r.menu.empty())
            r.trailing.push_back(Button{ .glyph = Glyph::ChevronRight, .actionId = kMenuOpen, .compact = true, .secondary = true });
    return slot;
}

// Places the slot's rows into `out`; returns the height they take.
float layRows(const SlotFrame& slot, const Source& source, float nestedRadius, Ms now, std::vector<Placed>& out,
                const MeasureText& measure)
{
    const Tokens& t = tokens();
    // A page that starts at the top (Content::pageAtTop): its card's height is another view's, and it scrolls in it.
    bool atTop = source.content && source.content->pageAtTop && slot.slot == &source.content->expandedCenter;
    Slot buttoned;
    if (hasMenus(*slot.slot)) buttoned = withMenuButtons(*slot.slot);
    const Slot& rows = buttoned.empty() ? *slot.slot : buttoned;

    // A field that takes another shape focused (TextInput::focusedIcon, decision 125) is sized as it is now.
    Slot focusedRows;
    const Slot* sizing = &rows;
    for (const Row& r : rows)
        for (const Item& item : r.items)
            if (auto* in = std::get_if<TextInput>(&item); in && in->focusedIcon && sizing == &rows) {
                focusedRows = rows;
                sizing = &focusedRows;
            }
    if (sizing == &focusedRows)
        for (Row& r : focusedRows)
            for (Item& item : r.items)
                if (auto* in = std::get_if<TextInput>(&item); in && in->focusedIcon) in->focused = std::get<TextInput>(resolve(item, Ms{ 0 }, source)).focused;
    RowSizes sizes = rowSizes(*sizing, slot.frame, measure);
    const std::vector<float> oneLine = sizes.heights; // a list's window counts rows of one line (decision 045)
    // Lists windowed, scrolled, a row dragged (decision 029); the rest stacked.
    ListState lists{ source.activityId, source.scrolls, source.listDrag };
    RowPlan plan = planRows(rows, sizes.heights, lists, &oneLine, slot.frame.height);
    // Centred vertically, unless the slot or page says top or bottom.
    auto topOf = [&](float height) {
        return atTop ? slot.frame.y : slot.atBottom ? slot.frame.y + slot.frame.height - height : slot.frame.y + (slot.frame.height - height) / 2;
    };
    float contentTop = topOf(plan.height);
    // At the bottom (media's bar and controls): the spare height spread evenly
    // above each row, so the bar sits halfway between the cover and the
    // controls and nothing is left as a band (decision 119). Not with lists:
    // they scroll in their windows.
    bool spread = slot.atBottom && !rows.empty() && std::all_of(rows.begin(), rows.end(), [](const Row& r) { return r.list.empty(); });
    if (spread) {
        float total = 0;
        for (float h : sizes.heights) total += h;
        float gap = std::max(t.rowSpacing, (slot.frame.height - total) / static_cast<float>(rows.size()));
        float y = slot.frame.y + slot.frame.height - total - gap * static_cast<float>(rows.size()); // the frame's top unless it overflows
        contentTop = 0;
        for (std::size_t r = 0; r < rows.size(); ++r) {
            y += gap;
            plan.rows[r].y = y;
            y += sizes.heights[r];
        }
    }
    std::vector<float> wrapped(rows.size(), 0); // each row's wrapping text's height, once its width is known

    // Places every row into `target` and returns each row's content span.
    // `spans`: the first pass's spans, for rows that match a neighbour's width.
    auto placeRows = [&](std::vector<Placed>& target, const std::vector<Rect>* spans) {
        std::vector<Rect> contentSpans;
        std::vector<Placed> fills; // groups' backgrounds: after every row, out of their spans and click areas
        for (size_t r = 0; r < rows.size(); ++r) {
            const Row& row = rows[r];
            float y = contentTop + plan.rows[r].y;
            std::optional<InList> list = plan.rows[r].list;
            if (list) list->viewport = { slot.frame.x, contentTop + list->viewport.y, slot.frame.width, list->viewport.height };
            // Where this row lays out: the slot, or a neighbour's content span.
            Rect area = slot.frame;
            std::size_t neighbour = row.span == RowSpan::MatchAbove ? r - 1 : r + 1;
            if (spans && row.span != RowSpan::Slot && neighbour < rows.size() && (*spans)[neighbour].width > 0)
                area = { (*spans)[neighbour].x, slot.frame.y, (*spans)[neighbour].width, slot.frame.height };
            if (row.narrow) { // Row::narrow: a short row kept together in the middle (decision 070)
                float w = std::min(area.width, t.narrowRowWidth);
                area = { area.x + (area.width - w) / 2, area.y, w, area.height };
            }
            Rect background = area; // a list item's hover background spans the row; its content sits inside
            if (row.listItem || row.inset || row.grouped) {
                // What's at an edge sits listItemTextInset in, clear of the background's
                // rounded end (decision 030), and in line with the headings and names of
                // the rows around it: text, a theme's swatch. A button there (a to-do's
                // checkbox) keeps listItemInset: its own round shape nests in the end.
                auto inset = [&](const std::vector<Item>& edge, const Item* outer) {
                    bool control = outer && (std::holds_alternative<Button>(*outer) || std::holds_alternative<TextInput>(*outer) ||
                                             std::holds_alternative<Switch>(*outer));
                    // Editable text is drawn editInset in from its frame already: its frame sits that much
                    // closer, so its letters line up with the plain text of the rows around it.
                    auto* text = outer ? std::get_if<Text>(outer) : nullptr;
                    float textInset = text && !text->editAction.empty() ? t.listItemTextInset - t.editInset : t.listItemTextInset;
                    return edge.empty() && outer && !control ? textInset : t.listItemInset;
                };
                float left = inset(row.leading, row.items.empty() ? nullptr : &row.items.front());
                float right = inset(row.trailing, row.items.empty() ? nullptr : &row.items.back());
                area = { area.x + left, area.y, std::max(0.0f, area.width - left - right), area.height };
            }
            float rowHeight = sizes.heights[r], ringSide = sizes.ringSides[r];
            float gap = row.gap > 0 ? row.gap : row.loose ? t.looseItemSpacing : t.itemSpacing;

            // Keys number `items`, then `trailing`, then `leading`, so they stay stable as rows grow.
            // A row with an id is named by it, so its visuals follow it when a list reorders.
            std::string rowName = row.id.empty() ? std::to_string(r) : row.id;
            size_t first = target.size();
            auto place = [&](const Item& item, size_t index, float x, float w) {
                Placed placed;
                placed.key = slot.name + "/" + rowName + "/" + std::to_string(index);
                placed.item = resolve(item, now, source);
                // A field as it is now: focused, it may take another shape (TextInput::focusedIcon, decision 125).
                float h = heightOf(std::holds_alternative<TextInput>(item) ? placed.item : item, slot.frame, ringSide, measure);
                // Wrapping text (decision 045): its lines at the width it got (less its edit inset),
                // and as tall as they are. The row grows to fit in the next pass.
                if (auto* text = std::get_if<Text>(&item); text && text->wrap) {
                    float room = std::max(0.0f, w - (text->editAction.empty() ? 0 : 2 * t.editInset));
                    if (auto* shown = std::get_if<Text>(&placed.item)) {
                        shown->wrapped = wrapText(shown->value, shown->style, room, measure);
                        h = static_cast<float>(lineCount(shown->wrapped)) * lineHeight(shown->style);
                    } else if (auto* field = std::get_if<TextInput>(&placed.item)) {
                        field->wrapped = wrapText(field->value, field->style, room, measure); // the field's font: the text's
                        h = static_cast<float>(lineCount(field->wrapped)) * lineHeight(field->style);
                    }
                    wrapped[r] = std::max(wrapped[r], h);
                }
                float above = sectionGap(row); // the gap is empty: content centres in the rest
                placed.frame = { x, y + above + (rowHeight - above - h) / 2, w, h };
                // Round the inset once so both edges of a compact button stay
                // the same number of pixels from the row after snapping.
                if (auto* button = std::get_if<Button>(&item); row.listItem && button && button->compact) {
                    const float inset = snapEdge((rowHeight - above - h) / 2);
                    placed.frame.y = y + above + inset;
                    placed.frame.height = rowHeight - above - 2 * inset;
                }
                // Editable text owns its whole stretch, but is drawn editInset in from each side.
                // Edited in place, the field fills that stretch (so its background keeps the row's
                // gaps to the checkbox and delete button) and is as tall as the row's content, with
                // the text where it was, centred in it (decision 043). It draws no box (decision 122).
                if (auto* text = std::get_if<Text>(&item); text && !text->editAction.empty()) {
                    if (auto* field = std::get_if<TextInput>(&placed.item); field && field->inPlace) {
                        float tall = std::max(h, rowHeight - above - listPadding(row));
                        placed.frame = { x, y + above + (rowHeight - above - tall) / 2, w, tall };
                    } else {
                        placed.frame.x += t.editInset;
                        placed.frame.width = std::max(0.0f, w - 2 * t.editInset);
                    }
                }
                // In a list item, rounded content nests in the row's background, not the
                // card's corner: its radius is the row's less the inset (decision 006).
                float rowRadius = std::min(row.grouped ? t.groupRadius : nestedRadius, rowHeight / 2);
                // Nested by its nearest gap to the row's edge (decision 121).
                float gap = std::min(t.listItemInset, listPadding(row) / 2);
                placed.cornerRadius = radiusFor(placed.item, placed.frame, row.listItem ? std::max(0.0f, rowRadius - gap) : nestedRadius);
                placed.accent = source.content ? source.content->accent : std::nullopt;
                placed.list = list;
                if (row.listItem) {
                    float above = row.grouped ? sectionGap(row) : 0; // a group's lit row is its piece of the background
                    placed.listRow = Rect{ background.x, y + above, background.width, rowHeight - above };
                    placed.listRowRadius = rowRadius;
                }
                placed.providerId = source.providerId;
                placed.activityId = source.activityId;
                placed.raised = slot.raised && std::holds_alternative<Image>(item);
                if (auto* label = std::get_if<TimeLabel>(&item)) placed.ticking = label->timeline;
                if (auto* dial = std::get_if<Dial>(&item)) placed.ticking = dial->timeline; // its time changes too
                if (auto* lyrics = std::get_if<Lyrics>(&item)) placed.changesAt = nextLyricChange(*lyrics, now);
                target.push_back(std::move(placed));
            };
            auto widthOf = [&](const Item& item) { return fixedWidthOf(item, heightOf(item, slot.frame, ringSide, measure), measure); };

            // A text as wide as it is: in a hugging row, and at a row's edges (a count beside a big timer).
            auto naturalOf = [&](const Item& item) -> std::optional<float> {
                if (auto w = widthOf(item)) return w;
                if (auto* text = std::get_if<Text>(&item); text && !text->wrap) {
                    Text sized = *text; // Text::sizedAs: as wide as its sample, so a changing value keeps its column
                    if (!text->sizedAs.empty()) sized.value = text->sizedAs;
                    // Editable text is drawn editInset in from each side of its frame: room for that too,
                    // or a hugging one ("Tasks", a card's name) lost its end to a "…" (decision 124).
                    float edit = text->editAction.empty() ? 0 : 2 * t.editInset;
                    return textWidth(sized, measure) + 1 + edit;
                }
                return std::nullopt;
            };

            // Edge groups: packed with the normal spacing, kept `gap` away from the middle.
            auto edgeWidth = [&](const std::vector<Item>& group) {
                float w = 0;
                for (const Item& item : group) w += naturalOf(item).value_or(0) + t.itemSpacing;
                return group.empty() ? 0.0f : w - t.itemSpacing + gap;
            };
            float leadingWidth = edgeWidth(row.leading), trailingWidth = edgeWidth(row.trailing);
            float available = area.width - leadingWidth - trailingWidth;
            // Row::hug: texts as wide as they are, like fixed items, if the whole row fits.
            bool hug = row.hug && [&] {
                float w = gap * static_cast<float>(row.items.empty() ? 0 : row.items.size() - 1);
                for (const Item& item : row.items) {
                    auto natural = naturalOf(item);
                    if (!natural) return false;
                    w += *natural;
                }
                return w <= available;
            }();
            auto itemWidth = [&](const Item& item) -> std::optional<float> {
                // Keep the settings slider compact and reserve space for the label on narrow windows.
                if (auto* bar = std::get_if<Progress>(&item); bar && bar->level && bar->stretchLevel)
                    return std::clamp(available / 3, 0.0f, 2.5f * t.levelBarWidth);
                return hug ? naturalOf(item) : widthOf(item);
            };

            if (row.even && !row.items.empty()) {
                // Row::even: equal shares, each item centred in its own; a text, a pill, wide Segments take their whole share.
                float n = static_cast<float>(row.items.size());
                float share = std::max(0.0f, (available - gap * (n - 1)) / n);
                float x = area.x + leadingWidth;
                for (size_t i = 0; i < row.items.size(); ++i) {
                    std::optional<float> fixedW = widthOf(row.items[i]);
                    // A pill and wide Segments take their whole share (decision 202).
                    auto* button = std::get_if<Button>(&row.items[i]);
                    auto* segments = std::get_if<Segments>(&row.items[i]);
                    bool fills = (button && button->pill) || (segments && segments->wide);
                    float w = fixedW && !fills ? std::min(*fixedW, share) : share;
                    place(row.items[i], i, x + (share - w) / 2, w);
                    x += share + gap;
                }
            } else {
                float fixed = 0;
                int stretchCount = 0;
                for (const Item& item : row.items) {
                    if (auto w = itemWidth(item)) fixed += *w;
                    else ++stretchCount;
                }
                float spacing = gap * static_cast<float>(row.items.empty() ? 0 : row.items.size() - 1);
                float used = fixed + spacing;
                float spare = std::max(0.0f, available - used);
                float stretchWidth = stretchCount > 0 ? spare / static_cast<float>(stretchCount) : 0;
                // Only texts stretch (a setting's name and its value): each gets its
                // own width and the last the rest; short of room, each gives up its
                // share. An even split would cut "Keyboard shortcuts" beside an
                // empty value (decision 037).
                std::vector<float> textWidths;
                if (stretchCount >= 2 && std::all_of(row.items.begin(), row.items.end(), [&](const Item& item) {
                        return widthOf(item) || std::holds_alternative<Text>(item);
                    })) {
                    float natural = 0, yielding = 0; // yielding: the natural widths of Text::yields texts
                    std::vector<bool> yields;
                    for (const Item& item : row.items)
                        if (auto* text = std::get_if<Text>(&item); text && !widthOf(item)) {
                            textWidths.push_back(textWidth(*text, measure) + 1); // +1: rounding never trips the "…"
                            natural += textWidths.back();
                            yields.push_back(text->yields);
                            if (text->yields) yielding += textWidths.back();
                        }
                    float firm = natural - yielding;
                    if (natural <= spare) {
                        textWidths.back() += spare - natural;
                    } else if (yielding > 0 && firm < spare) {
                        // Yielding texts give up their width first; the others keep theirs.
                        for (std::size_t i = 0; i < textWidths.size(); ++i)
                            if (yields[i]) textWidths[i] *= (spare - firm) / yielding;
                    } else {
                        // Even the others don't fit: they share what there is, yielding ones get none.
                        for (std::size_t i = 0; i < textWidths.size(); ++i)
                            textWidths[i] = yielding > 0 && yields[i] ? 0 : textWidths[i] * spare / (yielding > 0 ? firm : natural);
                    }
                }
                std::size_t nextText = 0;

                Align align = slot.square ? Align::Center : row.align;
                float x = area.x + leadingWidth;
                if (stretchCount == 0 && align == Align::End) x += spare;
                if (stretchCount == 0 && align == Align::Center) {
                    // Centred on the whole row, so edge groups don't pull the middle off
                    // centre; nudged sideways only as far as needed to clear them.
                    x = area.x + std::clamp((area.width - used) / 2, leadingWidth, leadingWidth + spare);
                }
                for (size_t i = 0; i < row.items.size(); ++i) {
                    // A text takes the next of the texts' widths; a fixed item (a tag, a button) takes none of them.
                    std::optional<float> fixedW = itemWidth(row.items[i]);
                    float w = fixedW ? *fixedW : textWidths.empty() ? stretchWidth : textWidths[nextText++];
                    place(row.items[i], i, x, w);
                    x += w + gap;
                }
            }
            auto placeEdge = [&](const std::vector<Item>& group, size_t firstIndex, float x) {
                for (size_t i = 0; i < group.size(); ++i) {
                    float w = naturalOf(group[i]).value_or(0);
                    place(group[i], firstIndex + i, x, w);
                    x += w + t.itemSpacing;
                }
            };
            float trailingX = area.x + area.width - trailingWidth + gap, leadingX = area.x;
            if (row.edgesBeside && target.size() > first) { // Row::edgesBeside: hugging the items' span, not the row's edges
                float spanLeft = target[first].frame.x, spanRight = spanLeft;
                for (std::size_t i = first; i < target.size(); ++i) {
                    spanLeft = std::min(spanLeft, target[i].frame.x);
                    spanRight = std::max(spanRight, target[i].frame.x + target[i].frame.width);
                }
                trailingX = spanRight + gap;
                leadingX = spanLeft - leadingWidth;
            }
            placeEdge(row.trailing, row.items.size(), trailingX);
            placeEdge(row.leading, row.items.size() + row.trailing.size(), leadingX);
            // Row::leadingOpen (decision 180): one pill under the leading items, the first's height,
            // from its start to openButtonPadding past the last; it unrolls from the first.
            std::optional<float> openEnd; // Row::leadingOpen: its pill's right edge
            if (row.leadingOpen && !row.leading.empty()) {
                const Placed& opener = target[target.size() - row.leading.size()];
                float right = opener.frame.x + opener.frame.width;
                for (std::size_t i = target.size() - row.leading.size(); i < target.size(); ++i) right = std::max(right, target[i].frame.x + target[i].frame.width);
                Placed pill;
                pill.key = slot.name + "/" + rowName + "/open";
                pill.item = GroupFill{ .unrolls = true };
                pill.frame = { opener.frame.x, opener.frame.y, right + t.openButtonPadding - opener.frame.x, opener.frame.height };
                openEnd = pill.frame.x + pill.frame.width;
                pill.cornerRadius = pill.frame.height / 2;
                pill.providerId = source.providerId;
                pill.activityId = source.activityId;
                fills.push_back(std::move(pill));
            }
            // Its piece of its group's background (decision 090): from under its
            // gap down to the next row's top (the row spacing too), so the pieces
            // meet with no seam. Behind its content (the renderer puts it at the
            // bottom), never clicked. Its height from the row's own, never from two
            // scrolled tops: their difference moved by a float's rounding as the
            // list scrolled, which rebuilt the piece, and it flickered (decision 071).
            if (row.grouped) {
                bool joinsAbove = r > 0 && groupGoesOn(rows, r - 1), joinsBelow = groupGoesOn(rows, r);
                float above = sectionGap(row);
                float height = rowHeight - above + (joinsBelow ? t.rowSpacing : 0);
                Placed fill;
                fill.key = slot.name + "/" + rowName + "/group";
                fill.item = GroupFill{ .roundTop = !joinsAbove, .roundBottom = !joinsBelow };
                fill.frame = { background.x, y + above, background.width, std::max(0.0f, height) };
                fill.cornerRadius = std::min(t.groupRadius, fill.frame.width / 2);
                fill.list = list;
                fill.providerId = source.providerId;
                fill.activityId = source.activityId;
                fills.push_back(std::move(fill));
            }
            Rect content{};
            if (target.size() > first) {
                float left = target[first].frame.x, right = left;
                for (size_t i = first; i < target.size(); ++i) {
                    left = std::min(left, target[i].frame.x);
                    right = std::max(right, target[i].frame.x + target[i].frame.width);
                }
                content = { left, y, right - left, rowHeight };
            }
            contentSpans.push_back(content);

            // Click areas meet halfway between neighbours (no dead strips) and reach
            // half a gap past the row's ends and half the row spacing above and below.
            std::vector<Placed*> placed;
            for (size_t i = first; i < target.size(); ++i) placed.push_back(&target[i]);
            std::sort(placed.begin(), placed.end(), [](const Placed* a, const Placed* b) { return a->frame.x < b->frame.x; });
            for (size_t i = 0; i < placed.size(); ++i) {
                const Rect& f = placed[i]->frame;
                float left = i == 0 ? f.x - gap / 2 : (placed[i - 1]->frame.x + placed[i - 1]->frame.width + f.x) / 2;
                float right = i + 1 == placed.size() ? f.x + f.width + gap / 2 : (f.x + f.width + placed[i + 1]->frame.x) / 2;
                placed[i]->hitFrame = { left, y - t.rowSpacing / 2, right - left, rowHeight + t.rowSpacing };
            }
            // Row::leadingOpen: the whole pill is its leading items'. The last of them takes the pointer
            // to the pill's end, and what's beside it starts there: the pill never shuts under a pointer still on it.
            if (openEnd) {
                Placed* last = nullptr;
                for (Placed* p : placed)
                    if (p->frame.x < *openEnd) last = p; // sorted by x: the rightmost under the pill
                for (Placed* p : placed) {
                    Rect& hit = p->hitFrame;
                    float end = hit.x + hit.width;
                    if (p == last) hit.width = *openEnd - hit.x;
                    else if (p->frame.x >= *openEnd && hit.x < *openEnd) hit = { *openEnd, hit.y, std::max(0.0f, end - *openEnd), hit.height };
                }
            }
            // A list item: its button takes clicks anywhere across the row's
            // `items` (Row::clickAnywhere: a row of Settings). Edge items keep their own.
            std::size_t middle = row.items.size();
            bool editing = std::any_of(target.begin() + static_cast<std::ptrdiff_t>(first), target.end(),
                                       [](const Placed& p) { return std::holds_alternative<TextInput>(p.item); });
            if (row.clickAnywhere && middle > 0 && !editing) { // while its text is edited, clicks go to the field
                float left = target[first].hitFrame.x, right = left;
                for (std::size_t i = first; i < first + middle; ++i) {
                    left = std::min(left, target[i].hitFrame.x);
                    right = std::max(right, target[i].hitFrame.x + target[i].hitFrame.width);
                }
                if (row.listItem) left = std::min(left, background.x); // from the background's edge
                Rect whole{ left, y - t.rowSpacing / 2, right - left, rowHeight + t.rowSpacing };
                for (std::size_t i = first; i < first + middle; ++i)
                    if (std::holds_alternative<Button>(target[i].item) || std::holds_alternative<Switch>(target[i].item)) {
                        target[i].hitFrame = whole;
                        target[i].litByRow = row.listItem; // the lit row says it's clickable; a box inside it would double it
                    }
            }
            // A field in a list item (a window card's "Add task", decision 122): unfocused, the row's
            // background is its only one, and the whole row clicks into it; focused, a field with its
            // own box. Not one being edited in place: that keeps its box, showing what's changed.
            if (row.listItem)
                for (std::size_t i = first; i < target.size(); ++i)
                    if (auto* field = std::get_if<TextInput>(&target[i].item); field && !field->inPlace) {
                        target[i].litByRow = !field->focused || field->focusedIcon; // a row being written has no box either
                        target[i].hitFrame = { background.x, y, background.width, rowHeight };
                    }
            // Otherwise a list item's first and last items reach its edges: a
            // to-do's checkbox takes clicks from the row's very start (decision 043).
            else if (row.listItem && !placed.empty()) {
                Rect& front = placed.front()->hitFrame;
                Rect& back = placed.back()->hitFrame;
                float right = front.x + front.width;
                front.x = std::min(front.x, background.x), front.width = right - front.x;
                back.width = std::max(back.width, background.x + background.width - back.x);
            }
            // A hugging list item (a card's name and its delete, decision 123): lit, and pointed at,
            // from the row's start to just past its last item, not across the whole row.
            if (row.listItem && row.hug && target.size() > first) {
                float right = background.x;
                for (std::size_t i = first; i < target.size(); ++i) right = std::max(right, target[i].frame.x + target[i].frame.width);
                Rect lit{ background.x, background.y, std::min(background.width, right + t.listItemInset - background.x), background.height };
                for (std::size_t i = first; i < target.size(); ++i) {
                    Placed& p = target[i];
                    if (p.listRow) p.listRow->x = lit.x, p.listRow->width = lit.width;
                    float end = std::min(p.hitFrame.x + p.hitFrame.width, lit.x + lit.width);
                    p.hitFrame.x = std::max(p.hitFrame.x, lit.x);
                    p.hitFrame.width = std::max(0.0f, end - p.hitFrame.x);
                }
            }
            // In a list: only what's inside its window can be pointed at.
            if (list)
                for (std::size_t i = first; i < target.size(); ++i) {
                    target[i].hitFrame = clipped(target[i].hitFrame, list->viewport);
                    if (target[i].listRow) {
                        target[i].wholeRow = target[i].listRow;
                        target[i].listRow = clipped(*target[i].listRow, list->viewport);
                    }
                }
        }
        for (Placed& fill : fills) target.push_back(std::move(fill));
        return contentSpans;
    };

    // Two passes: natural spans first, then the real layout, where a matching
    // row takes its neighbour's span (above or below: either may come first).
    // The first also finds how tall wrapping texts are: their rows grow.
    std::vector<Placed> scratch;
    std::vector<Rect> spans = placeRows(scratch, nullptr);
    bool grew = false;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        float needed = wrapped[r] + listPadding(rows[r]) + sectionGap(rows[r]);
        if (needed > sizes.heights[r]) sizes.heights[r] = needed, grew = true;
    }
    if (grew) {
        plan = planRows(rows, sizes.heights, lists, &oneLine, slot.frame.height);
        contentTop = topOf(plan.height);
    }
    placeRows(out, &spans);
    return plan.height;
}

} // namespace

float slotHeight(const Slot& slot, Rect frame, const Source& source, const MeasureText& measure)
{
    std::vector<Placed> scratch;
    return layRows({ "", &slot, frame }, source, 0, Ms{ 0 }, scratch, measure);
}

void placeSlot(const SlotFrame& slot, const Source& source, float nestedRadius, Ms now, std::vector<Placed>& out,
               const MeasureText& measure)
{
    layRows(slot, source, nestedRadius, now, out, measure);
}

} // namespace cup
