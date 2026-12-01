#include "platform/file_dialog_watcher.h"

#include "platform/file_dialog_select.h"

#include "platform/log.h"
#include "platform/text_format.h"
#include "platform/window_name.h"

#include "core/file_dialog.h"
#include "core/tokens.h"

#include <dwmapi.h>

#include <initializer_list>
#include <iterator>
#include <optional>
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
bool g_reachable = true; // g_dialog takes messages and keys from this process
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
std::optional<Rect> listOf(HWND dialog)
{
    for (HWND control : inside(dialog)) {
        if (classOf(control) != "SHELLDLL_DefView" || !IsWindowVisible(control)) continue;
        RECT r{};
        if (GetWindowRect(control, &r) && r.bottom > r.top)
            return Rect{ static_cast<float>(r.left), static_cast<float>(r.top), static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top) };
    }
    return std::nullopt;
}

void tell()
{
    std::optional<FileDialogSeen> now;
    if (g_dialog) now = FileDialogSeen{ g_dialog, frameOf(g_dialog), listOf(g_dialog), g_reachable };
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

// How far a process is trusted (its integrity level: 0x2000 for an ordinary
// app, 0x3000 for one run as administrator); none if Windows won't say, which
// it won't to a process trusted less.
std::optional<DWORD> integrityOf(HANDLE process)
{
    HANDLE token{};
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return std::nullopt;
    std::optional<DWORD> level;
    BYTE buffer[sizeof(TOKEN_MANDATORY_LABEL) + SECURITY_MAX_SID_SIZE]{};
    DWORD size = 0;
    if (GetTokenInformation(token, TokenIntegrityLevel, buffer, sizeof buffer, &size)) {
        PSID sid = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buffer)->Label.Sid;
        level = *GetSidSubAuthority(sid, static_cast<DWORD>(*GetSidSubAuthorityCount(sid) - 1));
    }
    CloseHandle(token);
    return level;
}

// Will the window take messages and keys from this process? Not if its
// process is trusted more (UIPI). Asked of Windows, not tried: a message to
// such a window is dropped without a word, and reads as sent.
bool reachable(HWND window)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    std::optional<DWORD> ours = integrityOf(GetCurrentProcess()), theirs;
    if (HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        theirs = integrityOf(process);
        CloseHandle(process);
    }
    if (!ours) return true;  // can't tell: as before, try
    return theirs && *theirs <= *ours; // not telling is itself the sign of one trusted more
}

void attach(HWND hwnd)
{
    if (hwnd != g_dialog) {
        unhook();
        g_dialog = hwnd;
        // An elevated app's dialog takes nothing from an island that isn't: no
        // path, no keys. Its island only says so (FileDialogSeen::reachable).
        g_reachable = reachable(hwnd);
        DWORD process = 0, thread = GetWindowThreadProcessId(hwnd, &process);
        // Closing (destroyed or hidden) and moving, of that thread's windows only.
        g_lifeHook = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, onWinEvent, process, thread, WINEVENT_OUTOFCONTEXT);
        g_moveHook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, onWinEvent, process, thread, WINEVENT_OUTOFCONTEXT);
        logLine("file dialog in front%s: %ls", g_reachable ? "" : " (an elevated app's: out of reach)", describeWindow(hwnd).c_str());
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

