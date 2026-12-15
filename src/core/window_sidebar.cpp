#include "core/window_sidebar.h"

#include "core/slot_layout.h"
#include "core/tokens.h"
#include "core/window_page.h"

#include <algorithm>
#include <cmath>

namespace cup {

float placeSidebar(WindowScene& s, const OpenWindow& w, float bar, float x, float width, Ms now, const MeasureText& measure)
{
    const Tokens& t = tokens();
    const auto& pages = w.content.pages;
    Source source{ .providerId = w.key.providerId };
    bool rail = w.content.rail;
    float left = width;
    if (!w.content.centred || rail) s.sidebar = Rect{ x, bar, left, std::max(0.0f, s.size.y - bar) }; // centred: on the pane's surface
    s.rail = rail;
    float inset = t.windowSidebarInset, entryWidth = rail ? std::min(t.windowNavHeight, left - 2 * inset) : std::max(0.0f, left - 2 * inset);
    float entryX = x + (rail ? std::round((left - entryWidth) / 2) : inset);
    float top = bar + inset;
    if (w.content.collapsible) {
        float headTop = std::round(bar - t.windowHeadingLift), head = std::round(t.windowHeadingHeight), toggle = std::round(t.smallButtonSize); // whole pixels: its glyph drawn crisp (decision 211)
        // The toggle a slot of its own, so it glides between its two places as the sidebar collapses (decision 206);
        // as bright and as big as the pages' icons under it (decision 202), on the heading's middle.
        Slot button = { row({ Button{ .glyph = Glyph::Sidebar, .actionId = kWindowSidebar, .compact = true, .iconInk = true } }, Align::Center) };
        float toggleX = rail ? x + std::round((left - toggle) / 2) : x + left - inset - toggle;
        float toggleY = std::round(headTop + (head - toggle) / 2 + t.windowHeadingToggleNudge);
        placeSlot({ "side.toggle", &button, { toggleX, toggleY, toggle, toggle }, true }, source, toggle / 2, now, s.sidebarItems, measure);
        if (!rail) {
            Slot heading = windowStyled({ row({ Text{ .value = w.content.title, .style = TextStyle::Title } }) });
            placeSlot({ "side", &heading, { x + inset + 10, headTop, std::max(0.0f, toggleX - x - inset - 10), head } }, source, 0, now, s.sidebarItems,
                      measure);
        }
        top = headTop + head;
    } else if (!rail) {
        Slot header = windowStyled({ row({ Text{ .value = w.content.title, .style = TextStyle::Title } }) });
        placeSlot({ "side", &header, { x + inset + 10, bar, std::max(0.0f, left - 2 * inset - 10), t.windowSidebarHeader } }, source, 0, now,
                  s.sidebarItems, measure);
        top = bar + t.windowSidebarHeader;
    }
    std::size_t atFoot = static_cast<std::size_t>(std::count_if(pages.begin(), pages.end(), [](const WindowPage& p) { return p.atFoot; }));
    float foot = s.size.y - inset - static_cast<float>(atFoot) * (t.windowNavHeight + 4) + 4;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        const WindowPage& page = pages[i];
        float& y = page.atFoot ? foot : top;
        Rect entry{ entryX, std::round(y), entryWidth, t.windowNavHeight };
        s.nav.push_back({ entry, page.id, page.id == w.page, page.badge || page.badgeAccent, page.badgeAccent });
        y += t.windowNavHeight + 4;
        if (w.content.collapsible) { // as the canvas has them (decision 206): the icon windowNavPadding in, the name windowNavGap after it
            // On whole pixels (decision 211): the icon's box, and so its glyph, not resampled.
            float icon = std::ceil(t.iconSize), iconX = std::round(rail ? entry.x + (entry.width - icon) / 2 : entry.x + t.windowNavPadding);
            Slot glyph = { row({ Icon{ .glyph = page.glyph, .designSize = true } }, Align::Center) }; // crisp (decision 211)
            placeSlot({ "nav" + std::to_string(i), &glyph, { iconX, entry.y, icon, entry.height } }, source, 0, now, s.sidebarItems, measure);
            if (!rail) {
                float nameX = std::round(iconX + icon + t.windowNavGap);
                Slot name = windowStyled({ row({ Text{ page.title } }) });
                placeSlot({ "nav" + std::to_string(i) + ".name", &name, { nameX, entry.y, std::max(0.0f, entry.x + entry.width - nameX), entry.height } },
                          source, 0, now, s.sidebarItems, measure);
            }
            continue;
        }
        Row one{ .items = { Icon{ page.glyph } }, .align = rail ? Align::Center : Align::Start, .inset = !rail };
        if (!rail) one.items.push_back(Text{ page.title });
        Slot slot = windowStyled({ one });
        placeSlot({ "nav" + std::to_string(i), &slot, entry, rail }, source, t.windowNavRadius, now, s.sidebarItems, measure);
    }
    return x + left;
}

} // namespace cup
