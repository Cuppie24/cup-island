#include "platform/settings_surface.h"
#include "platform/log.h"

#include <shlwapi.h>
#include <wrl.h>
#include <WebView2.h>
#include <string_view>
#include <utility>

namespace cup::platform {
namespace {
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
constexpr wchar_t home[] = L"https://settings.cup-island.invalid/";
struct Asset { const wchar_t* path; int id; const wchar_t* type; };
constexpr Asset files[] = {
    { L"", 301, L"text/html; charset=utf-8" }, { L"settings.css", 302, L"text/css" },
    { L"settings.js", 303, L"text/javascript" }, { L"preview.js", 304, L"text/javascript" },
    { L"palette.js", 305, L"text/javascript" }, { L"mountains.webp", 306, L"image/webp" },
    { L"sun.png", 307, L"image/png" }, { L"rag.jpg", 308, L"image/jpeg" },
    { L"sun.mp3", 309, L"audio/mpeg" }, { L"rag.mp3", 310, L"audio/mpeg" },
};

struct Text {
    LPWSTR value = nullptr;
    ~Text() { CoTaskMemFree(value); }
    bool local() const { return value && std::wstring_view(value) == home; }
};

// No file:// access or local server. Every request, including failed paths,
// is answered here. Never accept a file name, URL or script from the page.
HRESULT serve(ICoreWebView2Environment* env, ICoreWebView2WebResourceRequestedEventArgs* args) noexcept
{
    try {
        ComPtr<ICoreWebView2WebResourceRequest> request;
        Text uri;
        winrt::check_hresult(args->get_Request(&request));
        winrt::check_hresult(request->get_Uri(&uri.value));
        ComPtr<IStream> stream;
        std::wstring headers = L"Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nContent-Type: ";
        for (auto& file : files) {
            if (std::wstring(home) + file.path != uri.value) continue;
            HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(file.id), RT_RCDATA);
            if (!resource) break;
            auto bytes = static_cast<const BYTE*>(LockResource(LoadResource(nullptr, resource)));
            if (!bytes) break;
            stream.Attach(SHCreateMemStream(bytes, SizeofResource(nullptr, resource)));
            headers += file.type;
            break;
        }
        ComPtr<ICoreWebView2WebResourceResponse> response;
        winrt::check_hresult(env->CreateWebResourceResponse(stream.Get(), stream ? 200 : 404, stream ? L"OK" : L"Not Found",
                                                           stream ? headers.c_str() : L"", &response));
        return args->put_Response(response.Get());
    } catch (...) { return E_FAIL; }
}
} // namespace

struct SettingsSurface::Page : std::enable_shared_from_this<Page> {
    HWND parent{};
    Action act;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> browser;
    std::string state;
    RECT bounds{};
    bool loaded = false;
    bool shown = true;

    ~Page() { if (controller) controller->Close(); }

    void fail(HRESULT error)
    {
        logLine("Settings: using the native list (WebView2 0x%08lx)", error);
        loaded = false;
        if (controller) controller->put_IsVisible(FALSE);
    }

    void send()
    {
        if (loaded && !state.empty()) browser->PostWebMessageAsJson(winrt::to_hstring(state).c_str());
    }

    HRESULT receive(ICoreWebView2WebMessageReceivedEventArgs* args) noexcept
    {
        try {
            Text from, message;
            if (FAILED(args->get_Source(&from.value)) || !from.local() ||
                FAILED(args->TryGetWebMessageAsString(&message.value)) || !message.value) return S_OK;
            auto text = winrt::to_string(winrt::hstring(message.value));
            if (text == "ready") {
                loaded = true;
                send();
                controller->put_IsVisible(shown);
                if (shown && GetForegroundWindow() == parent)
                    controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            } else if (loaded) {
                auto note = act(text);
                if (!note.empty()) browser->PostWebMessageAsString(winrt::to_hstring(note).c_str());
            }
            return S_OK;
        } catch (...) { return E_FAIL; }
    }

