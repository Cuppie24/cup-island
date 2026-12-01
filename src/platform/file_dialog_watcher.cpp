#include "platform/file_dialog_watcher.h"

#include "platform/log.h"
#include "platform/text_format.h"
#include "platform/window_name.h"

#include "core/file_dialog.h"
#include "core/tokens.h"

#include <dwmapi.h>

#include <string>
#include <utility>
#include <vector>

namespace cup::platform {
namespace {

constexpr std::size_t kMaxInside = 512; // a dialog's controls: far fewer; a stop for a window gone wrong

std::function<void(std::optional<FileDialogSeen>)> g_onChange;
HWND g_dialog{};                         // the one in front, or behind the island's own card
std::optional<FileDialogSeen> g_told;    // what onChange last heard
HWINEVENTHOOK g_lifeHook{}, g_moveHook{}; // on the dialog's thread only: other apps never wake us
UINT_PTR g_recheck = 0;
UINT_PTR g_settled = 0; // after its last move: looked at once more (a maximize is reported mid-way)

std::string classOf(HWND hwnd)
{
    char name[128]{};
    GetClassNameA(hwnd, name, 128); // class names are ASCII; reads no other process's memory
    return name;
}

BOOL CALLBACK collect(HWND child, LPARAM out)
{
    auto& windows = *reinterpret_cast<std::vector<HWND>*>(out);
    windows.push_back(child);
    return windows.size() < kMaxInside;
}

std::vector<HWND> inside(HWND hwnd)
{
    std::vector<HWND> windows;
    EnumChildWindows(hwnd, collect, reinterpret_cast<LPARAM>(&windows)); // every descendant, not just children
    return windows;
}

std::vector<std::string> classesInside(HWND hwnd)
{
    std::vector<std::string> classes;
    for (HWND child : inside(hwnd)) classes.push_back(classOf(child));
    return classes;
}

// The frame as it looks: GetWindowRect includes Windows 10's invisible
// resize border, and the island would hang a few pixels under the dialog.
Rect frameOf(HWND hwnd)
{
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) GetWindowRect(hwnd, &r);
    // Less the one-pixel border Windows draws just inside that frame: what
    // hangs from the dialog meets its body, without a line of border between.
    constexpr LONG kBorder = 1;
    return { static_cast<float>(r.left), static_cast<float>(r.top + kBorder), static_cast<float>(r.right - r.left),
             static_cast<float>(r.bottom - r.top - 2 * kBorder) };
}

// The file list: Explorer's view, in either kind of dialog. Its rectangle is
// Windows' own record of it: nothing is asked of the dialog's process.
std::optional<float> listBottomOf(HWND dialog)
{
    for (HWND control : inside(dialog)) {
        if (classOf(control) != "SHELLDLL_DefView" || !IsWindowVisible(control)) continue;
        RECT r{};
        if (GetWindowRect(control, &r) && r.bottom > r.top) return static_cast<float>(r.bottom);
    }
    return std::nullopt;
}

void tell()
{
    std::optional<FileDialogSeen> now;
    if (g_dialog) now = FileDialogSeen{ g_dialog, frameOf(g_dialog), listBottomOf(g_dialog) };
    if (now == g_told) return;
    g_told = now;
    g_onChange(now);
}

void unhook()
{
    if (g_lifeHook) UnhookWinEvent(std::exchange(g_lifeHook, nullptr));
    if (g_moveHook) UnhookWinEvent(std::exchange(g_moveHook, nullptr));
}

void CALLBACK onWinEvent(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object, LONG child, DWORD, DWORD);

void attach(HWND hwnd)
{
    if (hwnd != g_dialog) {
        unhook();
        g_dialog = hwnd;
        DWORD process = 0, thread = GetWindowThreadProcessId(hwnd, &process);
        // Closing (destroyed or hidden) and moving, of that thread's windows only.
        g_lifeHook = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, onWinEvent, process, thread, WINEVENT_OUTOFCONTEXT);
        g_moveHook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, onWinEvent, process, thread, WINEVENT_OUTOFCONTEXT);
        logLine("file dialog in front: %ls", describeWindow(hwnd).c_str());
    }
    tell();
}

void detach()
{
    if (!g_dialog) return;
    unhook();
    g_dialog = nullptr;
    logLine("file dialog gone");
    tell();
}

// A window the dialog opened: its own question ("Replace the file?"), a drop-down.
bool ownedByDialog(HWND hwnd)
{
    for (int depth = 0; hwnd && depth < 4; ++depth) {
        hwnd = GetWindow(hwnd, GW_OWNER);
        if (hwnd == g_dialog) return true;
    }
    return false;
}

void CALLBACK onRecheck(HWND, UINT, UINT_PTR, DWORD);

void evaluate(bool mayRecheck)
{
    if (g_dialog && (!IsWindow(g_dialog) || !IsWindowVisible(g_dialog))) detach();
    HWND front = GetForegroundWindow();
    if (!front) return; // between two windows: the next event says
    DWORD process = 0;
    GetWindowThreadProcessId(front, &process);
    // The island's own card took the keys: the dialog behind it is still the one.
    if (process == GetCurrentProcessId() || front == g_dialog || (g_dialog && ownedByDialog(front))) {
        tell();
        return;
    }
    std::string cls = classOf(front);
    std::vector<std::string> classes = classesInside(front);
    if (isFileDialog(cls, classes)) {
        attach(front);
        return;
    }
    detach();
    // An old-style dialog builds its file view after it's shown: once more, shortly.
    if (mayRecheck && mayBecomeFileDialog(cls, classes) && !g_recheck)
        g_recheck = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), onRecheck);
}

