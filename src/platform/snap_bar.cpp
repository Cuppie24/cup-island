#include "platform/snap_bar.h"

#include "core/snap_bar.h"
#include "platform/log.h"
#include "platform/watchdog.h"

namespace cup::platform {
namespace {

HWINEVENTHOOK hook{};
HWND layer{}, moving{};
UINT_PTR timer{};
int windowsBuildNumber{};
void (*onTint)(bool) = nullptr;
Rect previous{};
bool tinted = false;

bool barOn()
{
    BOOL arranging = FALSE;
    if (!SystemParametersInfoW(SPI_GETWINARRANGING, 0, &arranging, 0) || !arranging) return false;
    DWORD value{}, bytes = sizeof value;
    auto result = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                               L"EnableSnapBar", RRF_RT_REG_DWORD, nullptr, &value, &bytes);
    std::optional<bool> bar;
    if (result == ERROR_SUCCESS) bar = value != 0;
    else if (result != ERROR_FILE_NOT_FOUND) return false;
    return snapBarEnabled(windowsBuildNumber, arranging != FALSE, bar);
}

bool bounds(HWND window, Rect& out)
{
    RECT r{};
    if (!GetWindowRect(window, &r)) return false;
    out = { static_cast<float>(r.left), static_cast<float>(r.top),
            static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top) };
    return true;
}

void finish()
{
    if (timer) KillTimer(nullptr, timer);
    timer = 0;
    moving = nullptr;
    if (!tinted) return;
    tinted = false;
    guardedTask("restoring glass after Snap", [] { onTint(false); });
}

// Only while a system move/resize is underway. A destroyed window or a
// missed END must not leave a timer running or the island permanently dim.
void CALLBACK sample(HWND, UINT, UINT_PTR id, DWORD)
{
    if (!moving || id != timer) return;
    GUITHREADINFO info{ sizeof info };
    DWORD thread = GetWindowThreadProcessId(moving, nullptr);
    if (!thread || !GetGUIThreadInfo(thread, &info) || !(info.flags & GUI_INMOVESIZE) ||
        !tokens().glass) {
        finish();
        return;
    }
    if (tinted) return;
    Rect current, render;
    if (!bounds(moving, current) || !bounds(layer, render)) {
        finish();
        return;
    }
    if (snapDragOver(previous, current, render)) {
        // Keep the tint through the rest of this gesture, even if the
        // window crosses the boundary several times in quick succession.
        tinted = true;
        guardedTask("tinting glass for Snap", [] { onTint(true); });
    }
    previous = current;
}

void CALLBACK moveEvent(HWINEVENTHOOK source, DWORD event, HWND window, LONG, LONG, DWORD, DWORD)
{
    if (source != hook || !onTint) return;
    if (event == EVENT_SYSTEM_MOVESIZEEND) {
        if (window == moving) finish();
        return;
    }
    finish();
    if (!tokens().glass || !window || GetAncestor(window, GA_ROOT) != window || !barOn() || !bounds(window, previous)) return;
    timer = SetTimer(nullptr, 0, 32, sample);
    if (timer) moving = window;
}

} // namespace

void watchSnapBar(HWND render, int build, void (*tint)(bool))
{
    if (hook) UnhookWinEvent(hook);
    hook = nullptr;
    finish();
    layer = render;
    onTint = tint;
    windowsBuildNumber = build;
    if (!render || !tint || !snapBarEnabled(build, true, std::nullopt)) return;
    hook = SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND, nullptr, moveEvent, 0, 0, WINEVENT_OUTOFCONTEXT);
    if (!hook) logLine("glass: Snap bar watcher unavailable (%lu)", GetLastError());
}

} // namespace cup::platform
