#pragma once
// Pomodoro: the first panel (decision 009). Dormant, its page-row icon opens
// a card that starts a session; running, it's an activity that counts down
// focus rounds and breaks. It ends by itself after the long break, or with
// its stop button, once confirmed.
// The card is the time and its controls; its expand button opens the
// timer's window (decision 106) with the rest: the tasks in groups
// (decisions 016, 117), statistics and settings (decision 061).
// Pure: the countdown is host-driven (a Timeline), phase ends come from
// Host::wakeAt, so it builds and tests on any OS. A session survives a
// restart, paused (decisions 027, 061); everything is kept in the host's store (decision 028).

#include "core/provider.h"
#include "providers/pomodoro/pomodoro_card.h"
#include "providers/pomodoro/pomodoro_session.h"
#include "providers/pomodoro/pomodoro_stats.h"
#include "providers/pomodoro/pomodoro_window.h"
#include "providers/pomodoro/task_board.h"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace cup {

// A group exported to a file (decision 197): what the save dialog suggests, and what's written.
struct TaskFile {
    std::string name;     // "Work.md"
    std::string fileType; // "Markdown file": the dialog's file type
    std::string extension; // "md"
    std::string text;     // UTF-8
};
enum class TaskFileSaved { Saved, Cancelled, Failed };

// What the app does for it (decision 197): the clipboard and the save dialog are Windows'.
// Unset (tests): nothing copied, no dialog.
struct PomodoroHooks {
    std::function<bool(const std::string& text)> copyText; // true: on the clipboard
    // Asks where, then writes it; `done` later, on the UI thread, with the file's name if saved.
    std::function<void(TaskFile file, std::function<void(TaskFileSaved saved, const std::string& fileName)> done)> saveFile;
};

class PomodoroProvider : public Provider {
public:
    // `debug`: Debug builds, a "Fake statistics" row on the settings page (decision 061).
    explicit PomodoroProvider(bool debug = false, PomodoroHooks hooks = {}) : hooks_(std::move(hooks)), debug_(debug) {}
    const char* id() const override { return "pomodoro"; }
    void start(Host& host) override; // publishes the dormant panel, and resumes a saved session
    void stop() override;            // keeps a running session to resume paused, removes the panel, closes the window
    void onAction(const Action& action) override; // the card's and the window's
    void onWake() override;          // the current phase's time is up
    void onCloseRequested(const std::string& activityId) override; // Ctrl+W: like the stop button, asks first
    void onCardShown(const std::string& activityId) override;      // a new day: today's statistics follow
    void onWindowClosed(const std::string& windowId) override;     // a question waiting in it is dropped

    static constexpr const char* kPanelId = kPomodoroPanelId; // the panel and its activity
    static constexpr const char* kWindowId = kPomodoroWindowId;
    // Its store keys (Host::load/save): the tasks (TaskBoard::save; a TodoList's before groups), the session (saveSession; "" = none).
    static constexpr const char* kTodosKey = "todos";
    static constexpr const char* kSessionKey = "session";
    static constexpr const char* kPlanKey = "plan"; // focus and break lengths (savePlan)
    static constexpr const char* kStatsKey = "stats";     // saveStats
    static constexpr const char* kDaysOffKey = "daysoff"; // saveDaysOff
    static constexpr const char* kExportKey = "exportformat"; // the export question's last format, its index (decision 197)
    static constexpr const char* kSidebarKey = "sidebar"; // "rail": the window's sidebar collapsed (decision 199); "": open
    static constexpr const char* kWindowSeenKey = "windowseen"; // "1": the window was opened (decision 156); "": its button is new

    using Phase = PomodoroPhase;
    using Session = PomodoroSession;

private:
    void begin(Phase phase, std::size_t round); // starts a phase now
    void advance(bool skipped);                 // to the next phase (an alert unless skipped), or the end
    void finish();                              // no session any more: dormant panel
    void publish();                             // activity content + the wake-up for the phase end; saves the session
    void showDormant();                         // the dormant panel
    void showAll();                             // the card that's up (the session's, or the dormant one) and the window
    void showWindow();                          // the window's content, if it's open
    void openWindow();                          // from the card's expand button: opened, or brought forward
    PomodoroWindowView windowView() const;      // what the window shows, now
    // The tasks (pomodoro_tasks.cpp): a group.* or tasks.* action, or the Undo. True if it was one.
    bool taskAction(const Action& action);
    // A group's export (pomodoro_export.cpp, decision 197): asked, saved or copied. True if it was one.
    bool exportAction(const Action& action);
    void countTask(const TaskTarget& target);   // a task ticked or unticked: today's count
    void offerUndo();                           // the host's toast with Undo over the window, for what was just deleted
    void askName(const TaskGroup& group, bool made); // its name in a question over the window (decision 142): renamed, or just made
    Dialog clearGroupQuestion(const TaskGroup& group, bool solved) const; // its solved or all tasks deleted? (decision 161)
    PomodoroDay& today();                       // today's statistics, to change (then saveStats)
    PomodoroGlance glance() const;              // today's, now
    void saveStats();
    std::optional<int> fakeRow() const;        // what the settings page's debug row shows; nothing outside Debug builds

    Host* host_ = nullptr;
    PomodoroHooks hooks_;
    std::optional<Session> session_;
    TaskBoard tasks_;
    PomodoroPlan plan_;
    PomodoroStats stats_;
    DaysOff daysOff_{};
    bool windowOpen_ = false;
    bool collapsed_ = false;  // the window's sidebar a rail (decision 199), kept
    bool windowSeen_ = false; // ever opened: no "new" dot on the expand button (decision 156)
    // The last task or group deleted, for its toast's Undo (decisions 071, 121); the next change drops it.
    struct DeletedTask {
        std::uint64_t group = 0;
        Todo task;
    };
    std::optional<std::variant<DeletedTask, RemovedGroup>> deleted_;
    std::optional<std::uint64_t> writingIn_; // the group whose "Add task" opened a row being written (decision 132)
    bool debug_ = false;
    int fake_ = 0; // a made-up history shown (fakeStats), never saved; 0: the real one
};

} // namespace cup