void CALLBACK onRecheck(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_recheck = 0;
    evaluate(false);
}

void CALLBACK onSettled(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_settled = 0;
    if (g_dialog && IsWindow(g_dialog)) tell();
}

void CALLBACK onWinEvent(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG object, LONG child, DWORD, DWORD)
{
    if (event == EVENT_SYSTEM_FOREGROUND) {
        evaluate(true);
        return;
    }
    // The dialog itself, not its controls, carets or the cursor.
    if (hwnd != g_dialog || object != OBJID_WINDOW || child != CHILDID_SELF) return;
    if (event == EVENT_OBJECT_DESTROY || event == EVENT_OBJECT_HIDE) {
        detach();
    } else if (event == EVENT_OBJECT_LOCATIONCHANGE) {
        tell();
        // Maximized (a double-click on its title), the last move Windows
        // reports is still on the way there, and its controls are laid out
        // after: what hung from it was left a little off. Once more, when it rests.
        if (g_settled) KillTimer(nullptr, g_settled);
        g_settled = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), onSettled);
    }
}

// Its "File name" field: the first visible Edit that core says is one.
HWND fileNameField(HWND dialog)
{
    for (HWND control : inside(dialog)) {
        if (!IsWindowVisible(control)) continue;
        std::vector<std::string> chain; // from the dialog's child down to the control
        for (HWND at = control; at && at != dialog; at = GetAncestor(at, GA_PARENT)) chain.insert(chain.begin(), classOf(at));
        if (isFileNameField(chain)) return control;
    }
    return nullptr;
}

} // namespace

void watchFileDialogs(std::function<void(std::optional<FileDialogSeen>)> onChange)
{
    g_onChange = std::move(onChange);
    // Out of context: delivered through this (UI) thread's message loop.
    SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, onWinEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
    evaluate(true); // started with one already open
}

void focusFileDialog()
{
    if (g_dialog && IsWindow(g_dialog)) SetForegroundWindow(g_dialog);
}

namespace {

UINT_PTR g_nameTimer = 0;
HWND g_nameDialog{};   // the dialog told to go to a folder...
std::wstring g_name;   // ...and what goes in its "File name" once it has

bool setText(HWND field, const std::wstring& text)
{
    // Into another process, which may hang (decision 144): it gets
    // pickerSendTimeout, and a hung one is given up on at once.
    DWORD_PTR taken = 0;
    UINT wait = static_cast<UINT>(tokens().pickerSendTimeout.count());
    return SendMessageTimeoutW(field, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(text.c_str()), SMTO_ABORTIFHUNG, wait, &taken) && taken;
}

// The dialog has gone to the folder: the file's name in "File name", the keys
// there, the caret after it. Open or Save is the user's to press.
void CALLBACK onNameTimer(HWND, UINT, UINT_PTR id, DWORD)
{
    KillTimer(nullptr, id);
    g_nameTimer = 0;
    HWND dialog = std::exchange(g_nameDialog, nullptr);
    if (!dialog || dialog != g_dialog || !IsWindow(dialog)) return; // it closed, or another is in front
    HWND field = fileNameField(dialog);
    if (!field) return;
    setText(field, g_name);
    DWORD_PTR ignored = 0;
    UINT wait = static_cast<UINT>(tokens().pickerSendTimeout.count());
    SendMessageTimeoutW(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(field), TRUE, SMTO_ABORTIFHUNG, wait, &ignored);
    SendMessageTimeoutW(field, EM_SETSEL, static_cast<WPARAM>(g_name.size()), static_cast<LPARAM>(g_name.size()), SMTO_ABORTIFHUNG, wait, &ignored);
}

} // namespace

bool giveToFileDialog(const std::string& folder, const std::string& name)
{
    if (!g_dialog || !IsWindow(g_dialog)) return false;
    HWND field = fileNameField(g_dialog);
    if (!field) {
        logLine("file dialog: no File name field found in %ls", describeWindow(g_dialog).c_str());
        return false;
    }
    if (!setText(field, widen(folder))) {
        logLine("file dialog: didn't take the path (error %lu); an elevated app's doesn't", GetLastError());
        SetForegroundWindow(g_dialog); // in front all the same: the path is pasted there by hand
        return false;
    }
    SetForegroundWindow(g_dialog); // the island's card had the keys: back to the dialog
    // A folder in "File name", confirmed, is how a file dialog is told where
    // to go: it opens the folder and stays open (a file there would be chosen
    // and close it, which is the user's to do). Posted: the dialog may answer
    // with a box of its own ("can't be found"), and a sent message would wait for it.
    PostMessageW(g_dialog, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), reinterpret_cast<LPARAM>(GetDlgItem(g_dialog, IDOK)));
    // Going there empties the field; the file's name follows once it has (pickerRecheck).
    if (g_nameTimer) KillTimer(nullptr, g_nameTimer);
    g_nameDialog = g_dialog;
    g_name = widen(name);
    g_nameTimer = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), onNameTimer);
    return true;
}

} // namespace cup::platform
