#pragma once
// Search (decisions 077, 079): a Search button in the page row, and its card: a live
// field and, as you type, apps first, then providers' commands (decision
// 160), then Settings pages and Control Panel items, then files. Enter starts the top one; a row starts its own; a
// file's folder button opens Explorer on it. The card closes once something
// started (Host::closeCard), and opens empty next time.
//   - apps and Control Panel items come from Windows (SearchHooks::loadApps,
//     off the UI thread), kept and searched in memory, read again when the
//     card opens if older than launcherRefresh;
//   - Settings pages are our own list (launchables.h);
//   - commands are other providers', listed and run through the host
//     (Host::listCommands, runCommand: the "commands" grant, decision 160);
//   - files come from Cup Island's service, through the host
//     (Host::callService("index.query"), decision 078); an answer for an
//     older query is dropped. "~" and %APPDATA%-style variables are
//     expanded here (the service runs as SYSTEM: expandShortcuts).
// What was started is remembered per user and ranks higher (LaunchHistory),
// files opened from it too (recent_files, decision 082).
// A second one, for a file dialog's own island (SearchHooks::forDialog,
// decision 181), picks a file for the dialog instead: it's an activity there,
// a pill with a search glyph that opens the card; files and folders only,
// nothing before something is typed; a result is given to the dialog
// (SearchHooks::giveToDialog), and its menu is the picking one
// (result_menu.h). It keeps no history of its own.
// Pure, tested on Linux: Windows is behind SearchHooks.

#include "core/provider.h"
#include "indexer/protocol.h"
#include "providers/search/launchables.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cup {

struct SearchHooks {
    // Apps and Control Panel items, as Windows lists them; `done` on the UI thread.
    std::function<void(std::function<void(std::vector<Launchable>)> done)> loadApps;
    std::function<bool(const Launchable&)> launch;        // starts it; false if Windows couldn't
    std::function<bool(const std::string& path)> openFile; // opens it as Explorer would
    std::function<bool(const std::string& path)> reveal;   // its folder in Explorer, it selected
    std::function<bool(const std::string& path)> exists;   // a remembered file is still there (recent_files)
    // A result's menu (decision 086). `target`: a shell parsing name, an app's
    // (its shortcut's arguments kept) or a file's path.
    std::function<bool(const std::string& target)> runAsAdmin;    // the "runas" verb: Windows asks for consent
    std::function<bool(const std::string& folder)> openTerminal;  // Windows Terminal there, else PowerShell
    std::function<bool(const std::string& path)> properties;      // Explorer's Properties window
    std::function<bool(const std::string& text)> copyText;        // onto the clipboard
    std::function<bool(const std::string& path)> copyFile;        // the file itself, as Explorer's Copy does
    // Shows `folder` in the file dialog in front, with `name` (a file in it,
    // or "") in its "File name" (decision 181). The dialog opens the folder;
    // choosing the file, which closes it, is left to the user. False if the
    // dialog didn't take it (an elevated app's): the dialog is in front all
    // the same, for the path to be pasted by hand.
    std::function<bool(const std::string& folder, const std::string& name)> giveToDialog;
    // This one is a file dialog's (decision 181): it picks a file for it.
    bool forDialog = false;
    // A result's icon as Windows draws it (a file's, an app's), resultIconSize
    // square; `done` on the UI thread, with nothing if there's none.
    std::function<void(const std::string& target, std::function<void(std::shared_ptr<const ImageData>)> done)> loadIcon;
    // An environment variable's value ("APPDATA": "C:\\Users\\Said\\AppData\\Roaming"),
    // "" if unset: %APPDATA% in a query (expandShortcuts).
    std::function<std::string(const std::string& name)> variable;
    std::string home; // the user's folder ("C:\\Users\\Said"): shown as ~ in paths
    int windowsBuild = 0;
    bool russian = false; // Settings pages named in Russian (both names match)
};

