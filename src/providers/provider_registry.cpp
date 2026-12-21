#include "providers/provider_registry.h"

#include "core/dialog.h"

#include <algorithm>
#include <charconv>

#include "providers/file_store.h"

namespace cup {

class ProviderRegistry::Handle : public Host {
public:
    Handle(ProviderRegistry& registry, std::string providerId) : registry_(registry), providerId_(std::move(providerId)) {}

    void startActivity(Activity activity) override
    {
        activity.providerId = providerId_;
        registry_.dispatch_(ActivityStarted{ std::move(activity) }, providerId_.c_str());
    }

    void endActivity(const std::string& activityId) override
    {
        registry_.dispatch_(ActivityEnded{ activityId }, providerId_.c_str());
    }

    void postAlert(Alert alert) override
    {
        alert.providerId = providerId_;
        registry_.dispatch_(AlertPosted{ std::move(alert) }, providerId_.c_str());
    }

    Ms now() const override { return registry_.clock_(); }
    Ms utcOffset() const override { return registry_.store_.utcOffset ? registry_.store_.utcOffset() : Ms{ 0 }; }

    void publishPanel(Panel panel) override
    {
        panel.providerId = providerId_;
        registry_.dispatch_(PanelPublished{ std::move(panel) }, providerId_.c_str());
    }

    void removePanel(const std::string& panelId) override
    {
        registry_.dispatch_(PanelRemoved{ panelId }, providerId_.c_str());
    }

    void ask(Dialog dialog) override
    {
        dialog.providerId = providerId_;
        if (!dialog.windowId.empty()) { // a modal over its window, not a card (decision 122)
            WindowKey key{ providerId_, dialog.windowId };
            if (showWindowDialog(registry_.windows_, key, std::move(dialog))) registry_.windowsChanged();
            return;
        }
        registry_.dispatch_(DialogShown{ std::move(dialog) }, providerId_.c_str());
    }

    void toast(Toast toast) override
    {
        toast.providerId = providerId_;
        if (!toast.windowId.empty()) { // over its window, not a card (decision 121)
            WindowKey key{ providerId_, toast.windowId };
            registry_.postWindowToast(key, std::move(toast));
            return;
        }
        registry_.dispatch_(ToastShown{ std::move(toast) }, providerId_.c_str());
    }

    void closeCard(const std::string& activityId) override
    {
        registry_.dispatch_(CardCloseRequested{ activityId }, providerId_.c_str());
    }

    void reveal(const std::string& activityId, const std::string& list, std::size_t row) override
    {
        registry_.dispatch_(ListRevealed{ activityId, list, row }, providerId_.c_str());
    }

    void centre(const std::string& activityId, const std::string& list, std::size_t row) override
    {
        registry_.dispatch_(ListRevealed{ activityId, list, row, false, true }, providerId_.c_str());
    }

    void follow(const std::string& activityId, const std::string& list, std::size_t row) override
    {
        registry_.dispatch_(ListRevealed{ activityId, list, row, true }, providerId_.c_str());
    }

    void wakeAt(std::optional<Ms> at) override
    {
        Entry* e = registry_.find(providerId_);
        if (!e || e->wake == at) return;
        e->wake = at;
        if (registry_.wakesChanged_) registry_.wakesChanged_();
    }

    std::string load(const std::string& key) const override
    {
        if (!validStoreKey(key)) return {};
        if (registry_.store_.load) return registry_.store_.load(providerId_, key);
        auto it = registry_.memory_.find(providerId_ + "/" + key);
        return it == registry_.memory_.end() ? std::string() : it->second;
    }

    void save(const std::string& key, const std::string& text) override
    {
        if (!validStoreKey(key)) return;
        if (registry_.store_.save) registry_.store_.save(providerId_, key, text);
        else registry_.memory_[providerId_ + "/" + key] = text;
    }

    WindowOpen openWindow(const WindowSpec& spec, WindowContent content) override
    {
        WindowOpen result = cup::openWindow(registry_.windows_, providerId_, spec, std::move(content), registry_.clock_());
        if (result == WindowOpen::Opened || result == WindowOpen::Raised) registry_.windowsChanged();
        return result;
    }

    void updateWindow(const std::string& windowId, WindowContent content) override
    {
        if (cup::updateWindow(registry_.windows_, { providerId_, windowId }, std::move(content))) registry_.windowsChanged();
    }

    void closeWindow(const std::string& windowId) override
    {
        if (cup::closeWindow(registry_.windows_, { providerId_, windowId })) registry_.windowsChanged();
    }

