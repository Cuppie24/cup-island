#include "providers/pomodoro/task_export.h"

#include <cstdio>
#include <string_view>

namespace cup {
namespace {

// A CSV field (RFC 4180): quoted when it holds a comma, a quote or a line break, its quotes doubled.
std::string csvField(const std::string& value)
{
    if (value.find_first_of(",\"\r\n") == std::string::npos) return value;
    std::string quoted = "\"";
    for (char c : value) quoted += c == '"' ? std::string("\"\"") : std::string(1, c);
    return quoted + "\"";
}

// A JSON string: quotes, backslashes and control characters escaped; the rest (UTF-8) as it is.
std::string jsonString(const std::string& value)
{
    std::string out = "\"";
    for (char c : value) {
        auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\t') {
            out += "\\t";
        } else if (u < 0x20) {
            char hex[8];
            std::snprintf(hex, sizeof hex, "\\u%04x", u);
            out += hex;
        } else {
            out += c;
        }
    }
    return out + "\"";
}

} // namespace

const char* exportLabel(TaskExport format)
{
    switch (format) {
    case TaskExport::Markdown: return "Markdown";
    case TaskExport::Text: return "Text";
    case TaskExport::Csv: return "CSV";
    case TaskExport::Json: return "JSON";
    }
    return "";
}

const char* exportExtension(TaskExport format)
{
    switch (format) {
    case TaskExport::Markdown: return "md";
    case TaskExport::Text: return "txt";
    case TaskExport::Csv: return "csv";
    case TaskExport::Json: return "json";
    }
    return "";
}

const char* exportFileType(TaskExport format)
{
    switch (format) {
    case TaskExport::Markdown: return "Markdown file";
    case TaskExport::Text: return "Text file";
    case TaskExport::Csv: return "CSV file";
    case TaskExport::Json: return "JSON file";
    }
    return "";
}

std::string exportGroup(const TaskGroup& group, TaskExport format)
{
    const auto& tasks = group.tasks.items();
    std::string out;
    switch (format) {
    case TaskExport::Markdown:
        out = "# " + group.name + "\n";
        if (!tasks.empty()) out += "\n";
        for (const Todo& t : tasks) out += (t.done ? "- [x] " : "- [ ] ") + t.text + "\n";
        break;
    case TaskExport::Text:
        out = group.name + "\n";
        if (!tasks.empty()) out += "\n";
        for (const Todo& t : tasks) out += (t.done ? "☑ " : "☐ ") + t.text + "\n";
        break;
    case TaskExport::Csv:
        out = "Group,Task,Done\r\n";
        for (const Todo& t : tasks) out += csvField(group.name) + "," + csvField(t.text) + "," + (t.done ? "yes" : "no") + "\r\n";
        break;
    case TaskExport::Json:
        out = "{\n  \"group\": " + jsonString(group.name) + ",\n  \"tasks\": [";
        for (std::size_t i = 0; i < tasks.size(); ++i)
            out += std::string(i ? "," : "") + "\n    { \"text\": " + jsonString(tasks[i].text) + ", \"done\": " + (tasks[i].done ? "true" : "false") + " }";
        out += tasks.empty() ? "]\n}\n" : "\n  ]\n}\n";
        break;
    }
    return out;
}

std::string exportFileName(const std::string& groupName, TaskExport format)
{
    std::string name;
    for (char c : groupName) {
        auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) continue;
        name += c;
    }
    // Windows drops a name's trailing dots and spaces; leading spaces just look like a mistake.
    while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
    std::size_t start = name.find_first_not_of(' ');
    name = start == std::string::npos ? std::string() : name.substr(start);
    if (name.empty()) name = "Tasks";
    return name + "." + exportExtension(format);
}

} // namespace cup
