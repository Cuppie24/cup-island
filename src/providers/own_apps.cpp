#include "providers/own_apps.h"

#include "providers/pomodoro/pomodoro_card.h"

namespace cup {

const std::vector<OwnApp>& ownApps()
{
    // Productivity is the Pomodoro window: the timer, its tasks, statistics.
    static const std::vector<OwnApp> apps{
        { .id = "productivity",
          .name = "Productivity",
          .appUserModelId = "CupIsland.Productivity",
          .iconResource = 2,
          .window = { "pomodoro", kPomodoroWindowId },
          .openActivity = kPomodoroPanelId,
          .openAction = pomodoro_action::kOpenWindow },
    };
    return apps;
}

const OwnApp* ownAppOf(const WindowKey& window)
{
    for (const OwnApp& app : ownApps())
        if (app.window == window) return &app;
    return nullptr;
}

const OwnApp* launchedApp(const std::vector<std::string>& args)
{
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] != "--app") continue;
        for (const OwnApp& app : ownApps())
            if (app.id == args[i + 1]) return &app;
        return nullptr; // an app from a newer version: the island alone
    }
    return nullptr;
}

Action openingOf(const OwnApp& app) { return { .providerId = app.window.providerId, .activityId = app.openActivity, .actionId = app.openAction }; }

} // namespace cup
