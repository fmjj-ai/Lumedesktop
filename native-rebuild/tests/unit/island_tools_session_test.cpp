#include "apps/shell/dynamic_island_session.h"
#include "apps/shell/island_tools_preferences.h"
#include "platform/windows/dynamic_island/island_tools_data.h"
#include "platform/windows/text_util.h"
#include "vendor/nlohmann/json.hpp"
#include <objbase.h>
#include <wincrypt.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>
#include <vector>

namespace {
using namespace lume;
using Json = nlohmann::json;
void Check(bool value, const char* why) { if (!value) throw std::runtime_error(why); }
struct Files final : settings::IFileStore {
    std::map<std::string, std::string> values;
    bool failWrite = false, failRename = false;
    unsigned writes = 0;
    mutable std::size_t lastLimit = 0;
    bool Read(const std::string& path, std::string& out) const override {
        const auto it=values.find(path);if(it==values.end())return false;out=it->second;return true;
    }
    bool ReadBounded(const std::string& path, std::size_t limit, std::string& out) const override {
        lastLimit=limit;return Read(path,out)&&out.size()<=limit;
    }
    bool Exists(const std::string& path) const override { return values.count(path)!=0; }
    bool Write(const std::string& path,const std::string& value) override {
        ++writes;if(failWrite)return false;values[path]=value;return true;
    }
    bool Rename(const std::string& from,const std::string& to) override {
        if(failRename||!Exists(from))return false;values[to]=values[from];values.erase(from);return true;
    }
    bool Remove(const std::string& path) override { values.erase(path);return true; }
};
Json Send(shell::DynamicIslandSession& session,Json message) {
    message["version"]=1;message["scope"]="island-tools";
    const auto encoded=message.dump();const auto reply=session.HandleTools(std::wstring(encoded.begin(),encoded.end()));
    Check(reply.has_value(),"tools command receives a native acknowledgement");return Json::parse(*reply);
}
Json Snapshot(shell::DynamicIslandSession& session) { return Send(session,{{"action","snapshot"}}); }
Json Set(shell::DynamicIslandSession& session,const char* key,Json value) {
    return Send(session,{{"action","set"},{"key",key},{"value",std::move(value)}});
}
HWND Dispatcher() {
    // A running Lume instance can own an identically named message-only window.
    HWND window=nullptr;
    while((window=FindWindowExW(HWND_MESSAGE,window,L"LumeIslandToolsDispatch",nullptr))!=nullptr){
        DWORD pid=0;
        GetWindowThreadProcessId(window,&pid);
        if(pid==GetCurrentProcessId())return window;
    }
    return nullptr;
}
void NativeDisplayPreferences() {
    using namespace platform::windows;
    Files files;
    shell::DynamicIslandSessionOptions options;
    options.preferencesPath="remake-island.json";
    auto& defaults=options.displayDefaults;
    defaults.topmost=defaults.hoverExpand=defaults.compactCanvas=true;
    defaults.autoHide=false;
    std::vector<IslandMonitor> screens(2);
    screens[0].primary=true;screens[0].identity=L"primary";screens[1].identity=L"second";
    options.monitors=[&] { return screens; };
    {
        shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options,&files);
        Check(session.Display()==defaults&&!session.Running()&&files.writes==0,
              "host defaults require neither a visible island nor a startup write");
        auto next=session.Display();
        next.scalePercent=125;next.topOffsetDip=94;next.lightOutline=true;next.expandedSize=IslandSize::Small;
        next.screen=2;next.screenIdentity=session.Monitors()[1].identity;
        Check(session.SetDisplay(next)&&session.Display()==next,"commit the complete native display choice");
        screens.pop_back();
        session.HandlePage(ui::PageCommand::Ready);
        next.topOffsetDip=120;
        Check(session.SetDisplay(next)&&session.Display().screenIdentity==L"second",
              "changing distance while offline preserves the selected monitor");
        files.failRename=true;
        next.lightOutline=false;
        Check(!session.SetDisplay(next)&&session.Display().lightOutline,
              "failed atomic replacement preserves confirmed settings");
    }
    files.failRename=false;
    shell::DynamicIslandSession restored(GetModuleHandleW(nullptr),options,&files);
    auto next=restored.Display();
    Check(next.scalePercent==125&&next.topOffsetDip==120&&next.lightOutline&&
          next.expandedSize==IslandSize::Small&&next.screenIdentity==L"second"&&next.compactCanvas,
          "display settings and host canvas policy survive restart");
    next.screen=1;next.screenIdentity=L"stale";
    Check(!restored.SetDisplay(next)&&restored.Display().screen==2,"reject a stale monitor menu");
    next=restored.Display();next.scalePercent=151;
    Check(!restored.SetDisplay(next)&&restored.Display().scalePercent==125,"reject out-of-range size");
    next=restored.Display();next.topOffsetDip=121;
    Check(!restored.SetDisplay(next)&&restored.Display().topOffsetDip==120,"reject out-of-range offset");
}
void AutoPopupPreference() {
    Files files;
    shell::DynamicIslandSessionOptions options;
    options.preferencesPath="popup-island.json";
    const std::string path="popup-island-display.json";
    files.values[path]=R"({"version":1,"autoHide":false,"hoverExpand":true})";
    const auto set=[](shell::DynamicIslandSession& session, bool enabled) {
        const auto command=ui::ParsePageCommand(enabled?L"v1|dynamicIsland|autoPopupEnabled|true":
            L"v1|dynamicIsland|autoPopupEnabled|false");
        const auto reply=session.HandlePage(command);
        Check(reply.has_value(),"automatic popup command receives a native acknowledgement");
        return Json::parse(*reply);
    };
    {
        shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options,&files);
        const auto state=Json::parse(session.State());
        Check(state["autoPopupEnabled"]==true&&state["autoHide"]==false&&state["hover"]==true&&files.writes==0,
            "old display preferences default automatic popups to on without rewriting the file");
        const auto reply=set(session,false);
        const auto confirmed=files.values[path];
        Check(reply["saved"]==true&&reply["autoPopupEnabled"]==false&&reply["autoHide"]==false&&reply["hover"]==true&&
            Json::parse(confirmed)["autoPopupEnabled"]==false,"turning automatic popups off saves only the selected behavior");
        for(const bool rename:{false,true}) {
            files.failWrite=!rename;files.failRename=rename;
            const auto failed=set(session,true);
            Check(failed["saved"]==false&&failed["error"]=="save"&&failed["autoPopupEnabled"]==false&&
                files.values[path]==confirmed&&!files.Exists(path+".tmp"),"failed writes and renames keep the confirmed popup preference");
        }
        files.failWrite=files.failRename=false;
    }
    {
        shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options,&files);
        Check(Json::parse(session.State())["autoPopupEnabled"]==false,"new native session restores the disabled preference");
        const auto reply=session.HandlePage(ui::PageCommand::IslandResetAppearance);
        Check(reply&&Json::parse(*reply)["autoPopupEnabled"]==false,"appearance reset preserves the popup preference");
        const auto reset=session.HandlePage(ui::PageCommand::IslandReset);
        Check(reset&&Json::parse(*reset)["saved"]==true&&Json::parse(*reset)["autoPopupEnabled"]==true,
            "resetting all island settings restores the default popup preference");
        Check(set(session,false)["saved"]==true&&set(session,true)["autoPopupEnabled"]==true&&
            Json::parse(files.values[path])["autoPopupEnabled"]==true,"explicitly re-enabling writes the enabled preference");
    }
    files.values[path]=R"({"version":1,"autoPopupEnabled":"false","hoverExpand":true})";
    shell::DynamicIslandSession malformed(GetModuleHandleW(nullptr),options,&files);
    const auto state=Json::parse(malformed.State());
    Check(state["autoPopupEnabled"]==true&&state["hover"]==true,"an invalid popup flag leaves other saved display settings readable");
}
void ResetCurrentStyle() {
    using dynamic_island::ExpandedWidget;
    Files files;
    shell::DynamicIslandSessionOptions options;
    options.preferencesPath="island-reset.json";
    const std::string path="island-reset-display.json";
    const auto layout=dynamic_island::EncodeExpandedLayout({ExpandedWidget::Countdown,ExpandedWidget::Clock});
    const Json customized{{"version",1},{"shape","standard"},{"size","large"},{"material","frosted-glass"},
        {"clockStyle","flip"},{"calendarStyle","chinese-almanac"},{"expandedLayout",layout},{"screen",0},
        {"countdownDate",22000},{"countdownTitle","User countdown"},{"countdownCountUp",true},{"countdownReminder",true},
        {"lastCountdownNoticeDay",22000},{"countdownTextColor",0x123456},{"countdownTextAlpha",113},
        {"countdownBackgroundColor",0x654321},{"countdownBackgroundAlpha",155},
        {"countdownSolidColor",0xabcdef},{"countdownSolidAlpha",198},{"topmost",true},{"hoverExpand",true}};
    const auto reset=[](shell::DynamicIslandSession& session, std::wstring_view message) {
        const auto reply=session.HandlePage(ui::ParsePageCommand(message));
        Check(reply.has_value(),"island reset receives a native acknowledgement");
        return Json::parse(*reply);
    };
    const platform::windows::IslandDisplay defaults;
    for(const std::string_view style:{"standard","violet"}) {
        auto seeded=customized;
        seeded["countdownStyle"]=style;
        files.values[path]=seeded.dump();
        shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options,&files);
        const auto appearance=reset(session,L"v1|dynamicIsland|resetAppearance");
        Check(appearance["saved"]==true&&appearance["shape"]=="standard"&&appearance["size"]=="standard"&&
            appearance["material"]=="none"&&appearance["topmost"]==true,
            "appearance reset keeps shape and display preferences while resetting size and material");
        auto expected=seeded;
        expected["size"]="standard";
        expected["material"]="none";
        const auto appearanceFile=files.values[path];
        const auto appearanceSaved=Json::parse(appearanceFile);
        for(const auto& entry:expected.items())
            Check(appearanceSaved[entry.key()]==entry.value(),"appearance reset preserves other display and countdown values");
        files.failRename=true;
        const auto rejected=reset(session,L"v1|dynamicIsland|reset");
        Check(rejected["saved"]==false&&rejected["error"]=="save"&&rejected["topmost"]==true&&
            files.values[path]==appearanceFile&&!files.Exists(path+".tmp"),"settings reset leaves confirmed values intact if persistence fails");
        files.failRename=false;
        const auto result=reset(session,L"v1|dynamicIsland|reset");
        Check(result["saved"]==true&&result["topmost"]==false&&result["hover"]==false&&result["enabled"]==false,
            "settings reset restores shared interaction defaults and keeps the island disabled");
        expected["topmost"]=false;
        expected["hoverExpand"]=false;
        if(style=="violet") {
            expected["countdownSolidColor"]=defaults.countdownSolidColor;
            expected["countdownSolidAlpha"]=defaults.countdownSolidAlpha;
        } else {
            expected["countdownTextColor"]=defaults.countdownTextColor;
            expected["countdownTextAlpha"]=defaults.countdownTextAlpha;
            expected["countdownBackgroundColor"]=defaults.countdownBackgroundColor;
            expected["countdownBackgroundAlpha"]=defaults.countdownBackgroundAlpha;
        }
        const auto saved=Json::parse(files.values[path]);
        for(const auto& entry:expected.items())
            Check(saved[entry.key()]==entry.value(),"settings reset preserves countdown content and the inactive style's custom palette");
    }
}
void Preferences() {
    Files files;files.values["island.json"]="main settings remain separate";
    shell::IslandToolsPreferences preferences(files,"island.json");
    Check(files.writes==0&&preferences.Snapshot().clipboardLimit==20&&preferences.Error().empty(),"fresh tools settings are read-only defaults");
    const shell::IslandToolsSettings next{false,1000};
    Check(preferences.Commit(next),"all settings atomically save");
    const auto original=files.values["island.json.tools-settings"];
    Check(files.values["island.json"]=="main settings remain separate"&&!files.Exists("island.json.tools-settings.tmp"),"tools save neither touches main preferences nor leaves a temporary file");
    for(bool rename:{false,true}) {
        files.failWrite=!rename;files.failRename=rename;
        Check(!preferences.Commit({true,1})&&preferences.Snapshot().clipboardLimit==1000&&
            !preferences.Snapshot().clipboardEnabled&&preferences.Error()=="save"&&
            files.values["island.json.tools-settings"]==original&&!files.Exists("island.json.tools-settings.tmp"),"write and rename failures preserve confirmed settings and source");
    }
    files.failWrite=files.failRename=false;
    Check(!preferences.Commit({true,0})&&!preferences.Commit({true,1001}),"native preference storage independently rejects capacity bounds");
    shell::IslandToolsPreferences reopened(files,"island.json");
    Check(files.lastLimit==1024&&reopened.Snapshot().clipboardLimit==1000&&!reopened.Snapshot().clipboardEnabled,"bounded preferences reload preserves the confirmed choices");
    for(const auto& invalid:std::vector<std::string>{"{}","null",std::string(1025,'x'),
        R"({"version":1,"preferences":{"clipboardEnabled":false,"stashEnabled":1,"clipboardLimit":20}})",
        R"({"version":1,"preferences":{"clipboardEnabled":false,"stashEnabled":true,"clipboardLimit":0}})",
        R"({"version":1,"preferences":{"clipboardEnabled":false,"stashEnabled":true,"clipboardLimit":20,"extra":1}})",
        R"({"version":1.0,"preferences":{"clipboardEnabled":false,"stashEnabled":true,"clipboardLimit":20}})"}) {
        files.values["bad.json.tools-settings"]=invalid;const auto writes=files.writes;
        shell::IslandToolsPreferences bad(files,"bad.json");
        Check(bad.Error()=="load"&&bad.Snapshot().clipboardEnabled&&bad.Snapshot().clipboardLimit==20&&
            files.writes==writes&&files.values["bad.json.tools-settings"]==invalid,"malformed settings use complete defaults without replacing the original file");
    }
}
void Commands() {
    Files files;shell::DynamicIslandSessionOptions options;options.preferencesPath="mock-island.json";
    shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options,&files);
    auto state=Snapshot(session);const auto defaults=state["preferences"];
    Check(state.size()==8&&state["type"]=="island-tools-state"&&state["items"].empty()&&!state.contains("stashCount")&&
        state["revision"]==0&&defaults==Json{{"clipboardEnabled",true},{"clipboardLimit",20}},"the tools bridge exposes only clipboard settings");
    state=Set(session,"stashEnabled",true);
    Check(state["error"]=="invalid"&&state["saved"]==false&&state["preferences"]==defaults&&files.writes==0,
        "the retired file switch cannot be re-enabled by a bridge command");
    Check(!session.HandleTools(L"{\"scope\":\"other\"}")&&!session.HandleTools(std::wstring(1025,L'x')),"foreign and oversized input is ignored");
    for(const Json& value:std::vector<Json>{0,1001,2.5,"10",true,Json::number_unsigned_t(-1)}) {
        state=Set(session,"clipboardLimit",value);
        Check(state["result"]=="applied"&&!state["saved"].get<bool>()&&state["error"]=="invalid"&&state["preferences"]==defaults,"capacity validation does not mutate confirmed settings");
    }
    state=Set(session,"clipboardLimit",1000);Check(state["saved"]==true&&state["preferences"]["clipboardLimit"]==1000,"bridge applies the maximum supported capacity");
    state=Set(session,"clipboardEnabled",false);Check(state["saved"]==true&&state["preferences"]["clipboardEnabled"]==false,"clipboard opt-out is confirmed");
    files.failRename=true;const auto confirmed=state["preferences"];
    state=Set(session,"clipboardEnabled",true);Check(state["result"]=="applied"&&state["error"]=="save"&&state["saved"]==false&&state["preferences"]==confirmed,"failed bridge save leaves runtime preferences unchanged");
    files.failRename=false;
    for(const char* action:{"copy","remove"}) {
        state=Send(session,{{"action",action},{"id","18446744073709551615"}});
        Check(state["result"]==(std::string(action)=="copy"?"copied":"removed")&&state["error"]=="missing"&&state["saved"]==false,"missing IDs acknowledge their original action");
        for(const auto* id:{"0","01","-1","1.0","18446744073709551616",""})
            Check(Send(session,{{"action",action},{"id",id}})["error"]=="invalid","IDs are exact nonzero uint64 decimal strings");
    }
    Check(!Dispatcher(),"tools bridge creates no persistent dispatcher before an active watch");
    Send(session,{{"action","watch"},{"value",true}});Check(!Dispatcher(),"hidden manager does not create a watcher dispatcher");
    session.SetToolsVisible(true);Send(session,{{"action","watch"},{"value",true}});
    const auto first=Dispatcher();Check(first&&!IsWindowVisible(first),"visible tools page owns only a message-only dispatcher");
    state=Send(session,{{"action","watch"},{"value",false}});
    Check(!IsWindow(first)&&!Dispatcher()&&state["items"].empty(),"leaving tools destroys the watcher and returns no history payload");
    Send(session,{{"action","watch"},{"value",true}});const auto second=Dispatcher();
    session.SetToolsVisible(false);Check(!IsWindow(second)&&!Dispatcher(),"hiding the host cancels tools work even without a frontend message");
    session.SetToolsVisible(true);Send(session,{{"action","watch"},{"value",true}});const auto last=Dispatcher();
    session.Shutdown();Check(!IsWindow(last)&&!session.HandleTools(L"{\"version\":1,\"scope\":\"island-tools\",\"action\":\"snapshot\"}"),"shutdown destroys the dispatcher and ignores late tools commands");
    shell::DynamicIslandSession reopened(GetModuleHandleW(nullptr),options,&files);
    Check(Snapshot(reopened)["preferences"]==confirmed,"new session reloads independently persisted tools preferences");
}
void ClipboardPolicy() {
    using namespace platform::windows;
    using Policy=IslandToolsData::Policy;
    Files files;
    files.values["legacy.json.tools-settings"]=R"({"version":1,"preferences":{"clipboardEnabled":true,"stashEnabled":false,"clipboardLimit":200}})";
    shell::IslandToolsSettings defaults;defaults.clipboardLimit=100;
    shell::IslandToolsPreferences prefs(files,"legacy.json",defaults);
    Check(shell::IslandToolsPreferences(files,"new.json",defaults).Snapshot().clipboardLimit==100,"native default capacity");
    files.values["previous.json.tools-settings"]=R"({"version":1,"preferences":{"clipboardEnabled":true,"stashEnabled":true,"clipboardLimit":48,"history":{"days":7,"order":2,"paused":true,"clearOnExit":false,"flash":false,"links":false,"text":true,"files":true,"images":true}}})";
    shell::IslandToolsPreferences previous(files,"previous.json",defaults);
    const auto migrated=previous.Snapshot();
    Check(!migrated.clipboardEnabled && migrated.clipboardLimit==48 && migrated.history.days==7 &&
          !migrated.history.links && migrated.history.files && previous.Error().empty() && files.writes==0,
          "migrate old switches without losing saved settings or writing at load");
    Check(previous.Commit(migrated) && Json::parse(files.values["previous.json.tools-settings"])["preferences"]["stashEnabled"]==false,
          "a normal v1 save writes the retired file switch as false");
    auto next=prefs.Snapshot();
    Check(next.clipboardLimit==200 && next.clipboardEnabled && next.history.days==0,"preserve legacy capacity and opt-outs");
    auto& policy=next.history;
    policy.days=7;policy.links=false;policy.images=false;policy.files=false;policy.clearOnExit=true;
    policy.order=Policy::Order::MostUsed;
    Check(prefs.Commit(next),"save native clipboard options");
    const auto loaded=shell::IslandToolsPreferences(files,"legacy.json").Snapshot();
    Check(loaded.history.days==7 && loaded.history.order==policy.order && loaded.history.clearOnExit &&
        !loaded.history.links && !loaded.history.files && !loaded.history.images,"restore saved policy");
    IslandToolsData tools;
    IslandClip clip;clip.text=L"first";
    Check(tools.Remember(clip),"first record");
    const auto first=tools.history.front()->id;
    clip.text=L"second";tools.Remember(clip);
    tools.ApplyPreferences(true,200,policy);
    clip.text=L" HTTPS://example.org/path ";
    Check(!tools.Remember(clip),"filter links separately from ordinary text");
    clip.kind=IslandClip::Kind::Image;Check(!tools.Remember(clip),"skip disabled images");
    clip.kind=IslandClip::Kind::Files;Check(!tools.Remember(clip),"skip disabled files");
    Check(tools.MarkUsed(first)&&tools.history.front()->id==first && tools.history.front()->uses==2,"most used wins");
    Check(!tools.Remember(*tools.history.front()) && tools.Remember(*tools.history.front(),true) &&
        tools.history.size()==2 && tools.history.front()->uses==3,"only a fresh clipboard event counts another use of the same item");
    auto older=std::make_shared<IslandClip>(*tools.history.front());
    older->lastUse=older->firstCopy=1;
    tools.history.front()=older;
    policy.order=Policy::Order::FirstCopy;policy.days=0;
    tools.ApplyPreferences(true,200,policy);
    Check(tools.history.back()->id==first && tools.history.size()==2,"sort by first copy");
    policy.days=1;
    tools.ApplyPreferences(true,200,policy);
    Check(!tools.FindClip(first)&&tools.history.size()==1,"expire only old records");
    Check(tools.ClearUnlocked()&&tools.history.empty(),"clear the remaining unlocked history");
}
std::uint64_t AddClip(platform::windows::IslandToolsData& tools,const wchar_t* text) {
    platform::windows::IslandClip clip;clip.text=text;
    Check(tools.Remember(std::move(clip)),"record clipboard fixture");
    return tools.history[tools.LockedCount()]->id;
}
std::vector<std::uint64_t> ClipIds(const platform::windows::IslandToolsData& tools) {
    std::vector<std::uint64_t> ids;
    for(const auto& clip:tools.history)ids.push_back(clip->id);
    return ids;
}
void ClipboardLocks() {
    using namespace platform::windows;
    using Policy=IslandToolsData::Policy;
    IslandToolsData tools;
    Policy policy;policy.order=Policy::Order::MostUsed;
    tools.ApplyPreferences(true,4,policy);
    const auto a=AddClip(tools,L"A"), b=AddClip(tools,L"B"), c=AddClip(tools,L"C"), d=AddClip(tools,L"D");
    Check(tools.ToggleClipLock(a)&&tools.ToggleClipLock(b)&&tools.LockedCount()==2&&
        ClipIds(tools)==std::vector{a,b,d,c},"locks form a stable leading group");
    Check(!tools.CanMoveClip(1,2)&&!tools.MoveClip(2,1)&&!tools.MoveClip(0,4)&&!tools.RemoveClip(a)&&
        !tools.ToggleClipLock(0)&&tools.ClipIndex(0)==tools.history.size(),"reject cross-group moves, protected removal and missing IDs");
    Check(tools.MoveClip(1,0)&&tools.MoveClip(0,1)&&tools.MoveClip(1,0)&&
        ClipIds(tools)==std::vector{b,a,d,c},"move locked entries in both directions");
    Check(!tools.Remember(*tools.FindClip(a))&&tools.Remember(*tools.FindClip(a),true)&&tools.FindClip(a)->uses==2&&
        tools.MarkUsed(c)&&ClipIds(tools)==std::vector{b,a,c,d},"count fresh uses without reordering locks; automatic order still applies to ordinary entries");
    Check(tools.MoveClip(2,3)&&tools.MarkUsed(c)&&tools.FindClip(c)->uses==3&&
        ClipIds(tools)==std::vector{b,a,d,c},"manual ordinary order survives use-count updates");
    for(const auto id:{a,c}) {
        auto old=std::make_shared<IslandClip>(*tools.FindClip(id));
        old->lastUse=1;
        tools.history[tools.ClipIndex(id)]=std::move(old);
    }
    policy.days=1;
    tools.ApplyPreferences(true,4,policy);
    Check(ClipIds(tools)==std::vector{b,a,d}&&!tools.Expire(),"only unlocked entries expire");
    tools.ApplyPreferences(true,1,policy);
    IslandClip blocked;blocked.text=L"new";
    Check(!tools.Remember(blocked)&&tools.ClipboardFull()&&ClipIds(tools)==std::vector{b,a},
        "lowering capacity and rejected captures preserve every lock");
    tools.ApplyPreferences(true,4,policy);
    Check(tools.ToggleClipLock(a)&&!tools.FindClip(a)->locked&&tools.RemoveClip(a),"unlock restores ordinary removal");
    const auto unlocked=AddClip(tools,L"unlocked");
    Check(tools.FindClip(unlocked)&&tools.ClearUnlocked()&&!tools.ClearUnlocked()&&
        ClipIds(tools)==std::vector{b},"clear only unlocked records");
}
void ClipboardManualOrder() {
    namespace fs=std::filesystem;
    using namespace platform::windows;
    using Policy=IslandToolsData::Policy;
    const auto directory=fs::temp_directory_path()/(L"LumeClipOrder-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    fs::create_directory(directory);
    const auto file=directory/L"island.tools";
    Policy policy;policy.order=Policy::Order::MostUsed;
    std::uint64_t a,b,c,d,e;
    {
        IslandToolsData tools(file);
        tools.ApplyPreferences(true,20,policy);
        a=AddClip(tools,L"A");b=AddClip(tools,L"B");c=AddClip(tools,L"C");d=AddClip(tools,L"D");e=AddClip(tools,L"E");
        Check(tools.ToggleClipLock(a)&&tools.ToggleClipLock(b)&&tools.MoveClip(1,0),"set locked order before restart");
        Check(tools.MarkUsed(e)&&tools.MoveClip(2,4)&&ClipIds(tools)==std::vector{b,a,d,c,e},"drag ordinary entry across multiple rows");
        tools.Flush();
    }
    {
        IslandToolsData tools(file);
        tools.ApplyPreferences(true,20,policy);
        Check(tools.LockedCount()==2&&ClipIds(tools)==std::vector{b,a,d,c,e}&&tools.FindClip(e)->uses==2,
            "reopen encrypted storage and apply the nondefault startup policy without sorting either group");
        const auto added=AddClip(tools,L"new");
        Check(tools.MarkUsed(e)&&ClipIds(tools)==std::vector{b,a,added,d,c,e},"new copies enter the ordinary group without disturbing existing order");
        policy.order=Policy::Order::FirstCopy;
        tools.ApplyPreferences(true,20,policy);
        policy.order=Policy::Order::MostUsed;
        tools.ApplyPreferences(true,20,policy);
        Check(tools.history[0]->id==b&&tools.history[1]->id==a&&tools.history[2]->id==e,
            "explicit policy change resumes automatic sorting of ordinary records only");
        tools.ClearUnlocked();tools.Flush();
    }
    {
        IslandToolsData tools(file);
        Check(tools.LockedCount()==2&&ClipIds(tools)==std::vector{b,a},"clearing persists the protected locked group");
    }
    fs::remove(file);fs::remove(directory);
}
// 仅在本测试的临时目录构造旧版加密容器，不接触系统剪贴板。
Json ReadHistory(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);
    std::vector<BYTE> bytes{std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>()};
    DATA_BLOB source{static_cast<DWORD>(bytes.size()),bytes.data()},plain{};
    Check(CryptUnprotectData(&source,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain)!=FALSE,
          "read the encrypted fixture");
    struct Release { DATA_BLOB blob; ~Release(){SecureZeroMemory(blob.pbData,blob.cbData);LocalFree(blob.pbData);} } release{plain};
    return Json::from_cbor(plain.pbData,plain.pbData+plain.cbData);
}
void SeedLegacyHistory(const std::filesystem::path& path,const std::filesystem::path& staged) {
    auto data=ReadHistory(path);
    data.at("files").push_back(text::Utf8(staged.wstring()));
    auto bytes=Json::to_cbor(data);
    DATA_BLOB source{static_cast<DWORD>(bytes.size()),bytes.data()},encrypted{};
    Check(CryptProtectData(&source,L"Lume island tools",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&encrypted)!=FALSE,
          "protect the v1 fixture");
    struct Release { BYTE* data; ~Release(){LocalFree(data);} } release{encrypted.pbData};
    std::ofstream output(path,std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(encrypted.pbData),encrypted.cbData);
    Check(output.good(),"write the v1 fixture");
}
void History() {
    namespace fs=std::filesystem;using namespace platform::windows;
    const auto directory=fs::temp_directory_path()/(L"LumeToolsSession-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    fs::create_directories(directory);const auto preferences=directory/L"island.json";
    const auto history=fs::path(preferences.wstring()+L".tools");
    for(const auto* name:{L"one.txt",L"two.png",L"staged.txt"}){std::ofstream output(directory/name);output<<"local fixture";}
    const std::vector<std::wstring> paths{(directory/L"one.txt").wstring(),(directory/L"two.png").wstring()};
    const auto staged=directory/L"staged.txt";
    std::string textId,fileId;
    {
        IslandToolsData tools(history);IslandClip clip;clip.text=L"本地历史\nclipboard text";tools.Remember(clip);
        textId=std::to_string(tools.history.front()->id);clip={};clip.kind=IslandClip::Kind::Files;
        clip.files=paths;clip.effect=DROPEFFECT_MOVE;
        Check(tools.Remember(clip)&&tools.ToggleClipLock(tools.history.front()->id),"record and lock a cut operation");
        fileId=std::to_string(tools.history.front()->id);tools.Flush();
    }
    SeedLegacyHistory(history,staged);
    {
        std::ofstream output(directory/L"island.json.tools-settings",std::ios::binary);
        output<<R"({"version":1,"preferences":{"clipboardEnabled":true,"stashEnabled":true,"clipboardLimit":48}})";
        Check(output.good(),"write v1 preferences with both tools enabled");
    }
    {
        shell::DynamicIslandSessionOptions options;options.preferencesPath=text::Utf8(preferences.wstring());
        unsigned updates=0;options.notify=[&](const std::wstring& raw){if(Json::parse(raw).value("type","")=="island-tools-state")++updates;};
        shell::DynamicIslandSession session(GetModuleHandleW(nullptr),options);
        auto state=Snapshot(session);
        Check(state["preferences"]==Json{{"clipboardEnabled",true},{"clipboardLimit",48}}&&state["error"]=="",
              "a v1 file opt-in does not change clipboard recording or capacity");
        Check(state["items"].size()==2&&!state.contains("stashCount")&&state["items"][0]["locked"]==true&&
              state.dump().find("staged.txt")==std::string::npos,"restore only clipboard records from the v1 container");
        Check(ReadHistory(history).at("files").size()==1,"opening the v1 container does not rewrite it");
        Check(state["items"][0]["id"]==fileId&&state["items"][0]["kind"]=="files"&&state["items"][0]["detail"].get<std::string>().find("one.txt")!=std::string::npos&&
            state["items"][1]["id"]==textId&&state["items"][1]["text"]==text::Utf8(L"本地历史\nclipboard text"),"snapshot preserves stable string IDs, native file kind and Unicode text");
        session.SetToolsVisible(true);Send(session,{{"action","watch"},{"value",true}});
        SendMessageW(Dispatcher(),WM_TIMER,1,0);Check(updates==1,"active watcher updates reach the UI-thread notify port");
        state=Send(session,{{"action","remove"},{"id",textId}});
        Check(state["result"]=="removed"&&state["error"]==""&&state["saved"]==true&&state["items"].size()==1&&state["items"][0]["id"]==fileId,"remove addresses stable ID and keeps the other history item");
        Check(Send(session,{{"action","watch"},{"value",false}})["items"].empty(),"watch cancellation never reserializes private history");
        const auto before=updates;session.SetToolsVisible(false);
        MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
        Check(updates==before,"no queued watcher work survives route exit or host hiding");
    }
    {
        const IslandToolsData restored(history);
        Check(restored.history.size()==1&&restored.LockedCount()==1&&std::to_string(restored.history.front()->id)==fileId&&
              restored.history.front()->kind==IslandClip::Kind::Files&&restored.history.front()->effect==DROPEFFECT_MOVE&&
              restored.history.front()->files==paths,"saved clipboard files retain their paths, lock and cut operation");
        Check(ReadHistory(history).at("files")==Json::array(),"the v1 root file list stays empty on a clipboard save");
        std::ifstream source(staged,std::ios::binary);
        Check(std::string(std::istreambuf_iterator<char>(source),{})=="local fixture","the original file remains intact");
    }
    fs::remove(history);fs::remove(fs::path(preferences.wstring()+L".tools-settings"));
    for(const auto* name:{L"one.txt",L"two.png",L"staged.txt"})fs::remove(directory/name);
    fs::remove(directory);
}
}
int main() {
    try {
        Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),"initialize native apartment");
        NativeDisplayPreferences();ResetCurrentStyle();AutoPopupPreference();Preferences();Commands();
        ClipboardPolicy();ClipboardLocks();ClipboardManualOrder();History();CoUninitialize();
        std::cout<<"PASS style reset, popup preference, tools settings, protocol, local history and watcher lifecycle\n";return 0;
    }catch(const std::exception& error){std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
}