    Ms wallClock() const override { return registry_.store_.wallClock ? registry_.store_.wallClock() : registry_.clock_(); }

    void callService(const std::string& method, const std::string& params, std::function<void(ServiceReply)> done) override
    {
        std::string module = method.substr(0, method.find('.'));
        bool allowed = method.find('.') != std::string::npos && module != kCommandsGrant && // the host's, not the service's
                       registry_.granted(providerId_, module);
        if (!allowed) {
            done({ ServiceReply::Problem::NotAllowed, {} });
            return;
        }
        if (!registry_.serviceCaller_) {
            done({ ServiceReply::Problem::NotInstalled, {} });
            return;
        }
        // An answer for a provider that has since stopped goes nowhere.
        registry_.serviceCaller_(method, params, [this, done = std::move(done)](ServiceReply reply) {
            if (registry_.isRunning(providerId_)) done(std::move(reply));
        });
    }

    void publishCommands(std::vector<CommandSpec> commands) override
    {
        cup::publishCommands(registry_.commands_, providerId_, std::move(commands));
    }

    std::vector<PublishedCommand> listCommands() const override
    {
        if (!registry_.granted(providerId_, kCommandsGrant)) return {};
        return cup::listCommands(registry_.commands_, providerId_);
    }

    CommandRun runCommand(const std::string& providerId, const std::string& commandId) override
    {
        if (!registry_.granted(providerId_, kCommandsGrant)) return CommandRun::NotAllowed;
        CommandRun run = cup::runCommand(registry_.commands_, registry_.windows_, providerId_, providerId, commandId, registry_.clock_());
        if (run != CommandRun::Ran) return run;
        // Copied first: the owner may publish a new list while it handles it.
        const CommandSpec* spec = findCommand(registry_.commands_, providerId, commandId);
        Action action{ providerId, spec->activityId, spec->id };
        registry_.route(action); // the owner's own action, as its button sends it
        return run;
    }

private:
    ProviderRegistry& registry_;
    std::string providerId_;
};

ProviderRegistry::ProviderRegistry(Dispatch dispatch, Clock clock, Store store)
    : dispatch_(std::move(dispatch)), clock_(std::move(clock)), store_(std::move(store))
{
}

ProviderRegistry::~ProviderRegistry()
{
    for (auto& entry : entries_)
        if (entry.running) entry.provider->stop();
}

void ProviderRegistry::grant(const std::string& providerId, const std::string& module)
{
    grants_[providerId].push_back(module);
}

void ProviderRegistry::add(std::unique_ptr<Provider> provider)
{
    auto host = std::make_unique<Handle>(*this, provider->id());
    entries_.push_back({ std::move(provider), std::move(host), false });
}

void ProviderRegistry::start(const std::string& providerId)
{
    if (Entry* e = find(providerId); e && !e->running) {
        e->running = true;
        e->provider->start(*e->host);
    }
}

void ProviderRegistry::stop(const std::string& providerId)
{
    if (Entry* e = find(providerId); e && e->running) {
        e->running = false;
        e->wake.reset();
        e->provider->stop();
        removeCommands(commands_, providerId); // nothing runs on a stopped provider
        if (!closeProviderWindows(windows_, providerId).empty()) windowsChanged(); // its windows go with it
    }
}

bool ProviderRegistry::isRunning(const std::string& providerId) const
{
    const Entry* e = find(providerId);
    return e && e->running;
}

void ProviderRegistry::hover(const Action& what, bool over)
{
    if (Entry* e = find(what.providerId); e && e->running) e->provider->onHover(what, over);
}

void ProviderRegistry::listScrolled(const std::string& providerId, const std::string& activityId, const std::string& list)
{
    if (Entry* e = find(providerId); e && e->running) e->provider->onListScrolled(activityId, list);
}

void ProviderRegistry::route(const Action& action)
{
    Entry* e = find(action.providerId);
    if (!e || !e->running) return;
    // A click from a window closed meanwhile goes nowhere (decision 104).
    if (!action.windowId.empty() && !findWindow(windows_, { action.providerId, action.windowId })) return;
    userActed(windows_, action.providerId, clock_()); // it may open a window now
    // A window's question answered (decision 122): its buttons are the host's, so only the
    // confirm button's action reaches the provider, as the island's dialog does (decision 020),
    // and a cancel only if the question named one (decision 194).
    // Its second answer goes the same way, and either carries the choice picked as Action::value (decision 197).
    bool second = action.actionId == kDialogSecond;
    if (!action.windowId.empty() && (action.actionId == kDialogConfirm || action.actionId == kDialogCancel || second)) {
        WindowKey key{ action.providerId, action.windowId };
        auto answered = answerWindowDialog(windows_, key, second ? DialogAnswer::Second
                                                          : action.actionId == kDialogConfirm ? DialogAnswer::Confirm : DialogAnswer::Cancel);
        windowsChanged();
        if (!answered) return;
        Action answer = action;
        answer.actionId = answered->action;
        answer.value = static_cast<float>(answered->chosen);
        e->provider->onAction(answer);
        return;
    }
    // One of its choices picked (decision 197): the host's, the question stays; the provider hears nothing yet.
    if (!action.windowId.empty() && action.actionId.rfind(kDialogChoice, 0) == 0) {
        std::size_t choice = 0;
        const std::string& id = action.actionId;
        auto [end, error] = std::from_chars(id.data() + std::char_traits<char>::length(kDialogChoice), id.data() + id.size(), choice);
        if (error == std::errc{} && end == id.data() + id.size() && chooseInWindowDialog(windows_, { action.providerId, action.windowId }, choice))
            windowsChanged();
        return;
    }
    // A window's toast answered (its Undo): it goes, as a card's does (decision 121).
    if (!action.windowId.empty() && answerWindowToast(windows_, { action.providerId, action.windowId }, action.actionId)) windowsChanged();
    e->provider->onAction(action);
}

void ProviderRegistry::closeWindowToast(const WindowKey& key, std::uint64_t id)
{
    if (cup::closeWindowToast(windows_, key, id)) windowsChanged();
}

void ProviderRegistry::postWindowToast(const WindowKey& key, Toast toast)
{
    toast.providerId = key.providerId;
    toast.windowId = key.windowId;
    if (showWindowToast(windows_, key, std::move(toast), clock_())) windowsChanged();
}

void ProviderRegistry::holdWindowToast(const WindowKey& key, std::uint64_t id, bool held, Ms now)
{
    if (cup::holdWindowToast(windows_, key, id, held, now)) windowsChanged();
}

void ProviderRegistry::expireWindowToasts(Ms now)
{
    if (cup::expireWindowToasts(windows_, now)) windowsChanged();
}

void ProviderRegistry::cardClosed(const ShownCard& card)
{
    if (Entry* e = find(card.providerId); e && e->running) e->provider->onCardClosed(card.activityId);
}

void ProviderRegistry::cardShown(const ShownCard& card)
{
    Entry* e = find(card.providerId);
    if (!e || !e->running) return;
    userActed(windows_, card.providerId, clock_()); // the user opened its card
    e->provider->onCardShown(card.activityId);
}

void ProviderRegistry::windowClosed(const WindowKey& key)
{
    if (!closeWindow(windows_, key)) return;
    windowsChanged();
    if (Entry* e = find(key.providerId); e && e->running) e->provider->onWindowClosed(key.windowId);
}

void ProviderRegistry::windowPageShown(const WindowKey& key, const std::string& pageId)
{
    if (!showPage(windows_, key, pageId)) return;
    windowsChanged();
    route({ key.providerId, {}, kWindowPage, 0, pageId, key.windowId });
}

void ProviderRegistry::closeRequested(const ShownCard& card)
{
    if (Entry* e = find(card.providerId); e && e->running) e->provider->onCloseRequested(card.activityId);
}

std::optional<Ms> ProviderRegistry::nextWake() const
{
    std::optional<Ms> next;
    for (const auto& e : entries_)
        if (e.running && e.wake && (!next || *e.wake < *next)) next = e.wake;
    return next;
}

void ProviderRegistry::wakeDue(Ms now)
{
    for (auto& e : entries_) {
        if (!e.running || !e.wake || *e.wake > now) continue;
        e.wake.reset(); // before onWake(), which may ask for the next one
        e.provider->onWake();
    }
}

bool ProviderRegistry::granted(const std::string& providerId, const std::string& module) const
{
    auto it = grants_.find(providerId);
    return it != grants_.end() && std::find(it->second.begin(), it->second.end(), module) != it->second.end();
}

ProviderRegistry::Entry* ProviderRegistry::find(const std::string& providerId)
{
    for (auto& e : entries_)
        if (providerId == e.provider->id()) return &e;
    return nullptr;
}

const ProviderRegistry::Entry* ProviderRegistry::find(const std::string& providerId) const
{
    for (const auto& e : entries_)
        if (providerId == e.provider->id()) return &e;
    return nullptr;
}

} // namespace cup