    void attach(ICoreWebView2Environment* env, ICoreWebView2Controller* child)
    {
        controller = child;
        controller->put_IsVisible(FALSE);
        controller->put_Bounds(bounds);
        winrt::check_hresult(controller->get_CoreWebView2(&browser));
        ComPtr<ICoreWebView2Settings> options;
        winrt::check_hresult(browser->get_Settings(&options));
        options->put_AreDevToolsEnabled(FALSE);
        options->put_AreDefaultContextMenusEnabled(FALSE);
        options->put_AreHostObjectsAllowed(FALSE);
        options->put_IsZoomControlEnabled(FALSE);
        ComPtr<ICoreWebView2Settings3> keyboard;
        if (SUCCEEDED(options.As(&keyboard))) keyboard->put_AreBrowserAcceleratorKeysEnabled(FALSE);
        EventRegistrationToken token{};
        winrt::check_hresult(browser->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL));
        winrt::check_hresult(browser->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
            [environment = ComPtr<ICoreWebView2Environment>(env)](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) {
                return serve(environment.Get(), args);
            }).Get(), &token));
        winrt::check_hresult(browser->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) {
                Text to;
                return args->put_Cancel(FAILED(args->get_Uri(&to.value)) || !to.local());
            }).Get(), &token));
        winrt::check_hresult(browser->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) { return args->put_Handled(TRUE); }).Get(), &token));
        winrt::check_hresult(browser->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [weak = weak_from_this()](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                if (auto self = weak.lock()) return self->receive(args);
                return S_OK;
            }).Get(), &token));
        browser->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>(
            [weak = weak_from_this()](ICoreWebView2*, ICoreWebView2ProcessFailedEventArgs*) -> HRESULT {
                if (auto self = weak.lock()) self->fail(E_FAIL);
                return S_OK;
            }).Get(), &token);
        winrt::check_hresult(browser->Navigate(home));
    }

    void start(const std::filesystem::path& profile)
    {
        auto weak = weak_from_this();
        auto created = Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [weak](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                auto self = weak.lock();
                if (!self) return S_OK;
                if (FAILED(result) || !env) { self->fail(result); return S_OK; }
                auto ready = Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [weak, environment = ComPtr<ICoreWebView2Environment>(env)](HRESULT hr, ICoreWebView2Controller* child) -> HRESULT {
                        auto page = weak.lock();
                        if (!page) return S_OK;
                        if (FAILED(hr) || !child) { page->fail(hr); return S_OK; }
                        try { page->attach(environment.Get(), child); }
                        catch (...) { page->fail(winrt::to_hresult()); }
                        return S_OK;
                    });
                HRESULT hr = env->CreateCoreWebView2Controller(self->parent, ready.Get());
                if (FAILED(hr)) self->fail(hr);
                return S_OK;
            });
        HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, profile.c_str(), nullptr, created.Get());
        if (FAILED(hr)) fail(hr);
    }
};

SettingsSurface::SettingsSurface(HWND parent, const std::filesystem::path& profile, Action act) : page_(std::make_shared<Page>())
{
    page_->parent = parent;
    page_->act = std::move(act);
    page_->start(profile);
}
SettingsSurface::~SettingsSurface() = default;
bool SettingsSurface::ready() const { return page_->loaded; }
void SettingsSurface::visible(bool shown)
{
    page_->shown = shown;
    if (page_->loaded) page_->controller->put_IsVisible(shown);
}
void SettingsSurface::sync(int top, std::string state)
{
    auto& p = *page_;
    RECT bounds{};
    GetClientRect(p.parent, &bounds);
    bounds.top = top;
    if (!EqualRect(&bounds, &p.bounds)) {
        p.bounds = bounds;
        if (p.controller) p.controller->put_Bounds(bounds);
    }
    if (p.state == state) return;
    p.state = std::move(state);
    p.send();
}
} // namespace cup::platform
