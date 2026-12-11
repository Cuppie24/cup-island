#pragma once
// The host's side of Cup Island's service (decisions 076, 078): the one part
// of the island that may set it up, update it and talk to it. Providers reach
// it only through Host::callService, which the registry checks against their
// grants and hands to call() here.
//   - searchSetupDelay after start it looks for the service: missing, it
//     runs the installer bundled beside the app (one UAC prompt, said first;
//     refused, not asked again until the app's next version); running an
//     older or other release, it sends service.update, silently. Not while
//     a newer app is offered: the service takes only the latest release's
//     installer, and this app's copy is an older one's (decision 190).
//   - call() carries a provider's request over the pipe; "not installed"
//     is answered at once once that's known.
//   - still old after serviceUpdateTries requests, each waited for twice as
//     long as the one before (hours in all: GitHub turns the service away
//     for an hour at a time): a page-row icon and card say so, with a
//     Download button for the latest release (its installer updates the
//     service too), and an alert once per app version.
// Nothing for a dev build, or without a bundled installer (calls still go
// through, to a service run by hand). Shows nothing: no icon, no setting.
// The pipe, Windows and the installer are the app's (ServiceHostHooks), so
// this is pure and tested on Linux.

#include "core/provider.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace cup {

// What the app found out about the service.
struct ServiceProbe {
    enum class State {
        Missing,  // not installed
        Stopped,  // installed but not answering (stopped, starting, crashed: Windows restarts it)
        Running,  // answered index.status
    };
    State state = State::Missing;
    std::string version; // Running: the service's own ("0.8.0")
};

struct ServiceHostHooks {
    std::string appVersion;        // cup_version.h: only an X.Y.Z build sets anything up
    bool installerBundled = false; // CupIsland-Index-Setup.exe is beside the app
    // ...its path (UTF-8), sent with service.update: the service updates from
    // it when it's the release's (decision 081). Empty: it downloads its own.
    std::string installerPath;
    // A newer app is offered and not installed yet (UpdateProvider): the
    // bundled installer isn't the latest release's, so the service is asked
    // only once the app has updated (decision 190). Unset: never.
    std::function<bool()> appBehind;
    // Asks Windows and the service; `done` on the UI thread.
    std::function<void(std::function<void(ServiceProbe)> done)> probe;
    // Starts the bundled installer; Windows asks the user first (so this
    // runs off the UI thread). `done` on the UI thread: false if it couldn't
    // start or was refused.
    std::function<void(std::function<void(bool started)> done)> runInstaller;
    // Sends one JSON-RPC request to the installed service (and only it:
    // index_client checks the pipe's server); `done` on the UI thread.
    std::function<void(std::string request, std::function<void(ServiceReply)> done)> send;
    // A line for the app's log: what it found and did, so a stuck update can be reported.
    std::function<void(const std::string&)> log;
    std::function<void(const std::string& url)> openPage; // in the browser: the download, when it's stuck
};

namespace service_action {
inline constexpr const char* kDownload = "service.download"; // its card's button: the release page
} // namespace service_action

class ServiceHost : public Provider {
public:
    explicit ServiceHost(ServiceHostHooks hooks) : hooks_(std::move(hooks)) {}
    ~ServiceHost() override { *alive_ = false; } // answers still on their way call into nothing

    static constexpr const char* kId = "system.service";
    static constexpr const char* kAskedKey = "asked-for"; // the app version that last set it up
    static constexpr const char* kStuckKey = "stuck-at";  // the app version it last couldn't follow
    static constexpr const char* kPanelId = "system.service.stuck";

    const char* id() const override { return kId; }
    void start(Host& host) override;
    void stop() override;
    void onAction(const Action& action) override; // Download
    void onWake() override;

    // A provider's Host::callService, already checked against its grants.
    void call(const std::string& method, const std::string& params, std::function<void(ServiceReply)> done);

    // For tests and the log: what the last look led to.
    enum class Step { None, Waiting, Installing, NotInstalled, AppBehind, Updating, UpToDate, UpdateFailed };
    Step step() const { return step_; }

private:
    void found(const ServiceProbe& probe);
    void answered(const ServiceReply& reply); // what service.update got
    void log(const std::string& line);
    void showStuck(const std::string& serviceVersion); // a page-row icon and card with the download (and an alert, once per version)

    ServiceHostHooks hooks_;
    Host* host_ = nullptr;
    Step step_ = Step::None;
    bool missing_ = false; // the last look found no service
    std::size_t updateAsks_ = 0; // service.update sent this start, but for those it was too busy to look at
    std::size_t busyAnswers_ = 0; // ...which is this many
    std::int64_t nextId_ = 1;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace cup