// The first visible control core says is the one: its "File name" field, or its address bar's.
HWND findField(HWND dialog, bool (*isIt)(const std::vector<std::string>&))
{
    for (HWND control : inside(dialog)) {
        if (!IsWindowVisible(control)) continue;
        std::vector<std::string> chain; // from the dialog's child down to the control
        for (HWND at = control; at && at != dialog; at = GetAncestor(at, GA_PARENT)) chain.insert(chain.begin(), classOf(at));
        if (isIt(chain)) return control;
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

// A pick on its way into a dialog, a step at a time (each waits pickerRecheck for the dialog to act).
UINT_PTR g_stepTimer = 0;
HWND g_target{};        // the dialog
std::wstring g_folder;  // where it's taken...
std::wstring g_name;    // ...and what goes in its "File name" once it's there

UINT sendWait() { return static_cast<UINT>(tokens().pickerSendTimeout.count()); }

// Into another process, which may hang (decision 144): it gets
// pickerSendTimeout, and a hung one is given up on at once.
bool setText(HWND field, const std::wstring& text)
{
    DWORD_PTR taken = 0;
    return SendMessageTimeoutW(field, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(text.c_str()), SMTO_ABORTIFHUNG, sendWait(), &taken) && taken;
}

void after(TIMERPROC step)
{
    if (g_stepTimer) KillTimer(nullptr, g_stepTimer);
    g_stepTimer = SetTimer(nullptr, 0, static_cast<UINT>(tokens().pickerRecheck.count()), step);
}

// The dialog the pick is for, if it's still the one in front.
HWND targetStill(UINT_PTR timer)
{
    KillTimer(nullptr, timer);
    g_stepTimer = 0;
    HWND dialog = std::exchange(g_target, nullptr);
    return dialog && dialog == g_dialog && IsWindow(dialog) ? dialog : nullptr;
}

// `text` in "File name", the keys there, the caret after it. Open or Save is the user's to press.
void fillName(HWND dialog, const std::wstring& text)
{
    HWND field = findField(dialog, isFileNameField);
    if (!field) return;
    setText(field, text);
    DWORD_PTR ignored = 0;
    SendMessageTimeoutW(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(field), TRUE, SMTO_ABORTIFHUNG, sendWait(), &ignored);
    SendMessageTimeoutW(field, EM_SETSEL, static_cast<WPARAM>(text.size()), static_cast<LPARAM>(text.size()), SMTO_ABORTIFHUNG, sendWait(), &ignored);
}

HWND childOfClass(HWND dialog, const char* className);

// Last: the dialog is in the folder; the file's name goes in.
void CALLBACK onArrived(HWND, UINT, UINT_PTR id, DWORD)
{
    HWND dialog = targetStill(id);
    if (!dialog) return;
    fillName(dialog, g_name);
    // ...and is selected in the list, so the dialog shows which file that is (decision 188).
    if (!g_name.empty()) selectInFileDialog(childOfClass(dialog, "SHELLDLL_DefView"), g_name);
}

// A control of the dialog's by class, the first visible one.
HWND childOfClass(HWND dialog, const char* className)
{
    for (HWND control : inside(dialog))
        if (IsWindowVisible(control) && classOf(control) == className) return control;
    return nullptr;
}

// Keys, as from the keyboard, to the window in front. Modifiers the user
// still holds from the shortcut that picked (Ctrl+Shift+E) are let go first,
// or it would be another shortcut.
void pressKeys(std::initializer_list<int> chord)
{
    std::vector<INPUT> keys;
    auto key = [&](int vk, bool down) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = static_cast<WORD>(vk);
        in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
        keys.push_back(in);
    };
    for (int held : { VK_LCONTROL, VK_RCONTROL, VK_LSHIFT, VK_RSHIFT, VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN })
        if (GetAsyncKeyState(held) < 0) key(held, false);
    for (int vk : chord) key(vk, true);
    for (auto vk = std::rbegin(chord); vk != std::rend(chord); ++vk) key(*vk, false);
    SendInput(static_cast<UINT>(keys.size()), keys.data(), sizeof(INPUT));
}

// The address bar shows crumbs until it's asked to be typed in. Three ways
// of asking, tried in turn until its field is there (on the user's PC the
// first one tried, Alt+D, did nothing: that shortcut is another letter in
// some languages):
//   0: a click on the crumbs' empty end, posted to it, as the mouse does it;
//   1: F4, the same in every language, with the keys on the file list first
//      (in "File name" F4 opens that box's own list instead);
//   2: Alt+D.
constexpr int kAddressAttempts = 3;
int g_attempt = 0;

void askForAddressField(HWND dialog, int attempt)
{
    if (attempt == 0) {
        HWND crumbs = childOfClass(dialog, "Breadcrumb Parent");
        RECT r{};
        if (!crumbs || !GetClientRect(crumbs, &r)) return;
        POINT at{ r.right - 6, (r.top + r.bottom) / 2 }; // past the last crumb
        HWND under = RealChildWindowFromPoint(crumbs, at);
        if (!under) under = crumbs;
        MapWindowPoints(crumbs, under, &at, 1);
        PostMessageW(under, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(at.x, at.y));
        PostMessageW(under, WM_LBUTTONUP, 0, MAKELPARAM(at.x, at.y));
    } else if (attempt == 1) {
        if (HWND list = childOfClass(dialog, "SHELLDLL_DefView")) {
            DWORD_PTR ignored = 0;
            SendMessageTimeoutW(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(list), TRUE, SMTO_ABORTIFHUNG, sendWait(), &ignored);
        }
        pressKeys({ VK_F4 });
    } else {
        pressKeys({ VK_MENU, 'D' });
    }
}

// After an ask: is the address bar a field now? Then the folder goes in it
// and Enter is pressed there, which takes the dialog to the folder and
// nothing else. If not, the next way of asking.
void CALLBACK onAddressAsked(HWND, UINT, UINT_PTR id, DWORD)
{
    HWND dialog = targetStill(id);
    if (!dialog) return;
    HWND address = findField(dialog, isAddressField);
    if (address && setText(address, g_folder)) {
        logLine("file dialog: address bar opened by way %d", g_attempt);
        LPARAM scan = static_cast<LPARAM>(MapVirtualKeyW(VK_RETURN, MAPVK_VK_TO_VSC)) << 16;
        PostMessageW(address, WM_KEYDOWN, VK_RETURN, scan | 1);
        PostMessageW(address, WM_KEYUP, VK_RETURN, scan | 0xC0000001);
        g_target = dialog;
        after(onArrived);
        return;
    }
    if (++g_attempt < kAddressAttempts) {
        askForAddressField(dialog, g_attempt);
        g_target = dialog;
        after(onAddressAsked);
        return;
    }
    // An old-style dialog has no such bar: the whole path in "File name", for the user to confirm.
    logLine("file dialog: no address bar to type in; the path goes in File name");
    fillName(dialog, g_name.empty() ? g_folder : g_folder + L"\\" + g_name);
}

} // namespace

bool giveToFileDialog(const std::string& folder, const std::string& name)
{
    if (!g_dialog || !IsWindow(g_dialog) || !g_reachable) return false;
    HWND field = findField(g_dialog, isFileNameField);
    if (!field) {
        logLine("file dialog: no File name field found in %ls", describeWindow(g_dialog).c_str());
        return false;
    }
    // Never by confirming the dialog: a folder in "File name", confirmed,
    // opens it in an Open or Save dialog, but a folder picker takes it as
    // the answer and closes. The address bar only ever goes somewhere.
    SetForegroundWindow(g_dialog); // the island's card had the keys: back to the dialog
    g_target = g_dialog;
    g_folder = widen(folder);
    g_name = widen(name);
    g_attempt = 0;
    askForAddressField(g_dialog, g_attempt);
    after(onAddressAsked);
    return true;
}

} // namespace cup::platform
