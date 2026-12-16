#pragma once
// Updates from GitHub Releases (decision 036). A release build asks GitHub
// once a day (Host::wakeAt; the last check is kept in the store, so restarts
// don't add checks). A newer release is offered in Settings, with a dot in
// the accent on its gear (decision 152; no widget, card or alert of its own):
// Update and restart asks GitHub again and takes whatever release is latest
// now, not the one found earlier (decision 172), downloads its installer,
// checks its SHA-256 and runs it silently, which closes the island, replaces
// it and starts it again. Nothing
// installs without a click (TR §10) but a mandatory release (decision 041).
// Dev builds never check. Fetching, downloading and running are the app's
// (UpdateHooks), so this stays pure and is tested on Linux.

#include "core/provider.h"
#include "providers/update/check_failure.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cup {

struct UpdateHooks {
    std::string version; // the running build's (cup_version.h): only X.Y.Z checks
    // Asks GitHub for the latest release, then calls `done` on the UI thread:
    // the release, or why there's none (offline, rate-limited, bad reply).
    std::function<void(std::function<void(FetchResult)> done)> fetchLatest;
    // Downloads the offer's installer, checks it and starts it; the app then
    // quits. If that fails, calls `failed` on the UI thread with what to tell the user.
    std::function<void(const UpdateOffer&, std::function<void(std::string)> failed)> install;
};

enum class UpdateStage { Offered, Installing, Failed };

// An offer and how far it got, for Settings' "Update and restart" row (decision 037).
struct UpdateStatus {
    std::string version; // the offer's
    UpdateStage stage = UpdateStage::Offered;
    std::string problem; // Failed: why
    std::string page;    // its release's page, what's new in it; empty: none
    std::string download; // its installer, to download and run by hand when installing fails
    bool mandatory = false; // installs by itself at the next start (decision 041)
    bool operator==(const UpdateStatus&) const = default;
};

class UpdateProvider : public Provider {
public:
    explicit UpdateProvider(UpdateHooks hooks) : hooks_(std::move(hooks)) {}
    ~UpdateProvider() override { *alive_ = false; } // a check or download still running calls back into nothing

    const char* id() const override { return "system.update"; }
    void start(Host& host) override; // schedules the first check (none for a dev build)
    void stop() override;
    void onAction(const Action&) override {} // nothing of its own on screen: Settings has the buttons
    void onWake() override;                       // time for a check

    // "Check for updates" (Settings): checks now, then tells `reply` what it
    // found. `detail`: Available, the offer's version; Failed, why in a few
    // words (CheckFailure::why). A check already under way answers it too.
    // An offer is shown as after any check.
    using Reply = std::function<void(CheckOutcome, const std::string& detail)>;
    void checkNow(Reply reply);

    // Installs the offer: Settings' Update and restart (decisions 037, 152).
    // Asks GitHub first and installs the latest release as it is now, which
    // replaces the offer if another came out since (decision 172): withdrawn
    // if there's nothing to move to any more; the offer as found if GitHub
    // can't be asked. Nothing without an offer, or while installing.
    void install();

    // A newer release is offered and not installed yet. The service host
    // asks: this build's service installer isn't the latest release's then
    // (decision 190).
    bool offered() const { return offer_.has_value(); }

    // Told whenever the offer or its stage changes: nothing when there's no
    // offer (none yet, withdrawn, or stopped). Settings shows it.
    void onStatus(std::function<void(const std::optional<UpdateStatus>&)> listener);

    static constexpr const char* kPanelId = "system.update"; // its alerts' (a mandatory release installing)
    // Store keys: the wall-clock time (ms) of the last check that got an answer.
    static constexpr const char* kLastCheckKey = "last-check";
    // The offer, so it's still in Settings after a restart (decision 039): its
    // version, installer link, checksum, file name and page, a line each.
    static constexpr const char* kOfferKey = "offer";
    // Mandatory releases (decision 041): installed by itself at the next
    // start, at most kMandatoryTries times per version ("<version> <tries>").
    static constexpr const char* kMandatoryTriesKey = "mandatory-tries";
    static constexpr int kMandatoryTries = 3;

private:
    void check();
    void checked(const FetchResult& result);
    void answer(CheckOutcome outcome, const std::string& detail); // every waiting Reply
    void publish(); // the status, to whoever listens (Settings)
    UpdateStatus status() const; // the offer's, at its stage
    void withdraw(bool forget = true); // no offer any more; forget: and not after a restart either (not when just stopping)
    void restore();  // the saved offer, at start, if it's still another version than this build
    void installMandatory(); // a mandatory offer at start: installs it, up to kMandatoryTries times
    void download(); // the offer's installer, through hooks_.install: the check before it is done

    UpdateHooks hooks_;
    Host* host_ = nullptr;
    std::optional<Version> running_;
    std::optional<UpdateOffer> offer_;
    UpdateStage stage_ = UpdateStage::Offered;
    std::string problem_;
    bool checking_ = false;
    bool confirming_ = false; // installing: the check under way decides what (decision 172)
    bool announce_ = false;   // a mandatory install: its alert, once the check says which version
    std::vector<Reply> replies_;
    std::function<void(const std::optional<UpdateStatus>&)> listener_;
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true); // false once stopped: late callbacks do nothing
};

} // namespace cup
