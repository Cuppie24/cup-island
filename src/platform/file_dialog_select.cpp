#include "platform/file_dialog_select.h"

#include "platform/log.h"

#include "core/tokens.h"

#include <uiautomation.h>

#include <thread>

namespace cup::platform {
namespace {

constexpr int kTries = 12; // each pickerRecheck apart: a folder on a slow drive takes a moment to list
constexpr int kCallTimeoutMs = 2000; // one UI Automation call into the dialog's process

// The list items under `view` named `name`, ignoring case. `onlyIfOne`: none unless exactly one is.
winrt::com_ptr<IUIAutomationElement> itemNamed(IUIAutomation* uia, IUIAutomationElement* view, const std::wstring& name, bool onlyIfOne)
{
    VARIANT named{};
    named.vt = VT_BSTR;
    named.bstrVal = SysAllocString(name.c_str());
    VARIANT listItem{};
    listItem.vt = VT_I4;
    listItem.lVal = UIA_ListItemControlTypeId; // not the cells in it, which carry the name too
    winrt::com_ptr<IUIAutomationCondition> byName, isItem, both;
    winrt::com_ptr<IUIAutomationElementArray> found;
    winrt::com_ptr<IUIAutomationElement> item;
    int count = 0;
    if (SUCCEEDED(uia->CreatePropertyConditionEx(UIA_NamePropertyId, named, PropertyConditionFlags_IgnoreCase, byName.put())) &&
        SUCCEEDED(uia->CreatePropertyCondition(UIA_ControlTypePropertyId, listItem, isItem.put())) &&
        SUCCEEDED(uia->CreateAndCondition(byName.get(), isItem.get(), both.put())) &&
        SUCCEEDED(view->FindAll(TreeScope_Descendants, both.get(), found.put())) && found && SUCCEEDED(found->get_Length(&count)) &&
        count > 0 && (count == 1 || !onlyIfOne))
        found->GetElement(0, item.put());
    VariantClear(&named);
    return item;
}

// As Windows shows a file where it hides extensions: its name less the last one. "" if it has none.
std::wstring withoutExtension(const std::wstring& name)
{
    std::size_t dot = name.find_last_of(L'.');
    return dot == std::wstring::npos || dot == 0 ? std::wstring() : name.substr(0, dot);
}

bool select(IUIAutomation* uia, HWND list, const std::wstring& fileName)
{
    winrt::com_ptr<IUIAutomationElement> view;
    if (FAILED(uia->ElementFromHandle(list, view.put())) || !view) return false;
    // By its whole name; or, shown without its extension, by that, if no other
    // file there is shown the same (a.png beside a.jpg: which is it? neither is picked).
    winrt::com_ptr<IUIAutomationElement> item = itemNamed(uia, view.get(), fileName, false);
    if (std::wstring shown = withoutExtension(fileName); !item && !shown.empty()) item = itemNamed(uia, view.get(), shown, true);
    if (!item) return false;
    winrt::com_ptr<IUIAutomationScrollItemPattern> scroll;
    if (SUCCEEDED(item->GetCurrentPatternAs(UIA_ScrollItemPatternId, IID_PPV_ARGS(scroll.put()))) && scroll) scroll->ScrollIntoView();
    winrt::com_ptr<IUIAutomationSelectionItemPattern> selection;
    if (FAILED(item->GetCurrentPatternAs(UIA_SelectionItemPatternId, IID_PPV_ARGS(selection.put()))) || !selection) return false;
    return SUCCEEDED(selection->Select());
}

void work(HWND list, const std::wstring& fileName, DWORD stepMs)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return;
    {
        winrt::com_ptr<IUIAutomation> uia;
        if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(uia.put()))) && uia) {
            // A hung dialog isn't waited on for UI Automation's own 20 seconds (Windows 8 on; 7 has no say).
            if (auto timed = uia.try_as<IUIAutomation2>()) {
                timed->put_ConnectionTimeout(kCallTimeoutMs);
                timed->put_TransactionTimeout(kCallTimeoutMs);
            }
            bool done = false;
            for (int attempt = 0; attempt < kTries && !done && IsWindow(list); ++attempt) {
                Sleep(stepMs); // the folder is being listed
                done = select(uia.get(), list, fileName);
            }
            if (!done) logLine("file dialog: the file wasn't found in its list to select");
        }
    }
    CoUninitialize();
}

} // namespace

void selectInFileDialog(HWND list, const std::wstring& fileName)
{
    if (!list || fileName.empty()) return;
    DWORD step = static_cast<DWORD>(tokens().pickerRecheck.count()); // read here: tokens() is the UI thread's
    std::thread([list, fileName, step] {
        try {
            work(list, fileName, step);
        } catch (...) { // a thread's exception ends the app: a file left unselected doesn't
            logLine("file dialog: selecting the file failed");
        }
    }).detach();
}

} // namespace cup::platform