namespace search_action {
inline constexpr const char* kTyped = "search.typed"; // the field's live edit (TextInput::changeAction)
inline constexpr const char* kGo = "search.go";       // Enter: the top result
inline constexpr const char* kOpen = "search.open.";  // + a result's index
inline constexpr const char* kReveal = "search.reveal."; // + a result's index: its folder, it selected
// A result's menu (decision 086), each + the result's index.
inline constexpr const char* kAdmin = "search.admin.";
inline constexpr const char* kTerminal = "search.terminal.";
inline constexpr const char* kCopy = "search.copy.";
inline constexpr const char* kCopyPath = "search.copyPath.";
inline constexpr const char* kForget = "search.forget."; // Remove from history
inline constexpr const char* kAppSettings = "search.appSettings.";
inline constexpr const char* kUninstall = "search.uninstall.";
inline constexpr const char* kProperties = "search.properties.";
inline constexpr const char* kShowFolder = "search.showFolder."; // picking (decision 181): the dialog goes to the result's folder
} // namespace search_action

class SearchProvider : public Provider {
public:
    explicit SearchProvider(SearchHooks hooks) : hooks_(std::move(hooks)), picking_(hooks_.forDialog) {}
    ~SearchProvider() override { *alive_ = false; }

    static constexpr const char* kId = "search";
    static constexpr const char* kPanelId = "search";
    static constexpr const char* kHistoryKey = "launches";
    static constexpr const char* kOpenedKey = "opened"; // files and folders opened from search

    const char* id() const override { return kId; }
    void start(Host& host) override;
    void stop() override;
    void onAction(const Action& action) override;
    void onCardShown(const std::string& activityId) override;
    void onCardClosed(const std::string& activityId) override;

    // A file dialog's (forDialog): the dialog in front can be given a file,
    // or it can't (an elevated app's, decision 181) and the pill only says so.
    void setAvailable(bool available);

    // One result as the card lists it, in its order (for tests).
    struct Result {
        Launchable::Kind kind = Launchable::Kind::App;
        bool file = false;
        bool folder = false; // a file result that's a folder
        std::string name, caption, target;
        std::string package, location; // an app's (Launchable): packaged, and its program file
        bool remembered = false;        // in the launch history (or a recent file): it can be removed from it
        Glyph glyph = Glyph::OpenApp;   // its row's icon until Windows' comes (a command's is its provider's)
    };
    std::vector<Result> results() const;
    const std::string& filesNote() const { return filesNote_; }

private:
    void refreshApps();
    std::string searched() const; // query_ with ~ and %VARIABLES% expanded (expandShortcuts)
    void searchNow(); // ranks what's in memory and asks the service for files
    void setFiles(std::vector<indexer::ResultRow> rows); // the service's, with recent ones worked in
    void publish();
    void open(std::size_t index);
    void reveal(std::size_t index);
    void menuAction(const std::string& verb, std::size_t index); // a menu item's, other than Open and Reveal
    // Picking (decision 181): to the dialog; one that doesn't take it (an elevated
    // app's) gets it on the clipboard instead, with an alert on the dialog's island saying where to paste it.
    // `folder`, `name`: SearchHooks::giveToDialog's; `path`: what's copied instead.
    bool giveOrCopy(const std::string& folder, const std::string& name, const std::string& path);
    bool forget(const Result& r);                               // Remove from history
    std::shared_ptr<const ImageData> iconFor(const std::string& target); // asks Windows the first time

    SearchHooks hooks_;
    Host* host_ = nullptr;
    std::vector<Launchable> apps_;     // from Windows, cleaned
    std::vector<Launchable> settings_; // our list, for this build
    std::vector<Launchable> commands_; // providers' (decision 160), as the host listed them at the last search
    Ms appsAt_{ -1 };                  // when apps_ was read; -1: never
    bool loading_ = false;
    LaunchHistory history_;
    LaunchHistory opened_; // files, by recentKey
    std::string query_;
    bool picking_ = false;                   // hooks_.forDialog: a file dialog's (decision 181)
    bool available_ = true;                  // ...and its dialog can be given a file
    std::vector<const Launchable*> shown_;   // apps, then Settings and Control Panel
    std::vector<indexer::ResultRow> files_;  // then files
    std::string filesNote_;                  // why there are no files ("isn't set up")
    std::uint64_t fileAsk_ = 0;              // the latest files request; older answers are dropped
    std::map<std::string, std::shared_ptr<const ImageData>> icons_; // by target; asked for, null until it comes
    std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

} // namespace cup
