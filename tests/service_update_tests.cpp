// Asking the service to update, as a user's log showed it going wrong
// (decision 190): a busy answer isn't a try, and a service isn't asked while
// the app itself is behind the latest release.

#include "core/tokens.h"
#include "expect.h"
#include "indexer/protocol.h"
#include "panel_host.h"
#include "providers/service_host.h"

namespace cup::test {
namespace {

using Replied = std::function<void(ServiceReply)>;

// A release app beside a running, older service; the test answers what it's asked.
struct Asking {
    PanelHost host;
    std::function<void(ServiceProbe)> probed;
    std::vector<Replied> replies; // one per service.update sent
    std::vector<std::string> lines;
    bool behind = false;
    ServiceHost provider{ ServiceHostHooks{ .appVersion = "0.8.0",
                                            .installerBundled = true,
                                            .installerPath = "C:\\Program\\CupIsland-Index-Setup.exe",
                                            .appBehind = [this] { return behind; },
                                            .probe = [this](std::function<void(ServiceProbe)> p) { probed = std::move(p); },
                                            .runInstaller = [](std::function<void(bool)>) {},
                                            .send = [this](std::string, Replied r) { replies.push_back(std::move(r)); },
                                            .log = [this](const std::string& line) { lines.push_back(line); } } };

    // The next look (the first: searchSetupDelay after start) finds it still old.
    void look()
    {
        if (!host.wake) provider.start(host);
        host.clock = *host.wake;
        provider.onWake();
        probed({ ServiceProbe::State::Running, "0.7.9" });
    }
    void answer(indexer::UpdateAnswer a) { replies.back()({ ServiceReply::Problem::None, indexer::encodeUpdate(1, a) }); }
};

} // namespace

void runServiceUpdateTests()
{
    using Step = ServiceHost::Step;
    const Ms retry = tokens().serviceUpdateRetry;
    {
        // 0.16.3 asked a minute before it updated itself, so the service was busy when 0.16.4 asked.
        Asking s;
        s.look();
        s.answer(indexer::UpdateAnswer::Busy);
        expect(s.host.wake == s.host.clock + retry, "busy: looked at again after the first wait");
        s.look();
        expect(s.replies.size() == 2 && s.host.wake == s.host.clock + retry, "and asked as if for the first time: busy isn't a try");
        expect(!s.lines.empty() && s.lines.back().find("try 1 of") != std::string::npos, "which the log says too");
        s.answer(indexer::UpdateAnswer::Failed);
        s.look();
        expect(s.host.wake == s.host.clock + retry * 2, "a failed one is a try");
        s.replies.back()({ ServiceReply::Problem::NoAnswer, "" });
        s.look();
        expect(s.host.wake == s.host.clock + retry * 4, "and so is one with no answer");
    }
    {
        // A service that only ever says busy is still given up on.
        Asking s;
        s.look();
        for (int i = 0; i < 40 && s.host.wake; ++i) {
            s.answer(indexer::UpdateAnswer::Busy);
            s.look();
        }
        expect(s.provider.step() == Step::UpdateFailed && s.replies.size() == 2 * tokens().serviceUpdateTries,
               "only serviceUpdateTries busy answers go uncounted");
    }
    {
        // A newer app is offered: this one's installer isn't the latest release's, the only one the service takes.
        Asking s;
        s.behind = true;
        s.look();
        expect(s.replies.empty() && s.provider.step() == Step::AppBehind && !s.host.wake && s.host.published.empty(),
               "the app itself is behind: the service isn't asked, and nothing says it's stuck");
        expect(s.lines.size() == 1 && s.lines[0].find("a newer app is offered") != std::string::npos, "the log says why");
        Asking current;
        current.look();
        expect(current.replies.size() == 1 && current.provider.step() == Step::Updating, "no newer app: asked as ever");
    }
}

} // namespace cup::test
