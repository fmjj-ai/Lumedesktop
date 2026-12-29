#include "apps/settings-shell/upgrade_startup.h"
#include "platform/windows/application_settings/startup_task.h"
#include <windows.h>
#include <comdef.h>
#include <taskschd.h>
#include <sddl.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <vector>

namespace lume::remake {
namespace {
using application_settings::StartupEntry;
using application_settings::SameStartupEntry;
using Microsoft::WRL::ComPtr;
constexpr wchar_t Canonical[] = L"OrbitDesk", Preview[] = L"OrbitDesk.Preview", Official[] = L"Lume";
constexpr wchar_t RunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t ApprovalKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
bool SamePath(std::wstring left, std::wstring right) {
    std::replace(left.begin(), left.end(), L'/', L'\\');
    std::replace(right.begin(), right.end(), L'/', L'\\');
    return _wcsicmp(left.c_str(), right.c_str()) == 0;
}
bool Owned(const std::wstring& path, const std::wstring& executable, const std::wstring& previous) {
    if (!application_settings::StartupCommand(path)) return false;
    if (SamePath(path, executable) || (!previous.empty() && SamePath(path, previous))) return true;
    const auto current = std::filesystem::path(executable).parent_path();
    return SamePath(path, (current / L"LumeRemake.exe").wstring());
}
std::wstring TrayExecutable(const StartupEntry& value) {
    if (!value.exists || value.type != REG_SZ || value.bytes.size() < 4 ||
        value.bytes.size() % sizeof(wchar_t)) return {};
    std::wstring text(value.bytes.size() / sizeof(wchar_t), L'\0');
    std::memcpy(text.data(), value.bytes.data(), value.bytes.size());
    if (text.back() != L'\0') return {};
    text.pop_back();
    if (text.find(L'\0') != std::wstring::npos || text.empty() || text.front() != L'"') return {};
    const auto close = text.find(L'"', 1);
    if (close == std::wstring::npos || text.substr(close + 1) != L" --tray-only") return {};
    return text.substr(1, close - 1);
}
bool Owned(const StartupEntry& value, const std::wstring& executable, const std::wstring& previous) {
    return Owned(TrayExecutable(value), executable, previous);
}
bool TrayTask(const UpgradeStartupTask& task) {
    return task.exists && task.currentUser && task.interactive && task.arguments == L"--tray-only";
}
bool SameTask(const UpgradeStartupTask& a, const UpgradeStartupTask& b) {
    return a.exists == b.exists && a.currentUser == b.currentUser && a.interactive == b.interactive &&
        a.enabled == b.enabled && a.executable == b.executable && a.arguments == b.arguments;
}
bool Disabled(const StartupEntry& entry) {
    return entry.exists && entry.type == REG_BINARY && !entry.bytes.empty() && (entry.bytes.front() & 1);
}
struct RegistryKey {
    HKEY value = nullptr;
    ~RegistryKey() { if (value) RegCloseKey(value); }
};
struct ComScope {
    HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~ComScope() { if (SUCCEEDED(status)) CoUninitialize(); }
    bool Usable() const { return SUCCEEDED(status) || status == RPC_E_CHANGED_MODE; }
};
bool QueryValue(std::wstring_view name, bool approval, StartupEntry& result) {
    result = {};
    RegistryKey key;
    const auto opened = RegOpenKeyExW(HKEY_CURRENT_USER, approval ? ApprovalKey : RunKey, 0,
        KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key.value);
    if (opened == ERROR_FILE_NOT_FOUND) return true;
    if (opened != ERROR_SUCCESS) return false;
    const std::wstring valueName(name);
    DWORD bytes = 0, type = 0;
    const auto query = RegQueryValueExW(key.value, valueName.c_str(), nullptr, &type, nullptr, &bytes);
    if (query == ERROR_FILE_NOT_FOUND) return true;
    if (query != ERROR_SUCCESS || bytes > 65536) return false;
    StartupEntry entry{true, type, std::vector<std::uint8_t>(bytes)};
    if (RegQueryValueExW(key.value, valueName.c_str(), nullptr, &type, entry.bytes.data(), &bytes) != ERROR_SUCCESS ||
        bytes > entry.bytes.size()) return false;
    entry.bytes.resize(bytes);
    entry.type = type;
    result = std::move(entry);
    return true;
}
bool CurrentUser(const wchar_t* principal) {
    if (!principal || !*principal) return false;
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD tokenBytes = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &tokenBytes);
    std::vector<BYTE> user(tokenBytes);
    const bool found = tokenBytes && GetTokenInformation(token, TokenUser, user.data(), tokenBytes, &tokenBytes);
    CloseHandle(token);
    if (!found) return false;
    PSID encoded = nullptr;
    if (ConvertStringSidToSidW(principal, &encoded)) {
        const bool matches = EqualSid(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, encoded) != FALSE;
        LocalFree(encoded);
        return matches;
    }
    DWORD sidBytes = 0, domainLength = 0;
    SID_NAME_USE use{};
    LookupAccountNameW(nullptr, principal, nullptr, &sidBytes, nullptr, &domainLength, &use);
    if (!sidBytes || sidBytes > 65536 || domainLength > 32768) return false;
    std::vector<BYTE> sid(sidBytes);
    std::vector<wchar_t> domain(domainLength);
    return LookupAccountNameW(nullptr, principal, sid.data(), &sidBytes, domain.data(), &domainLength, &use) &&
        EqualSid(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, sid.data());
}
bool TaskFolder(ComPtr<ITaskFolder>& folder) {
    ComPtr<ITaskService> service;
    return SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service))) &&
        SUCCEEDED(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t())) &&
        SUCCEEDED(service->GetFolder(_bstr_t(L"\\"), &folder));
}
bool QueryTask(ITaskFolder* folder, const std::wstring& name, UpgradeStartupTask& result) {
    result = {};
    ComPtr<IRegisteredTask> task;
    const auto queried = folder->GetTask(_bstr_t(name.c_str()), &task);
    if (queried == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) ||
        queried == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) return true;
    if (FAILED(queried)) return false;
    result.exists = true;
    VARIANT_BOOL enabled = VARIANT_FALSE;
    ComPtr<ITaskDefinition> definition;
    ComPtr<IPrincipal> principal;
    ComPtr<IActionCollection> actions;
    if (FAILED(task->get_Enabled(&enabled)) || FAILED(task->get_Definition(&definition)) ||
        FAILED(definition->get_Principal(&principal)) || FAILED(definition->get_Actions(&actions))) return false;
    result.enabled = enabled != VARIANT_FALSE;
    TASK_LOGON_TYPE logon{};
    BSTR user = nullptr;
    if (FAILED(principal->get_LogonType(&logon)) || FAILED(principal->get_UserId(&user))) return false;
    result.interactive = logon == TASK_LOGON_INTERACTIVE_TOKEN;
    result.currentUser = CurrentUser(user);
    SysFreeString(user);
    LONG count = 0;
    if (FAILED(actions->get_Count(&count))) return false;
    if (count != 1) return true;
    ComPtr<IAction> action;
    ComPtr<IExecAction> exec;
    if (FAILED(actions->get_Item(1, &action))) return false;
    if (FAILED(action.As(&exec))) return true;
    BSTR path = nullptr, arguments = nullptr;
    if (FAILED(exec->get_Path(&path))) return false;
    result.executable = path ? path : L"";
    SysFreeString(path);
    if (FAILED(exec->get_Arguments(&arguments))) return false;
    result.arguments = arguments ? arguments : L"";
    SysFreeString(arguments);
    return true;
}
class SystemPort final : public UpgradeStartupPort {
public:
    bool ReadValue(std::wstring_view name, bool approval, StartupEntry& result) override {
        return QueryValue(name, approval, result);
    }
    bool ReplaceValue(std::wstring_view name, bool approval, const StartupEntry& expected,
        const StartupEntry& replacement) override {
        StartupEntry actual;
        if (!QueryValue(name, approval, actual) || !SameStartupEntry(actual, expected)) return false;
        RegistryKey key;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, approval ? ApprovalKey : RunKey, 0, nullptr, 0,
            KEY_QUERY_VALUE | KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr, &key.value, nullptr) != ERROR_SUCCESS) return false;
        const std::wstring valueName(name);
        if (replacement.exists)
            return RegSetValueExW(key.value, valueName.c_str(), 0, replacement.type, replacement.bytes.data(),
                static_cast<DWORD>(replacement.bytes.size())) == ERROR_SUCCESS;
        const auto removed = RegDeleteValueW(key.value, valueName.c_str());
        return removed == ERROR_SUCCESS || removed == ERROR_FILE_NOT_FOUND;
    }
    bool ReadTask(std::wstring_view name, UpgradeStartupTask& result) override {
        ComScope com;
        ComPtr<ITaskFolder> folder;
        const auto taskName = platform::windows::StartupTaskName(name);
        return com.Usable() && !taskName.empty() && TaskFolder(folder) && QueryTask(folder.Get(), taskName, result);
    }
    bool RemoveTask(std::wstring_view name, const UpgradeStartupTask& expected) override {
        ComScope com;
        ComPtr<ITaskFolder> folder;
        const auto taskName = platform::windows::StartupTaskName(name);
        UpgradeStartupTask actual;
        if (!com.Usable() || taskName.empty() || !TaskFolder(folder) ||
            !QueryTask(folder.Get(), taskName, actual) || !SameTask(actual, expected)) return false;
        return SUCCEEDED(folder->DeleteTask(_bstr_t(taskName.c_str()), 0));
    }
};
std::wstring PreviousPreview() {
    RegistryKey key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{01A2757E-972E-7146-AC7B-B68E58940F0D}_is1",
        0, KEY_QUERY_VALUE | KEY_WOW64_64KEY, &key.value) != ERROR_SUCCESS) return {};
    wchar_t value[32768]{};
    DWORD size = sizeof(value), type = 0;
    if (RegQueryValueExW(key.value, L"Inno Setup: App Path", nullptr, &type,
        reinterpret_cast<BYTE*>(value), &size) != ERROR_SUCCESS || type != REG_SZ ||
        size < sizeof(wchar_t) || size > sizeof(value) || value[(size / sizeof(wchar_t)) - 1] != L'\0') return {};
    const auto directory = std::filesystem::path(value);
    if (!directory.is_absolute() || directory == directory.root_path()) return {};
    return (directory / L"LumeRemake.exe").wstring();
}
}
UpgradeStartupResult UpgradeStartup(UpgradeStartupPort& port, const std::wstring& executable,
    std::optional<bool> savedAutostart, const std::wstring& previousPreviewExecutable) noexcept {
    UpgradeStartupResult result;
    const auto fail = [&](const char* error) { result.error = error; return result; };
    try {
        const auto command = application_settings::StartupCommand(executable);
        if (!command) return fail("startup-path");
        StartupEntry canonical, preview, canonicalApproval, previewApproval;
        if (!port.ReadValue(Canonical, false, canonical) || !port.ReadValue(Preview, false, preview) ||
            !port.ReadValue(Canonical, true, canonicalApproval) || !port.ReadValue(Preview, true, previewApproval))
            return fail("startup-read");
        const bool previewOwned = Owned(preview, executable, previousPreviewExecutable);
        if (canonical.exists && !Owned(canonical, executable, {})) {
            // 目标名称已被其他安装占用，不迁移任何来源。
            result.ok = true;
            return result;
        }
        UpgradeStartupTask previewTask;
        if ((!preview.exists || previewOwned) && !port.ReadTask(Preview, previewTask))
            return fail("startup-task-read");
        const bool previewTaskOwned = TrayTask(previewTask) &&
            Owned(previewTask.executable, executable, previousPreviewExecutable);

        StartupEntry official, officialApproval;
        UpgradeStartupTask officialTask;
        bool officialOwned = false, officialTaskOwned = false;
        // 官方版只认本目录的 LumeShell.exe，不借用预览版的路径规则。
        if (SamePath(std::filesystem::path(executable).filename().wstring(), L"LumeShell.exe")) {
            if (!port.ReadValue(Official, false, official)) return fail("startup-read");
            officialOwned = SamePath(TrayExecutable(official), executable);
            if (!official.exists || officialOwned) {
                if (port.ReadTask(Official, officialTask)) {
                    officialTaskOwned = TrayTask(officialTask) && SamePath(officialTask.executable, executable);
                } else if (officialOwned) {
                    // 已确认有旧启动项，先查清任务再写；没有旧 Run 项时，仅探测孤立任务。
                    return fail("startup-task-read");
                }
            }
            if ((officialOwned || officialTaskOwned) && !port.ReadValue(Official, true, officialApproval))
                return fail("startup-read");
        }
        if (!previewOwned && !previewTaskOwned && !officialOwned && !officialTaskOwned) {
            result.ok = true;
            return result;
        }
        // 优先保留目标已有的禁用记录；旧项的禁用记录也按原字节接续。
        auto approval = canonicalApproval;
        const auto mergeApproval = [&](const StartupEntry& source) {
            if ((!Disabled(approval) && Disabled(source)) || (!approval.exists && source.exists)) approval = source;
        };
        if (previewOwned || previewTaskOwned) mergeApproval(previewApproval);
        if (officialOwned || officialTaskOwned) mergeApproval(officialApproval);
        const bool enabled = savedAutostart.value_or(true);
        if (!Disabled(approval) && ((officialTaskOwned && !officialTask.enabled) ||
                (previewTaskOwned && !previewTask.enabled && !canonical.exists))) {
            // 计划任务的禁用状态没有对应的 Run 记录，需要写入目标禁用标记。
            approval = {true, REG_BINARY, std::vector<std::uint8_t>(12, 0)};
            approval.bytes[0] = 3;
        }
        const auto desired = enabled ? application_settings::EnabledStartupEntry(*command) : StartupEntry{};
        if (!SameStartupEntry(approval, canonicalApproval)) {
            if (!port.ReplaceValue(Canonical, true, canonicalApproval, approval)) return fail("startup-approved-write");
            result.changed = true;
        }
        if (!SameStartupEntry(canonical, desired)) {
            if (!port.ReplaceValue(Canonical, false, canonical, desired)) return fail("startup-write");
            result.changed = true;
        }
        // 目标写入成功后才退役已确认归属的旧任务和 Run 项；目标任务由现有适配器同步。
        const auto retireTask = [&](std::wstring_view name, const UpgradeStartupTask& task) {
            if (!port.RemoveTask(name, task)) return false;
            result.changed = true;
            return true;
        };
        const auto retireRun = [&](std::wstring_view name, const StartupEntry& entry) {
            if (!port.ReplaceValue(name, false, entry, {})) return false;
            result.changed = true;
            return true;
        };
        if ((previewTaskOwned && !retireTask(Preview, previewTask)) ||
            (officialTaskOwned && !retireTask(Official, officialTask))) return fail("startup-task-retire");
        if ((previewOwned && !retireRun(Preview, preview)) ||
            (officialOwned && !retireRun(Official, official))) return fail("startup-retire");
        result.ok = true;
        return result;
    } catch (...) { return fail("startup-migration"); }
}
UpgradeStartupResult PrepareStartupUpgrade(const std::wstring& executable, std::optional<bool> savedAutostart) noexcept {
    try {
        SystemPort port;
        return UpgradeStartup(port, executable, savedAutostart, PreviousPreview());
    } catch (...) { return {false, false, "startup-migration"}; }
}
}
