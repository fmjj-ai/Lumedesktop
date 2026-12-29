#include "apps/settings-shell/upgrade_profile.h"
#include "apps/settings-shell/desktop_icons/desktop_icons_defaults.h"
#include "apps/settings-shell/dock/dock_controller.h"
#include "apps/settings-shell/island/island_controller.h"
#include "apps/settings-shell/taskbar/taskbar_defaults.h"
#include "apps/shell/dynamic_island_session.h"
#include "core/application_settings/application_settings.h"
#include "core/desktop_icons/desktop_icons_store.h"
#include "core/dock/dock_model.h"
#include "core/menu_bar/menu_bar.h"
#include "core/taskbar/taskbar_store.h"
#include "core/widget/widget_preferences.h"
#include "vendor/nlohmann/json.hpp"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace lume::remake {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr std::size_t FileLimit = 512 * 1024;
constexpr wchar_t AccountMarker[] = L"account-storage.json";
constexpr wchar_t ArchiveFolder[] = L"upgrade-profile-v1";
constexpr wchar_t InPlaceArchiveFolder[] = L"upgrade-profile-in-place-v1";
constexpr wchar_t DesktopArchive[] = L"desktop-defaults-120-v1-shell";
// 原位升级保留可读取的外观设置；跨目录仅接续系统选项、Dock 内容和任务栏恢复信息。
enum class Kind { Application, Dock, Taskbar, Icons, Island, IslandDisplay };
struct Group { const wchar_t* id; const wchar_t* from; const wchar_t* to; Kind kind; };
constexpr Group Groups[] = {
    {L"application", L"application-settings.json", L"application-settings.json", Kind::Application},
    {L"dock", L"dock-preferences.json", L"dock.json", Kind::Dock},
    {L"taskbar", L"taskbar-state.json", L"taskbar.json", Kind::Taskbar},
};
constexpr Group InPlaceGroups[] = {
    {L"desktop-icons", L"desktop-icons-preferences.json", L"desktop-icons.json", Kind::Icons},
    {L"island", L"dynamic-island-preferences.json", L"dynamic-island.json", Kind::Island},
    {L"island-display", L"dynamic-island-preferences-display.json", L"dynamic-island-display.json", Kind::IslandDisplay},
};

struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
fs::path Absolute(const fs::path& path) {
    if (path.empty() || !path.is_absolute() || path.wstring().find(L'\0') != std::wstring::npos ||
        path.wstring().size() > 32000) throw std::runtime_error("path");
    const auto result = path.lexically_normal();
    if (result == result.root_path()) throw std::runtime_error("path");
    return result;
}
bool InPlaceProfile(fs::path legacy, const fs::path& target) {
    if (legacy.empty()) return false;
    if (!legacy.has_filename()) legacy = legacy.parent_path();
    const auto parent = target.parent_path().make_preferred();
    // UserStorage 已校验目标是当前用户的私有目录；这里只判定是否从父目录原位接续。
    return CompareStringOrdinal(legacy.filename().c_str(), -1, L"Data", -1, TRUE) == CSTR_EQUAL &&
        CompareStringOrdinal(legacy.make_preferred().c_str(), -1, parent.c_str(), -1, TRUE) == CSTR_EQUAL;
}
bool Exists(const fs::path& path) {
    const auto attributes = GetFileAttributesW(path.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES) return true;
    const auto error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return false;
    throw std::runtime_error("read");
}
void Directory(const fs::path& path, bool create) {
    const auto normalized = Absolute(path);
    fs::path part;
    for (const auto& component : normalized) {
        part /= component;
        if (part == normalized.root_name()) continue;
        const auto attributes = GetFileAttributesW(part.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            const auto error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) continue;
            throw std::runtime_error("directory");
        }
        if (!(attributes & FILE_ATTRIBUTE_DIRECTORY) || (attributes & FILE_ATTRIBUTE_REPARSE_POINT))
            throw std::runtime_error("directory");
    }
    if (create) {
        std::error_code error;
        fs::create_directories(normalized, error);
        if (error) throw std::runtime_error("directory");
        Directory(normalized, false);
    }
}
std::string Read(const fs::path& path, std::size_t maximum = FileLimit, bool skipOversize = false) {
    Directory(path.parent_path(), false);
    Handle file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    LARGE_INTEGER length{};
    if (file.value == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file.value, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        !GetFileSizeEx(file.value, &length) || length.QuadPart < 0) throw std::runtime_error("read");
    if (static_cast<std::uint64_t>(length.QuadPart) > maximum) {
        if (skipOversize) return {};
        throw std::runtime_error("read");
    }
    std::string bytes(static_cast<std::size_t>(length.QuadPart), '\0');
    DWORD read = 0;
    if (!ReadFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) ||
        read != bytes.size()) throw std::runtime_error("read");
    return bytes;
}
void WriteNew(const fs::path& path, std::string_view bytes) {
    Directory(path.parent_path(), true);
    Handle file{CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    if (file.value == INVALID_HANDLE_VALUE) throw std::runtime_error("write");
    DWORD written = 0;
    if (!WriteFile(file.value, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) ||
        written != bytes.size() || !FlushFileBuffers(file.value)) {
        CloseHandle(file.value);
        file.value = INVALID_HANDLE_VALUE;
        DeleteFileW(path.c_str());
        throw std::runtime_error("write");
    }
}
Json Object(const std::string& bytes, std::size_t maximum = FileLimit) {
    if (bytes.empty() || bytes.size() > maximum) throw std::runtime_error("schema");
    std::vector<std::set<std::string>> keys;
    const auto parsed = Json::parse(bytes, [&](int depth, Json::parse_event_t event, Json& value) {
        if (depth > 24) throw std::runtime_error("schema");
        if (event == Json::parse_event_t::object_start) keys.emplace_back();
        if (event == Json::parse_event_t::key &&
            (keys.empty() || !keys.back().insert(value.get<std::string>()).second))
            throw std::runtime_error("schema");
        if (event == Json::parse_event_t::object_end) keys.pop_back();
        return true;
    });
    if (!parsed.is_object()) throw std::runtime_error("schema");
    return parsed;
}
std::string PathKey(std::string_view value) {
    if (value.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
        static_cast<int>(value.size()), nullptr, 0);
    if (!length) return {};
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), wide.data(), length);
    std::replace(wide.begin(), wide.end(), L'/', L'\\');
    CharLowerBuffW(wide.data(), static_cast<DWORD>(wide.size()));
    const int count = WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, nullptr, 0, nullptr, nullptr);
    std::string result(count, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), length, result.data(), count, nullptr, nullptr);
    return result;
}
bool ResetDock(const std::string* old, std::string& bytes);
bool ResetTaskbar(const std::string* old, std::string& bytes);
bool ValidInPlace(Kind kind, const std::string& bytes, const Json& value) {
    switch (kind) {
    case Kind::Application: return application_settings::DecodePreferences(bytes).error.empty();
    case Kind::Dock: {
        dock::Preferences saved;
        return dock::Decode(bytes, saved, PathKey, true);
    }
    case Kind::Taskbar: {
        taskbar::Record saved;
        return taskbar::Decode(bytes, saved);
    }
    case Kind::Icons: {
        desktop_icons::Preferences saved;
        return desktop_icons::Decode(bytes, saved);
    }
    case Kind::Island: {
        widget::Preferences saved;
        return widget::Decode(bytes, saved, shell::DynamicIslandSession::Limits);
    }
    case Kind::IslandDisplay:
        // LoadDisplay 要求 v1；可选字段逐项读取，只有 size 和 material 直接按字符串取值。
        return value.contains("version") && value["version"] == 1 &&
            (!value.contains("size") || value["size"].is_string()) &&
            (!value.contains("material") || value["material"].is_string());
    }
    return false;
}
std::string ImportValue(Kind kind, const std::string& original, bool inPlace) {
    const auto document = Object(original, kind == Kind::IslandDisplay ? 8192 : FileLimit);
    if (inPlace) {
        if (original.find('\0') != std::string::npos || !ValidInPlace(kind, original, document))
            throw std::runtime_error("source-invalid");
        return original;
    }
    std::string bytes;
    if (kind == Kind::Application) {
        const auto decoded = application_settings::DecodePreferences(original);
        if (decoded.error.empty()) {
            application_settings::Preferences next;
            next.language = decoded.preferences.language;
            next.autostart = decoded.preferences.autostart;
            next.updateReminders = decoded.preferences.updateReminders;
            return application_settings::EncodePreferences(next);
        }
    } else if (kind == Kind::Dock ? ResetDock(&original, bytes) : ResetTaskbar(&original, bytes)) {
        return bytes;
    }
    throw std::runtime_error("source-invalid");
}
struct SavedFile {
    std::wstring name;
    std::string bytes;
};
bool ExistingGroup(const Group& group, const fs::path& target) {
    for (const auto* suffix : {L"", L".bak", L".corrupt"})
        if (Exists(target / (std::wstring(group.to) + suffix))) return true;
    const auto prefix = std::wstring(group.to) + L".corrupt.";
    for (const auto& entry : fs::directory_iterator(target))
        if (entry.path().filename().wstring().compare(0, prefix.size(), prefix) == 0) return true;
    return false;
}
std::vector<SavedFile> ReadSource(const Group& group, const fs::path& legacy, bool inPlace) {
    const auto primary = legacy / group.from;
    const auto backup = fs::path(primary.wstring() + L".bak");
    const bool hasPrimary = Exists(primary), hasBackup = Exists(backup);
    if (!hasPrimary && !hasBackup) return {};
    const auto valid = [&](const std::string& bytes) {
        try { return !ImportValue(group.kind, bytes, inPlace).empty(); }
        catch (const Json::exception&) { return false; }
        catch (const std::runtime_error&) { return false; }
    };
    const auto maximum = group.kind == Kind::IslandDisplay ? 8192 : FileLimit;
    const auto previous = hasBackup ? Read(backup, maximum, inPlace) : std::string{};
    auto bytes = hasPrimary ? Read(primary, maximum, inPlace) : std::string{};
    const bool backupOk = hasBackup && valid(previous);
    if (!valid(bytes)) {
        if (!backupOk) {
            // 不兼容的平铺设置留在原处，由功能正常启用并按自身默认配置工作。
            if (inPlace) return {};
            throw std::runtime_error("source-invalid");
        }
        bytes = previous;
    }
    std::vector<SavedFile> result{{group.to, std::move(bytes)}};
    if (backupOk) result.push_back({std::wstring(group.to) + L".bak", previous});
    return result;
}
void StoreArchive(const fs::path& archive, const std::vector<SavedFile>& files) {
    const auto pending = fs::path(archive.wstring() + L".pending");
    // All names are fixed mappings. A partial staging directory may only contain
    // files from this import. Refuse unexpected content instead of removing it.
    if (Exists(pending)) {
        Directory(pending, false);
        std::set<std::wstring> allowed{L"manifest.json"};
        for (const auto& file : files) allowed.insert(file.name);
        for (const auto& entry : fs::directory_iterator(pending))
            if (!allowed.count(entry.path().filename().wstring())) throw std::runtime_error("archive-conflict");
        for (const auto& name : allowed) {
            const auto old = pending / name;
            if (Exists(old)) {
                (void)Read(old);
                if (!DeleteFileW(old.c_str())) throw std::runtime_error("archive-write");
            }
        }
        if (!fs::remove(pending)) throw std::runtime_error("archive-write");
    }
    Directory(pending, true);
    Json manifest{{"version", 1}, {"files", Json::array()}};
    for (const auto& file : files) {
        WriteNew(pending / file.name, file.bytes);
        manifest["files"].push_back(fs::path(file.name).u8string());
    }
    WriteNew(pending / L"manifest.json", manifest.dump());
    if (!MoveFileExW(pending.c_str(), archive.c_str(), MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("archive-write");
}
std::vector<SavedFile> ReadArchive(const fs::path& archive, const Group& group, bool inPlace) {
    const auto manifest = Object(Read(archive / L"manifest.json", 8192), 8192);
    const std::wstring main = group.to;
    if (manifest.size() != 2 || !manifest.contains("version") || manifest["version"] != 1 ||
        !manifest.contains("files") || !manifest["files"].is_array() || manifest["files"].empty() ||
        manifest["files"].size() > 2) throw std::runtime_error("archive-invalid");
    std::set<std::wstring> seen;
    std::vector<SavedFile> files;
    for (const auto& value : manifest["files"]) {
        if (!value.is_string()) throw std::runtime_error("archive-invalid");
        const auto name = fs::u8path(value.get<std::string>()).wstring();
        if ((name != main && name != main + L".bak") || !seen.insert(name).second)
            throw std::runtime_error("archive-invalid");
        // 跨目录迁移仍重置外观；原位迁移的主文件与备份都保留原字节。
        files.push_back({name, ImportValue(group.kind, Read(archive / name), inPlace)});
    }
    if (!seen.count(main)) throw std::runtime_error("archive-invalid");
    return files;
}
std::size_t CommitArchive(const fs::path& target, const fs::path& archive, const Group& group, bool inPlace) {
    const auto files = ReadArchive(archive, group, inPlace);
    std::vector<fs::path> owned;
    try {
        // Check every file before publishing any additional member of the group.
        for (const auto& file : files) {
            const auto path = target / file.name;
            if (Exists(path)) {
                if (Read(path) != file.bytes) throw std::runtime_error("target-conflict");
            }
        }
        for (const auto& file : files) {
            const auto path = target / file.name;
            if (Exists(path)) {
                if (Read(path) != file.bytes) throw std::runtime_error("target-conflict");
                continue;
            }
            WriteNew(path, file.bytes);
            owned.push_back(path);
        }
        WriteNew(archive / L"complete", "1");
        return files.size();
    } catch (...) {
        // Never remove a file changed by another writer after it was published.
        for (const auto& path : owned) {
            const auto match = std::find_if(files.begin(), files.end(),
                [&](const SavedFile& file) { return path.filename() == file.name; });
            try {
                if (match != files.end() && Read(path) == match->bytes) DeleteFileW(path.c_str());
            } catch (...) {}
        }
        throw;
    }
}
constexpr wchar_t LegacyClipboard[] = L"dynamic-island-preferences.json.tools";
constexpr wchar_t Clipboard[] = L"dynamic-island.json.tools";
constexpr std::size_t ClipboardLimit = 128u * 1024u * 1024u;
constexpr std::size_t ClipboardImageLimit = 64u * 1024u * 1024u + 65536u;

std::size_t ImportClipboard(const fs::path& legacy, const fs::path& target, const fs::path& archive) {
    const auto complete = archive / L"clipboard-history.complete";
    if (Exists(complete)) {
        if (Read(complete, 8) != "1") throw std::runtime_error("archive-invalid");
        return 0;
    }
    const auto from = legacy / LegacyClipboard;
    const auto to = target / Clipboard;
    // 剪贴板图片的编号只在对应历史内有意义，不向新历史混入旧图片。
    if (Exists(to)) {
        WriteNew(complete, "1");
        return 0;
    }
    if (!Exists(from)) return 0;
    const auto history = Read(from, ClipboardLimit);
    const auto oldImages = legacy / (std::wstring(LegacyClipboard) + L".images");
    const auto newImages = target / (std::wstring(Clipboard) + L".images");
    Directory(oldImages, false);
    Directory(newImages, false);
    std::size_t copied = 0;
    if (Exists(oldImages)) {
        for (const auto& entry : fs::directory_iterator(oldImages)) {
            const auto name = entry.path().filename();
            const auto id = name.stem().wstring();
            if (name.extension() != L".bin" || id.empty() || id.size() > 20 ||
                id.find_first_not_of(L"0123456789") != std::wstring::npos) continue;
            const auto output = newImages / name;
            const auto bytes = Read(entry.path(), ClipboardImageLimit);
            if (Exists(output)) {
                if (Read(output, ClipboardImageLimit) != bytes) throw std::runtime_error("image-conflict");
            } else {
                WriteNew(output, bytes);
                ++copied;
            }
        }
    }
    // 须先放好图片，再发布引用它们的历史；全程不解包用户加密数据。
    WriteNew(to, history);
    WriteNew(complete, "1");
    return copied + 1;
}
void ImportSettings(const UpgradeProfilePaths& paths, UpgradeProfileResult& result) {
    const auto target = Absolute(paths.settingsRoot);
    Directory(target, true);
    if (paths.legacySettingsRoot.empty() && !paths.legacySettingsUnavailable) return;
    const auto legacy = paths.legacySettingsUnavailable ? fs::path{} : Absolute(paths.legacySettingsRoot);
    const bool inPlace = InPlaceProfile(legacy, target);
    result.preserveDesktopSettings = inPlace;
    // 不重放此前跨目录迁移的暂存内容，两种迁移的发布规则不同。
    const auto archiveRoot = target / (inPlace ? InPlaceArchiveFolder : ArchiveFolder);
    Directory(archiveRoot, true);
    const auto attempt = [&](const wchar_t* id, const wchar_t* file, const auto& work) {
        try { work(); }
        catch (const std::exception& error) {
            result.deferredSettings.insert(file);
            if (!result.settingsError.empty()) result.settingsError += ",";
            result.settingsError += fs::path(id).u8string() + "/" + error.what();
        }
    };
    const auto import = [&](const Group& group) {
        attempt(group.id, group.to, [&] {
            const auto archive = archiveRoot / group.id;
            Directory(archive, false);
            if (Exists(archive / L"complete")) {
                if (Read(archive / L"complete", 8) != "1") throw std::runtime_error("archive-invalid");
                return;
            }
            if (!Exists(archive)) {
                if (ExistingGroup(group, target)) return;
                if (paths.legacySettingsUnavailable) throw std::runtime_error("source-unavailable");
                Directory(legacy, false);
                if (!Exists(legacy)) return;
                const auto files = ReadSource(group, legacy, inPlace);
                if (files.empty()) return;
                StoreArchive(archive, files);
            }
            result.importedFiles += CommitArchive(target, archive, group, inPlace);
        });
    };
    for (const auto& group : Groups) import(group);
    if (!inPlace) return;
    for (const auto& group : InPlaceGroups) import(group);
    attempt(L"clipboard-history", Clipboard, [&] {
        result.importedFiles += ImportClipboard(legacy, target, archiveRoot);
    });
    constexpr wchar_t toolsSettings[] = L"dynamic-island.json.tools-settings";
    attempt(L"clipboard-settings", toolsSettings, [&] {
        const auto complete = archiveRoot / L"clipboard-settings.complete";
        if (Exists(complete)) {
            if (Read(complete, 8) != "1") throw std::runtime_error("archive-invalid");
            return;
        }
        const auto to = target / toolsSettings;
        if (!Exists(to)) {
            const auto from = legacy / L"dynamic-island-preferences.json.tools-settings";
            Directory(legacy, false);
            if (!Exists(from)) return;
            WriteNew(to, Read(from, 1024));
            ++result.importedFiles;
        }
        WriteNew(complete, "1");
    });
}

// Only the visual defaults are shared across installations. Build the Dock
// from those defaults and carry forward this user's library and its order.
bool ResetDock(const std::string* old, std::string& bytes) {
    auto next = DockController::Defaults();
    if (old) {
        dock::Preferences saved;
        if (!dock::Decode(*old, saved, PathKey, true)) return false;
        next.pinned = std::move(saved.pinned);
        next.added = std::move(saved.added);
        next.removed = std::move(saved.removed);
        next.order = std::move(saved.order);
        next.collections = std::move(saved.collections);
        next.dockCollections = std::move(saved.dockCollections);
        next.lumePosition = saved.lumePosition;
        next.lumeVisible = saved.lumeVisible;
    }
    return dock::Valid(next, PathKey) && dock::Encode(next, bytes);
}
bool ResetTaskbar(const std::string* old, std::string& bytes) {
    taskbar::Record record;
    if (old && !taskbar::Decode(*old, record)) return false;
    // The rest of this record journals the real Explorer state for recovery.
    record.preferences = DefaultTaskbarPreferences();
    return taskbar::Encode(record, bytes);
}
bool ResetIcons(const std::string* old, std::string& bytes) {
    desktop_icons::Preferences saved;
    if (old && !desktop_icons::Decode(*old, saved)) return false;
    return desktop_icons::Encode(DefaultDesktopIconsPreferences(), bytes);
}
bool ResetMenu(const std::string* old, std::string& bytes) {
    menu_bar::Preferences saved;
    if (old && !menu_bar::Decode(*old, saved)) return false;
    bytes = menu_bar::Encode({});
    return true;
}
bool ResetIsland(const std::string* old, std::string& bytes) {
    constexpr auto limits = shell::DynamicIslandSession::Limits;
    widget::Preferences saved;
    if (old && !widget::Decode(*old, saved, limits)) return false;
    auto next = widget::Defaults(limits);
    next.enabled = IslandController::DefaultEnabled;
    return widget::Encode(next, bytes, limits);
}
bool ResetIslandDisplay(const std::string* old, std::string& bytes) {
    if (!old) return true;
    auto value = Object(*old, 8192);
    if (value.value("version", 0) != 1) return false;
    bytes = Json{{"version", 1}}.dump();
    return true;
}
bool ResetMaterials(const std::string* old, std::string& bytes) {
    if (!old) return true;
    const auto value = Object(*old, 16384);
    if (value.value("version", 0) != 1 || !value.contains("profile") || !value["profile"].is_object()) return false;
    // An empty profile is decoded using the native shell's MaterialDefaults.
    bytes = Json{{"version", 1}, {"profile", Json::object()}}.dump();
    return true;
}

struct DesktopFile {
    const wchar_t* name;
    int version;
    bool (*reset)(const std::string*, std::string&);
    bool recoverBackup = false;
};
void ApplyDesktopFile(const fs::path& root, const fs::path& archive, const DesktopFile& file) {
    const auto path = root / file.name;
    const auto done = archive / (std::wstring(file.name) + L".done");
    if (Exists(done)) {
        if (Read(done, 8) != "1") throw std::runtime_error("marker");
        return;
    }
    const auto backup = fs::path(path.wstring() + L".bak");
    const auto original = Exists(path) ? std::make_optional(Read(path)) : std::nullopt;
    std::string bytes;
    const auto convert = [&](const std::string& data) {
        Json parsed;
        try { parsed = Object(data); } catch (...) { return false; }
        // A backup from an earlier release must never downgrade a newer file.
        if (parsed.contains("version") && parsed["version"].is_number() && parsed["version"] > file.version)
            throw std::runtime_error("version");
        return file.reset(&data, bytes);
    };
    if (!original || !convert(*original)) {
        if (file.recoverBackup && Exists(backup)) {
            if (!convert(Read(backup))) throw std::runtime_error("backup");
        } else if (original || !file.reset(nullptr, bytes)) {
            throw std::runtime_error("schema");
        }
    }
    if (!bytes.empty() && original != bytes) {
        const auto saved = archive / file.name;
        if (original && !Exists(saved)) WriteNew(saved, *original);
        if (original && Read(saved) != *original) throw std::runtime_error("conflict");
        const auto temp = archive / (std::wstring(file.name) + L".tmp");
        if (Exists(temp)) {
            // A prior process may have stopped before publishing this file.
            Read(temp);
            if (!DeleteFileW(temp.c_str())) throw std::runtime_error("temporary");
        }
        WriteNew(temp, bytes);
        if ((original && Read(path) != *original) ||
            !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH | (original ? MOVEFILE_REPLACE_EXISTING : 0)))
            throw std::runtime_error("replace");
    }
    WriteNew(done, "1");
}
bool DurableAccount(const fs::path& root) {
    Directory(root, false);
    for (const auto* name : {L"account.credentials", L"account.device", L"wallpaper-quota.dat"}) {
        const auto file = root / name;
        if (!Exists(file)) continue;
        // Preserve even damaged durable state. The normal account adapter owns
        // validation and its error UI, and must never silently switch identities.
        const auto attributes = GetFileAttributesW(file.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES ||
            (attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            throw std::runtime_error("account-path");
        return true;
    }
    return false;
}
fs::path ReadAccountMarker(const fs::path& marker) {
    const auto doc = Object(Read(marker, 65536), 65536);
    if (doc.size() != 2 || !doc.contains("version") || doc["version"] != 1 ||
        !doc.contains("root") || !doc["root"].is_string()) throw std::runtime_error("marker-invalid");
    const auto root = Absolute(fs::u8path(doc["root"].get<std::string>()));
    Directory(root, false);
    return root;
}
void SelectAccount(const UpgradeProfilePaths& paths, UpgradeProfileResult& result) {
    const auto settings = Absolute(paths.identityRoot.empty() ? paths.settingsRoot : paths.identityRoot);
    Directory(settings, true);
    const auto marker = settings / AccountMarker;
    if (Exists(marker)) {
        result.selectedAccountRoot = ReadAccountMarker(marker);
        return;
    }
    const auto current = Absolute(paths.remakeAccountRoot);
    fs::path selected = current;
    const bool hasCurrent = DurableAccount(current);
    if (!hasCurrent && paths.legacyAccountUnavailable) throw std::runtime_error("account-unavailable");
    if (!hasCurrent && !paths.legacyAccountRoot.empty()) {
        const auto old = Absolute(paths.legacyAccountRoot);
        if (DurableAccount(old)) selected = old;
    }
    const auto temporary = settings / (std::wstring(AccountMarker) + L".pending-" +
        std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    WriteNew(temporary, Json{{"version", 1}, {"root", selected.u8string()}}.dump());
    if (!MoveFileExW(temporary.c_str(), marker.c_str(), MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        if (!Exists(marker)) throw std::runtime_error("marker-write");
        selected = ReadAccountMarker(marker);
    }
    result.selectedAccountRoot = selected;
}
}
bool ApplyDesktopDefaults120(const fs::path& settingsRoot, UpgradeProfileResult& profile) noexcept {
    try {
        const auto root = Absolute(settingsRoot);
        const auto archive = root / DesktopArchive;
        Directory(archive, false);
        const auto complete = archive / L"complete";
        if (Exists(complete)) return Read(complete, 8) == "1";
        Directory(archive, true);
        if (profile.preserveDesktopSettings) {
            // 即使以后清理平铺目录，也不再用默认外观重置这个用户目录。
            WriteNew(complete, "1");
            return true;
        }
        constexpr DesktopFile files[] = {
            {L"dock.json", 1, ResetDock, true}, {L"taskbar.json", 2, ResetTaskbar},
            {L"desktop-icons.json", 1, ResetIcons, true}, {L"menu-bar.json", menu_bar::PreferencesVersion, ResetMenu},
            {L"dynamic-island.json", 2, ResetIsland, true}, {L"dynamic-island-display.json", 1, ResetIslandDisplay},
            {L"materials.json", 1, ResetMaterials}
        };
        bool ok = true;
        for (const auto& file : files) {
            if (!profile.CanRestore(file.name)) {
                ok = false;
                continue;
            }
            try { ApplyDesktopFile(root, archive, file); }
            catch (...) {
                ok = false;
                profile.deferredSettings.insert(file.name);
            }
        }
        if (ok) WriteNew(complete, "1");
        return ok;
    } catch (...) { return false; }
}
UpgradeProfileResult PrepareUpgradeProfile(const UpgradeProfilePaths& paths) noexcept {
    UpgradeProfileResult result;
    try { ImportSettings(paths, result); }
    catch (const std::exception& error) { result.settingsError = error.what(); }
    catch (...) { result.settingsError = "settings-import"; }
    try { SelectAccount(paths, result); }
    catch (const std::exception& error) { result.accountError = error.what(); }
    catch (...) { result.accountError = "account-selection"; }
    result.ok = result.settingsError.empty() && result.accountError.empty();
    return result;
}
}
