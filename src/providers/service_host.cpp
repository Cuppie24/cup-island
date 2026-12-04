#include "providers/service_host.h"

#include "core/tokens.h"
#include "indexer/protocol.h"
#include "providers/update/release.h"

#include <algorithm>

namespace cup {
namespace {

Alert settingUpAlert()
{
    return { .content = { .label = "Setting up file search",
                          .alertLeading = { row({ Icon{ Glyph::Download } }) },
                          .alertCenter = { row({ Text{ "Setting up file search", TextStyle::Title } }),
                                           row({ Text{ "Windows will ask for permission", TextStyle::Caption } }) } },
             .coalesceKey = "search-setup" };
}

// How long after the nth request the service is looked at again: twice as
// long each time, so the tries span hours. What stops a service that can
// update is mostly GitHub turning it away, for up to an hour (decision 190).
Ms retryAfter(std::size_t asks)
{
    const Tokens& t = tokens();
    Ms wait = t.serviceUpdateRetry;
    for (std::size_t i = 1; i < asks && wait < t.serviceUpdateRetryMax; ++i) wait *= 2;
    return std::min(wait, std::max(t.serviceUpdateRetryMax, t.serviceUpdateRetry));
}

} // namespace

void ServiceHost::showStuck(const std::string& serviceVersion)
{
    // Cup Island's own installer brings the service too, and runs its setup.
    std::string caption = "Still " + serviceVersion + ": it couldn't update by itself";
    Content c{
        .label = "File search needs an update",
        .card = CardLayout::Centred,
        .badge = true,
        .expandedCenter = { row({ Text{ .value = "File search needs an update", .style = TextStyle::Title, .centred = true } }),
                            row({ Text{ .value = caption, .style = TextStyle::Caption, .centred = true } }),
                            row({ Button{ .actionId = service_action::kDownload, .label = "Download the installer" } }, Align::Center) },
    };
    host_->publishPanel({ .id = kPanelId, .content = std::move(c), .icon = Glyph::Warning });
    if (host_->load(kStuckKey) == hooks_.appVersion) return; // said once for this version: its page-row icon stays
    host_->save(kStuckKey, hooks_.appVersion);
    host_->postAlert({ .activityId = kPanelId, // a click opens the card
                       .content = { .label = "File search needs an update",
                                    .alertLeading = { row({ Icon{ Glyph::Warning } }) },
                                    .alertCenter = { row({ Text{ "File search needs an update", TextStyle::Title } }),
                                                     row({ Text{ "Click to download the installer", TextStyle::Caption } }) } },
                       .coalesceKey = "service-stuck" });
}

void ServiceHost::onAction(const Action& action)
{
    if (action.actionId == service_action::kDownload && hooks_.openPage) hooks_.openPage(kLatestReleasePage);
}

void ServiceHost::start(Host& host)
{
    host_ = &host;
    // A dev build, or no installer to run: nothing to set up, and a dev
    // build's service (run by hand) isn't ours to update. Calls still work.
    if (!parseVersion(hooks_.appVersion) || !hooks_.installerBundled) return;
    step_ = Step::Waiting;
    host.wakeAt(host.now() + tokens().searchSetupDelay);
}

void ServiceHost::stop()
{
    if (host_) host_->wakeAt(std::nullopt);
}

void ServiceHost::onWake()
{
    host_->wakeAt(std::nullopt); // once per start, unless an update asks to look again
    hooks_.probe([this, alive = alive_](ServiceProbe probe) {
        if (*alive) found(probe);
    });
}

void ServiceHost::call(const std::string& method, const std::string& params, std::function<void(ServiceReply)> done)
{
    if (missing_) {
        done({ ServiceReply::Problem::NotInstalled, {} });
        return;
    }
    hooks_.send(indexer::encodeCall(nextId_++, method, params), [alive = alive_, done = std::move(done)](ServiceReply reply) {
        if (*alive) done(std::move(reply));
    });
}

void ServiceHost::log(const std::string& line)
{
    if (hooks_.log) hooks_.log(line);
}

void ServiceHost::found(const ServiceProbe& probe)
{
    missing_ = probe.state == ServiceProbe::State::Missing;
    switch (probe.state) {
    case ServiceProbe::State::Missing:
        // Once per app version: a refused prompt isn't repeated at every
        // start, only after the next update (decision 076).
        if (host_->load(kAskedKey) == hooks_.appVersion) {
            step_ = Step::NotInstalled;
            return;
        }
        host_->save(kAskedKey, hooks_.appVersion);
        host_->postAlert(settingUpAlert());
        step_ = Step::Installing;
        hooks_.runInstaller([this, alive = alive_](bool started) {
            if (!*alive) return;
            if (started) missing_ = false; // it's on its way: let calls try
            else step_ = Step::NotInstalled;
        });
        return;
    case ServiceProbe::State::Stopped:
        step_ = Step::None; // Windows restarts it; nothing for the app to do
        return;
    case ServiceProbe::State::Running: {
        auto service = parseVersion(probe.version);
        auto app = parseVersion(hooks_.appVersion);
        // A release app asks whenever the versions differ, a dev-built service
        // included: the pipe is the installed service's (index_client checks),
        // so it was installed, and follows releases like any other. One run by
        // hand (--console) never answers here. (It used to be left alone, so a
        // service installed from a local build never moved to a release.)
        if (!app || (service && !movesTo(*service, *app))) {
            step_ = Step::UpToDate;
            host_->removePanel(kPanelId); // it caught up (by hand, or at last by itself)
            return;
        }
        if (hooks_.appBehind && hooks_.appBehind()) {
            // The service installs only the latest release's installer, and
            // this app brings an older one's: it would start, find the wrong
            // file, and take no other request for ten minutes, the updated
            // app's included (decision 190). That app asks, at its start.
            if (step_ != Step::AppBehind)
                log("service: " + probe.version + ", the app is " + hooks_.appVersion +
                    " and a newer app is offered: the service is asked once the app has updated");
            step_ = Step::AppBehind;
            return;
        }
        if (updateAsks_ >= tokens().serviceUpdateTries) {
            step_ = Step::UpdateFailed;
            log("service: still " + probe.version + " after " + std::to_string(updateAsks_) +
                " update requests; asking the user to run the installer (its own log says why)");
            showStuck(probe.version);
            return;
        }
        ++updateAsks_;
        step_ = Step::Updating;
        log("service: " + probe.version + ", the app is " + hooks_.appVersion + ": asking it to update (try " +
            std::to_string(updateAsks_) + " of " + std::to_string(tokens().serviceUpdateTries) + ")");
        // The app logs the answer (service_link); only "busy" changes what's done here.
        hooks_.send(indexer::encodeUpdateRequest(nextId_++, hooks_.installerPath), [this, alive = alive_](ServiceReply reply) {
            if (*alive) answered(reply);
        });
        host_->wakeAt(host_->now() + retryAfter(updateAsks_)); // then look again: did it change?
        return;
    }
    }
}

void ServiceHost::answered(const ServiceReply& reply)
{
    auto response = reply.problem == ServiceReply::Problem::None ? indexer::parseResponse(reply.body) : std::nullopt;
    // Busy: it took a request in its last ten minutes (from the app as it
    // was before it updated itself, say) and didn't look at this one. So it
    // isn't a try: it used to count, and a third of the tries went on it
    // (decision 190). Only so many times, in case a service says nothing else.
    if (!response || response->update != indexer::UpdateAnswer::Busy) return;
    if (step_ != Step::Updating || updateAsks_ == 0 || busyAnswers_ >= tokens().serviceUpdateTries) return;
    --updateAsks_;
    ++busyAnswers_;
}

} // namespace cup
