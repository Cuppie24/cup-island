#include "platform/app_identity.h"

#include "platform/log.h"
#include "platform/text_input.h"

#include <propsys.h>
#include <shellapi.h>
#include <shobjidl.h>

#include <map>
#include <utility>

namespace cup::platform {
namespace {

// PKEY_AppUserModel_*, spelled out so no extra GUID library is needed (as app_activation.cpp).
constexpr GUID kAppUserModel{ 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } };
constexpr PROPERTYKEY kRelaunchCommand{ kAppUserModel, 2 };
constexpr PROPERTYKEY kRelaunchIconResource{ kAppUserModel, 3 };
constexpr PROPERTYKEY kRelaunchDisplayName{ kAppUserModel, 4 };
constexpr PROPERTYKEY kId{ kAppUserModel, 5 };

std::wstring exePath()
{
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

// Loaded once for the process, at the sizes Windows asks for, and never
// destroyed: a handful of icons, shared by every window that shows one.
HICON icon(int resource, bool little) // "small" is a macro in rpcndr.h
{
    static std::map<std::pair<int, bool>, HICON> loaded;
    auto [it, added] = loaded.try_emplace({ resource, little }, nullptr);
    if (added)
        it->second = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(resource), IMAGE_ICON,
                                                   GetSystemMetrics(little ? SM_CXSMICON : SM_CXICON),
                                                   GetSystemMetrics(little ? SM_CYSMICON : SM_CYICON), 0));
    return it->second;
}

// A string property; empty: cleared (VT_EMPTY).
HRESULT set(IPropertyStore* store, const PROPERTYKEY& key, const std::wstring& value)
{
    PROPVARIANT v{};
    if (!value.empty()) {
        v.vt = VT_LPWSTR;
        v.pwszVal = const_cast<wchar_t*>(value.c_str()); // SetValue copies it
    }
    return store->SetValue(key, v);
}

} // namespace

std::vector<std::string> launchArguments()
{
    std::vector<std::string> args;
    int count = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!argv) return args;
    for (int i = 1; i < count; ++i) args.push_back(toUtf8(argv[i]));
    LocalFree(argv);
    return args;
}

void setProcessIdentity(const std::wstring& appUserModelId)
{
    HRESULT hr = SetCurrentProcessExplicitAppUserModelID(appUserModelId.c_str());
    if (FAILED(hr)) logLine("the process's taskbar identity was refused (0x%08lx)", static_cast<unsigned long>(hr));
}

bool giveWindowIdentity(HWND window, const WindowIdentity& identity)
{
    // Its own icon in its title bar, Alt+Tab and its taskbar button.
    if (HICON big = icon(identity.iconResource, false)) SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
    if (HICON little = icon(identity.iconResource, true)) SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(little));

    IPropertyStore* store = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(window, IID_PPV_ARGS(&store));
    if (FAILED(hr)) {
        logLine("a window's taskbar identity: no property store (0x%08lx)", static_cast<unsigned long>(hr));
        return false;
    }
    std::wstring exe = exePath();
    // The relaunch command and its name go together, and only with an ID; the
    // ID last, so the taskbar reads them all at once. A pin runs the command.
    hr = set(store, kRelaunchCommand, L"\"" + exe + L"\" " + identity.relaunchArguments);
    if (SUCCEEDED(hr)) hr = set(store, kRelaunchDisplayName, identity.name);
    if (SUCCEEDED(hr)) hr = set(store, kRelaunchIconResource, exe + L",-" + std::to_wstring(identity.iconResource));
    if (SUCCEEDED(hr)) hr = set(store, kId, identity.appUserModelId);
    if (SUCCEEDED(hr)) hr = store->Commit();
    store->Release();
    if (FAILED(hr)) {
        logLine("a window's taskbar identity was refused (0x%08lx)", static_cast<unsigned long>(hr));
        return false;
    }
    return true;
}

void takeWindowIdentity(HWND window)
{
    IPropertyStore* store = nullptr;
    if (FAILED(SHGetPropertyStoreForWindow(window, IID_PPV_ARGS(&store)))) return;
    for (const PROPERTYKEY& key : { kId, kRelaunchCommand, kRelaunchDisplayName, kRelaunchIconResource }) set(store, key, L"");
    store->Commit();
    store->Release();
}

} // namespace cup::platform
