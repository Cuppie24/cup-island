// Windows that are apps of their own (decision 198): which windows, what a
// launch asks for, and that opening one is its provider's own button.

#include "expect.h"
#include "providers/own_apps.h"
#include "providers/pomodoro/pomodoro_provider.h"
#include "providers/provider_registry.h"

#include <set>

namespace cup::test {

void runOwnAppTests()
{
    const OwnApp* productivity = ownAppOf({ "pomodoro", PomodoroProvider::kWindowId });
    expect(productivity && productivity->name == "Productivity" && productivity->appUserModelId == "CupIsland.Productivity",
           "the Pomodoro window is Productivity, an app of its own");
    expect(!ownAppOf({ "system.settings", "settings" }), "Settings' window stays Cup Island's");

    std::set<std::string> ids;
    for (const OwnApp& app : ownApps()) {
        ids.insert(app.appUserModelId);
        expect(app.appUserModelId != kIslandAppUserModelId && app.appUserModelId.size() <= 128 &&
                   app.appUserModelId.find(' ') == std::string::npos,
               "an app's ID is its own, and one Windows accepts (no spaces, 128 at most)");
    }
    expect(ids.size() == ownApps().size(), "no two apps share an ID");

    expect(launchedApp({ "--app", "productivity" }) == productivity, "--app productivity asks for Productivity");
    expect(!launchedApp({}), "no arguments: the island alone");
    expect(!launchedApp({ "--app" }), "--app with nothing after it: the island alone");
    expect(!launchedApp({ "--app", "later" }), "an app this version doesn't know: the island alone");

    // Opening it is the window's own button: the window opens, as from the card.
    Ms now{ 0 };
    ProviderRegistry registry{ [](const Event&, const char*) {}, [&] { return now; } };
    registry.add(std::make_unique<PomodoroProvider>());
    registry.start("pomodoro");
    registry.route(openingOf(*productivity));
    expect(registry.windows().open.size() == 1 && registry.windows().open[0].key == productivity->window,
           "launched as Productivity: the timer's window opens");
    expect(!registry.windows().open.empty() && registry.windows().open[0].content.title == "Productivity", "...titled with the app's name (the taskbar's)");
    now = Ms{ 60'000 };
    registry.route(openingOf(*productivity));
    expect(registry.windows().open.size() == 1, "launched again while it's open: raised, not a second");
}

} // namespace cup::test
