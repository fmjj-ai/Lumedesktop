#include "apps/settings-shell/upgrade_startup.h"
#include <map>
#include <stdexcept>
#include <iostream>
using namespace lume;
using namespace lume::remake;
using application_settings::StartupEntry;
using application_settings::SameStartupEntry;
using application_settings::EnabledStartupEntry;
namespace {
void Check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
struct Port final : UpgradeStartupPort {
    std::map<std::wstring, StartupEntry> run, approved;
    std::map<std::wstring, UpgradeStartupTask> tasks;
    std::map<std::wstring, unsigned> taskReads;
    std::wstring_view failTaskRead;
    bool failWrite=false, failTask=false;
    unsigned writes=0, removals=0;
    bool ReadValue(std::wstring_view name, bool approval, StartupEntry& out) override {
        out=(approval?approved:run)[std::wstring(name)];return true;
    }
    bool ReplaceValue(std::wstring_view name, bool approval, const StartupEntry& before, const StartupEntry& after) override {
        auto& value=(approval?approved:run)[std::wstring(name)];
        if (!SameStartupEntry(value,before) || failWrite) return false;
        value=after;++writes;return true;
    }
    bool ReadTask(std::wstring_view name, UpgradeStartupTask& out) override {
        const std::wstring key(name);
        ++taskReads[key];
        if (name == failTaskRead) return false;
        out = tasks[key];
        return true;
    }
    bool RemoveTask(std::wstring_view name, const UpgradeStartupTask&) override {
        if (failTask) return false;
        tasks.erase(std::wstring(name));
        ++removals;
        return true;
    }
};
StartupEntry Entry(const wchar_t* path) { return EnabledStartupEntry(L"\""+std::wstring(path)+L"\" --tray-only"); }
StartupEntry Approval(unsigned char first=3) {return {true,3,{first,0,6,9,12,13,0,3,0,0,0,0}};}
constexpr wchar_t exe[]=L"D:\\Lume\\LumeShell.exe";
constexpr wchar_t old[]=L"D:\\Lume\\LumeRemake.exe";
void Existing() {
    Port p;p.run[L"OrbitDesk"]=Entry(exe);p.approved[L"OrbitDesk"]=Approval();
    auto result=UpgradeStartup(p,exe,true);
    Check(result.ok&&!result.changed&&!p.writes,"original startup identity is already canonical");
    Check(SameStartupEntry(p.approved[L"OrbitDesk"],Approval()),"original TaskManager disable bytes remain unchanged");
}
void Preview() {
    Port p;p.run[L"OrbitDesk.Preview"]=Entry(old);p.approved[L"OrbitDesk.Preview"]=Approval();
    p.tasks[L"OrbitDesk.Preview"]={true,true,true,true,old,L"--tray-only"};
    auto result=UpgradeStartup(p,exe,true);
    Check(result.ok&&result.changed&&!p.run[L"OrbitDesk.Preview"].exists&&p.removals==1,"owned preview entry and task retire");
    Check(SameStartupEntry(p.run[L"OrbitDesk"],Entry(exe)),"replacement uses the canonical executable");
    Check(SameStartupEntry(p.approved[L"OrbitDesk"],Approval()),"preview TaskManager disable bytes transfer exactly");
    Check(UpgradeStartup(p,exe,true).ok,"repeated launch is harmless");
}
void Off() {
    Port p;p.run[L"OrbitDesk.Preview"]=Entry(old);p.tasks[L"OrbitDesk.Preview"]={true,true,true,true,old,L"--tray-only"};
    Check(UpgradeStartup(p,exe,false).ok&&!p.run[L"OrbitDesk"].exists&&!p.run[L"OrbitDesk.Preview"].exists,
        "saved off remains off while retired tasks stop starting the client");
    Port q;q.run[L"OrbitDesk"]=Entry(exe);q.run[L"OrbitDesk.Preview"]=Entry(old);
    q.approved[L"OrbitDesk"]=Approval();q.approved[L"OrbitDesk.Preview"]=Approval(2);
    Check(UpgradeStartup(q,exe,true).ok&&SameStartupEntry(q.approved[L"OrbitDesk"],Approval()),
        "enabled preview never re-enables an original TaskManager-disabled entry");
}
void Boundaries() {
    Port p;p.run[L"OrbitDesk"]=Entry(L"E:\\Other\\LumeShell.exe");p.run[L"OrbitDesk.Preview"]=Entry(old);
    Check(UpgradeStartup(p,exe,true).ok&&!p.writes&&p.run[L"OrbitDesk.Preview"].exists,"other original install is retained");
    Port q;q.run[L"OrbitDesk.Preview"]=Entry(L"E:\\Other\\LumeRemake.exe");
    Check(UpgradeStartup(q,exe,true).ok&&!q.writes,"other preview install is retained");
    Port r;r.run[L"OrbitDesk.Preview"]=Entry(L"C:\\Programs\\Preview\\LumeRemake.exe");
    Check(UpgradeStartup(r,exe,true,L"C:\\Programs\\Preview\\LumeRemake.exe").ok&&r.writes,
        "explicit registered previous preview can follow the installer to D");
    Port s;s.run[L"OrbitDesk.Preview"]=Entry(old);s.tasks[L"OrbitDesk.Preview"]={true,false,true,true,old,L"--tray-only"};
    Check(UpgradeStartup(s,exe,true).ok&&!s.removals,"another task principal is preserved");
    Port t;t.run[L"OrbitDesk.Preview"]=Entry(old);t.tasks[L"OrbitDesk.Preview"]={true,true,true,true,old,L"--custom"};
    Check(UpgradeStartup(t,exe,true).ok&&!t.removals,"custom task arguments remain untouched");
}
void Recovery() {
    Port p;p.run[L"OrbitDesk.Preview"]=Entry(old);p.failWrite=true;
    Check(!UpgradeStartup(p,exe,true).ok&&p.run[L"OrbitDesk.Preview"].exists&&!p.removals,"write failure retains source startup");
    p.failWrite=false;p.failTask=true;p.tasks[L"OrbitDesk.Preview"]={true,true,true,true,old,L"--tray-only"};
    Check(!UpgradeStartup(p,exe,true).ok&&p.run[L"OrbitDesk.Preview"].exists,"task failure leaves source for retry");
    p.failTask=false;
    Check(UpgradeStartup(p,exe,true).ok&&!p.run[L"OrbitDesk.Preview"].exists,"retry completes without losing intent");
    Port q;q.tasks[L"OrbitDesk.Preview"]={true,true,true,false,old,L"--tray-only"};
    Check(UpgradeStartup(q,exe,true).ok&&!q.tasks[L"OrbitDesk.Preview"].exists&&q.approved[L"OrbitDesk"].bytes[0]==3,
        "disabled orphan task is retired and stays Windows-disabled in the canonical namespace");
    Port r;r.run[L"OrbitDesk.Preview"]=EnabledStartupEntry(L"\"D:\\Lume\\LumeRemake.exe\" --custom");
    Check(UpgradeStartup(r,exe,true).ok&&!r.writes,"unrecognized Run arguments are retained");
}
void Official() {
    Port p;
    p.run[L"Lume"] = Entry(L"d:/lume/lumeshell.exe");
    p.run[L"OrbitDesk.Preview"] = Entry(old);
    p.run[L"OrbitDesk"] = Entry(exe);
    p.approved[L"Lume"] = Approval();
    p.approved[L"OrbitDesk"] = Approval(2);
    p.tasks[L"Lume"] = {true,true,true,true,exe,L"--tray-only"};
    p.tasks[L"OrbitDesk.Preview"] = {true,true,true,true,old,L"--tray-only"};
    const auto result = UpgradeStartup(p,exe);
    Check(result.ok && result.changed && p.writes == 3 && p.removals == 2 &&
        !p.run[L"Lume"].exists && !p.run[L"OrbitDesk.Preview"].exists &&
        !p.tasks[L"Lume"].exists && !p.tasks[L"OrbitDesk.Preview"].exists,
        "matching sources retire without rewriting an already canonical Run entry");
    Check(SameStartupEntry(p.run[L"OrbitDesk"],Entry(exe)) &&
        SameStartupEntry(p.approved[L"OrbitDesk"],Approval()), "official Windows disable bytes transfer exactly");
    const auto repeated = UpgradeStartup(p,exe);
    Check(repeated.ok && !repeated.changed && p.writes == 3 && p.removals == 2,
        "official migration is idempotent");

    Port q;
    q.tasks[L"Lume"] = {true,true,true,false,exe,L"--tray-only"};
    Check(UpgradeStartup(q,exe).ok && q.removals == 1 && SameStartupEntry(q.run[L"OrbitDesk"],Entry(exe)) &&
        q.approved[L"OrbitDesk"].bytes.size() == 12 && q.approved[L"OrbitDesk"].bytes.front() == 3,
        "a disabled official task without a Run entry stays disabled");

    Port r;
    r.run[L"Lume"] = Entry(exe);
    r.run[L"OrbitDesk"] = Entry(exe);
    Check(UpgradeStartup(r,exe,false).ok && !r.run[L"OrbitDesk"].exists && !r.run[L"Lume"].exists,
        "saved off is not replaced with the official registration");
}
void OfficialBoundaries() {
    constexpr wchar_t other[] = L"E:\\Other\\LumeShell.exe";
    constexpr wchar_t previous[] = L"C:\\Programs\\Preview\\LumeRemake.exe";
    for (const auto* path : {other, old, previous}) {
        Port p;
        p.run[L"Lume"] = Entry(path);
        Check(UpgradeStartup(p,exe,true,previous).ok && !p.writes && !p.taskReads[L"Lume"] &&
            SameStartupEntry(p.run[L"Lume"],Entry(path)), "foreign or preview Run path under Lume is left alone");
        Port q;
        q.tasks[L"Lume"] = {true,true,true,true,path,L"--tray-only"};
        Check(UpgradeStartup(q,exe,true,previous).ok && !q.writes && !q.removals,
            "foreign or preview task path under Lume is left alone");
    }
    Port p;
    p.run[L"Lume"] = EnabledStartupEntry(L"\"D:\\Lume\\LumeShell.exe\" --custom");
    Check(UpgradeStartup(p,exe).ok && !p.writes && !p.taskReads[L"Lume"], "official Run requires exact tray arguments");
    for (const auto& task : {UpgradeStartupTask{true,false,true,true,exe,L"--tray-only"},
            UpgradeStartupTask{true,true,false,true,exe,L"--tray-only"},
            UpgradeStartupTask{true,true,true,true,exe,L"--custom"},
            UpgradeStartupTask{true,true,true,true,other,L"--tray-only"}}) {
        Port q;
        q.run[L"Lume"] = Entry(exe);
        q.tasks[L"Lume"] = task;
        Check(UpgradeStartup(q,exe).ok && !q.run[L"Lume"].exists && !q.removals,
            "migrating an owned Run entry does not retire an unrelated task");
    }
    Port r;
    r.run[L"OrbitDesk"] = Entry(other);
    r.run[L"Lume"] = Entry(exe);
    Check(UpgradeStartup(r,exe).ok && !r.writes && r.taskReads.empty() && r.run[L"Lume"].exists,
        "a foreign canonical entry blocks migration before probing tasks");
    Port s;
    s.run[L"OrbitDesk.Preview"] = Entry(other);
    s.run[L"Lume"] = Entry(exe);
    Check(UpgradeStartup(s,exe).ok && !s.run[L"Lume"].exists &&
        SameStartupEntry(s.run[L"OrbitDesk.Preview"],Entry(other)), "official migration leaves a foreign preview intact");
}
void OfficialPreflight() {
    Port p;
    p.failTaskRead = L"Lume";
    const auto normal = UpgradeStartup(p,exe);
    Check(normal.ok && !normal.changed, "an optional official task probe cannot block normal startup");
    p.run[L"OrbitDesk.Preview"] = Entry(old);
    Check(UpgradeStartup(p,exe).ok && !p.run[L"OrbitDesk.Preview"].exists,
        "an optional official task probe cannot block existing preview migration");

    Port q;
    q.run[L"Lume"] = Entry(exe);
    q.run[L"OrbitDesk.Preview"] = Entry(old);
    q.failTaskRead = L"Lume";
    const auto preflight = UpgradeStartup(q,exe);
    Check(!preflight.ok && preflight.error == "startup-task-read" && !q.writes && !q.removals &&
        q.run[L"Lume"].exists && q.run[L"OrbitDesk.Preview"].exists, "known official source is checked before any writes");
    q.failTaskRead = {};
    q.tasks[L"Lume"] = {true,true,true,true,exe,L"--tray-only"};
    q.failTask = true;
    const auto retirement = UpgradeStartup(q,exe);
    Check(!retirement.ok && retirement.error == "startup-task-retire" &&
        q.run[L"Lume"].exists && q.tasks[L"Lume"].exists, "failed task retirement keeps the source Run entry for retry");
    q.failTask = false;
    Check(UpgradeStartup(q,exe).ok && !q.run[L"Lume"].exists && !q.tasks[L"Lume"].exists,
        "retry completes official retirement");
}
}
int main(){try{Existing();Preview();Off();Boundaries();Recovery();Official();OfficialBoundaries();OfficialPreflight();
std::cout<<"PASS: official and preview startup migration, disabled state, ownership, failure and retry\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
