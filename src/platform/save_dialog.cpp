#include "platform/save_dialog.h"

#include "platform/log.h"
#include "platform/text_format.h"
#include "platform/text_input.h"
#include "platform/win.h"

#include <shobjidl.h>

#include <filesystem>
#include <fstream>

namespace cup::platform {

SaveResult saveTextFile(void* ownerHwnd, const TextToSave& file)
{
    // IFileSaveDialog (Vista+): fine on Windows 10 1809 (decision 015). __uuidof: no uuid.lib needed.
    winrt::com_ptr<IFileSaveDialog> dialog;
    if (FAILED(CoCreateInstance(__uuidof(FileSaveDialog), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(dialog.put())))) {
        logLine("export: no save dialog");
        return {};
    }
    std::wstring type = widen(file.fileType), pattern = L"*." + widen(file.extension), extension = widen(file.extension), name = widen(file.name);
    COMDLG_FILTERSPEC types[] = { { type.c_str(), pattern.c_str() }, { L"All files", L"*.*" } };
    dialog->SetFileTypes(2, types);
    dialog->SetFileTypeIndex(1);
    dialog->SetDefaultExtension(extension.c_str());
    dialog->SetFileName(name.c_str());
    FILEOPENDIALOGOPTIONS options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);

    HRESULT shown = dialog->Show(static_cast<HWND>(ownerHwnd));
    if (shown == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return { SaveOutcome::Cancelled, {} };
    winrt::com_ptr<IShellItem> item;
    PWSTR chosen = nullptr;
    if (FAILED(shown) || FAILED(dialog->GetResult(item.put())) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &chosen))) {
        logLine("export: the save dialog failed (0x%08lx)", static_cast<unsigned long>(shown));
        return {};
    }
    std::filesystem::path path(chosen);
    CoTaskMemFree(chosen);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    // CSV with a byte order mark: Excel reads it as UTF-8 only then; the other formats don't want one.
    if (out && file.extension == "csv") out << "\xEF\xBB\xBF";
    out << file.text;
    out.close();
    if (!out) {
        logLine("export: could not write %ls", path.c_str());
        return {};
    }
    return { SaveOutcome::Saved, toUtf8(path.filename().wstring()) };
}

} // namespace cup::platform
