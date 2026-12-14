#include "core/island_tint.h"

#include "core/tokens.h"

namespace cup {
namespace {
// The small island: the resting pill and its bubble (decision 192).
bool isSmall(Mode m) { return m == Mode::Compact || m == Mode::Split; }
} // namespace

WantedTint wantedTint(const IslandState& state, bool inSmallIsland)
{
    if (!inSmallIsland && isSmall(mode(state))) return {};
    for (const Activity& activity : state.activities)
        if (activity.content.tint || activity.content.tintComing) return { activity.content.tint, activity.content.tintComing };
    return {};
}

bool recolourWithMorph(Mode before, Mode after, bool inSmallIsland) { return !inSmallIsland && isSmall(before) != isSmall(after); }

IslandTint nextTint(IslandTint tint, const WantedTint& wanted, Ms now)
{
    if (wanted.tint) return { wanted.tint, std::nullopt };
    if (!tint.shown || !wanted.coming) return {}; // paused, gone, switched off: the theme now
    if (!tint.clearAt) tint.clearAt = now + tokens().coverTintLinger;
    if (now >= *tint.clearAt) return {};
    return tint;
}

std::optional<Ms> tintDeadline(const IslandTint& tint) { return tint.clearAt; }

} // namespace cup
