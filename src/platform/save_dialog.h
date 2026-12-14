#pragma once
// Windows' Save As dialog for text the app made (decision 197): a group's
// tasks exported. Asks where, then writes the file. Modal over `owner`.

#include <string>

namespace cup::platform {

struct TextToSave {
    std::string name;      // suggested, UTF-8: "Work.md"
    std::string fileType;  // the type it's offered as: "Markdown file"
    std::string extension; // "md": added if the user types a name without one
    std::string text;      // UTF-8, written as it is
};

enum class SaveOutcome { Saved, Cancelled, Failed };

struct SaveResult {
    SaveOutcome outcome = SaveOutcome::Failed;
    std::string fileName; // saved: the file's name (no folder), UTF-8
};

// Runs the dialog's own message loop until it's answered: call it from a
// posted task, never from inside the handling of a click.
SaveResult saveTextFile(void* ownerHwnd, const TextToSave& file);

} // namespace cup::platform
