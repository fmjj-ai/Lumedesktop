#include "platform/windows/dock/launchpad_window.h"
#include "platform/windows/dock/launchpad_reveal.h"
#include "platform/windows/fullscreen_overlay.h"
#include "platform/windows/widget_ui/window_layer_policy.h"
#include "platform/windows/menu_bar/menu_bar_runtime.h"
#include <objbase.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace lume;
namespace win = platform::windows;
void Check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
void Pump(unsigned ms = 100) {
    const auto end = GetTickCount64() + ms;
    do {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message); DispatchMessageW(&message);
        }
        Sleep(1);
    } while (GetTickCount64() < end);
}
void Click(win::LaunchpadWindow& pad, float x, float y) {
    const auto dpi = static_cast<int>(GetDpiForWindow(pad.Handle()));
    const auto point = MAKELPARAM(MulDiv(static_cast<int>(x), dpi, 96), MulDiv(static_cast<int>(y), dpi, 96));
    SendMessageW(pad.Handle(), WM_LBUTTONDOWN, MK_LBUTTON, point);
    SendMessageW(pad.Handle(), WM_LBUTTONUP, 0, point);
}
void Wheel(HWND window, UINT message, int delta) {
    SendMessageW(window, message, MAKEWPARAM(0, static_cast<WORD>(delta)), 0);
}
void CheckReveal() {
    // An off-centre tile crosses both horizontal and vertical strip boundaries.
    // Follow its rendered pixels, including colours, through a forward/reverse
    // motion. The fixed frame must be clean when the tile returns to rest.
    constexpr unsigned w = 641, h = 361, red = 0xffe04729, fill = 0x01000000;
    win::WidgetBitmap src{w, h, std::vector<std::uint32_t>(w * h, fill)};
    for (int y = 38; y < 70; ++y)
        std::fill_n(src.pixels.begin() + y * w + 21, 32, red);
    win::LaunchpadRevealRaster raster;
    std::vector<std::uint32_t> frame(w * h);
    const auto sample = [&](float progress) {
        raster.Draw(src, frame.data(), win::LaunchpadReveal::At(progress, float(w), float(h)), 92);
        int count = 0, x = 0, y = 0;
        for (unsigned i = 0; i < frame.size(); ++i) {
            if (frame[i] != red) continue;
            ++count;
            x += i % w;
            y += i / w;
        }
        Check(count > 750 && count <= 1024 && (frame.front() >> 24) == 92 &&
              frame.front() == frame.back(), "reveal retains a solid tile and dims both monitor edges equally");
        return POINT{x / count, y / count};
    };
    const auto early = sample(.1f), middle = sample(.5f), late = sample(.95f), reverse = sample(.5f);
    Check(early.x > middle.x && middle.x > late.x && early.y > middle.y && middle.y > late.y &&
          reverse.x == middle.x && reverse.y == middle.y, "grid rises and expands, retracing its path on reversal");
    raster.Draw(src, frame.data(), win::LaunchpadReveal::At(1, float(w), float(h)), 0);
    Check(frame == src.pixels, "resting raster is pixel-exact with no trails");
}
void Run() {
    CheckReveal();
    for (unsigned dpi : {96u, 120u, 192u}) {
        const auto layout = win::LaunchpadWindow::MaximizedLayoutFor({-2560, -1440, 0, 0}, dpi);
        Check(std::abs(layout.search.x + layout.search.width / 2 - layout.width / 2) < .1,
            "fullscreen search is horizontally centered across DPI");
        Check(layout.grid.y >= layout.search.y + layout.search.height && layout.page.y >= layout.grid.y + layout.grid.height &&
            layout.page.y + layout.page.height < layout.height - 70, "grid and paging leave room for the Dock");
        Check(layout.maximize.width == 0, "fullscreen has no panel restore control");
    }
    unsigned opens = 0, pageChanges = 0;
    std::vector<dock::Entry> entries;
    for (int i = 0; i < 100; ++i)
        entries.push_back({"C:\\LumeFixture\\app" + std::to_string(i) + ".exe", "App " + std::to_string(i)});
    win::LaunchpadPorts ports;
    ports.entries = [&] { return entries; };
    ports.filter = [](const auto& source, const auto& query) {
        auto result = source;
        result.erase(std::remove_if(result.begin(), result.end(), [&](const auto& entry) {
            return entry.name.find(query) == std::string::npos;
        }), result.end());
        return result;
    };
    ports.open = [&](const auto&) { ++opens; };
    ports.pageChanged = [&] { ++pageChanges; };
    win::MenuBarRuntime bar;
    win::MenuBarRuntime::Options barOptions;
    barOptions.instance = GetModuleHandleW(nullptr);
    barOptions.systemEffects = false;
    barOptions.foregroundWindow = [] { return static_cast<HWND>(nullptr); };
    menu_bar::Preferences barPreferences;
    barPreferences.enabled = true;
    barPreferences.allDisplays = true;
    barPreferences.hideFullscreen = false;
    Check(bar.Initialize(barOptions, barPreferences), "start the menu bar on every available display");
    const auto checkBars = [&] {
        const auto handles = bar.Handles();
        Check(!handles.empty(), "the menu bar has at least one display");
        for (const auto handle : handles)
            Check(IsWindowVisible(handle) && win::OverlayBarOpacity(MonitorFromWindow(handle, MONITOR_DEFAULTTONEAREST)) == 255,
                "the classic launchpad does not hide or fade menu bars");
    };
    win::LaunchpadWindow pad(GetModuleHandleW(nullptr), ports);
    Check(pad.SetMaximized(true) && pad.Show({}, false, dock::Edge::Bottom, true),
        "a saved maximized preference still opens the classic panel");
    pad.Settle(); Pump();
    checkBars();
    Check(bar.Apply(barPreferences), "the menu bar can rebuild while the classic panel is open");
    checkBars();
    MONITORINFO monitor{sizeof(monitor)};
    RECT bounds{};
    const auto dpi = GetDpiForWindow(pad.Handle());
    const auto dip = [dpi](int value) { return MulDiv(value, dpi, 96); };
    Check(GetMonitorInfoW(MonitorFromWindow(pad.Handle(), MONITOR_DEFAULTTONEAREST), &monitor) &&
        GetWindowRect(pad.Handle(), &bounds) && !pad.Maximized() && !pad.CoversScreen(),
        "the native window is not a fullscreen overlay");
    const RECT work = monitor.rcWork;
    Check(bounds.right - bounds.left == std::min(dip(900), static_cast<int>(work.right - work.left) - dip(40)) &&
        bounds.bottom - bounds.top == std::min(dip(540), static_cast<int>(work.bottom - work.top) - 2 * dip(16)) &&
        bounds.bottom == work.bottom - dip(16), "classic dimensions and bottom gap are DPI-aware");
    Check(pad.Pages() > 1 && pad.Page() == 0, "large app inventory has multiple pages");
    const auto layout = win::LaunchpadWindow::LayoutFor((bounds.right - bounds.left) * 96.f / dpi,
        (bounds.bottom - bounds.top) * 96.f / dpi);
    const unsigned initialPageChanges = pageChanges;
    Click(pad, layout.next.x + layout.next.width / 2, layout.next.y + layout.next.height / 2);
    Check(pad.Page() == 1 && pageChanges == initialPageChanges + 1, "the next arrow changes page and requests the new icons");
    Click(pad, layout.previous.x + layout.previous.width / 2, layout.previous.y + layout.previous.height / 2);
    Check(pad.Page() == 0 && pageChanges == initialPageChanges + 2, "the previous arrow returns to the first page");
    Wheel(pad.SearchHandle(), WM_MOUSEHWHEEL, 30);
    Check(pad.Page() == 0, "partial wheel ticks do not turn the classic page");
    Wheel(pad.Handle(), WM_MOUSEHWHEEL, 90);
    Check(pad.Page() == 1 && pageChanges == initialPageChanges + 3,
        "wheel ticks accumulate to one page including over the search box");
    SetWindowTextW(pad.SearchHandle(), L"App 99"); Pump();
    Check(pad.Pages() == 1 && pad.PageEntries().size() == 1 && pad.PageEntries().front().name == "App 99",
        "native search filters classic launchpad entries");
    pad.Settle();
    const auto first = win::LaunchpadWindow::Cell(layout, 0);
    Click(pad, first.x + first.width / 2, first.y + first.height / 2);
    Check(opens == 1 && !pad.Visible(), "app click dispatches once and closes the panel");
    checkBars();

    const auto reopen = [&] {
        Check(pad.Show({}, false, dock::Edge::Bottom, true), "reopen the classic panel");
        pad.Settle();
        checkBars();
    };
    reopen();
    SendMessageW(pad.Handle(), WM_KEYDOWN, VK_ESCAPE, 0);
    Check(!pad.Visible() && !pad.CoversScreen(), "Escape closes without taking over a display");
    reopen();
    SendMessageW(pad.Handle(), WM_DISPLAYCHANGE, 32, 0);
    Check(!pad.Visible() && !IsWindowVisible(pad.Handle()), "a display change closes the panel");
    checkBars();
    pad.Stop();

    win::LaunchpadWindow collection(GetModuleHandleW(nullptr), ports, win::LaunchpadWindow::Presentation::CollectionPopup);
    Check(collection.SetMaximized(true) && collection.Show({}, false, dock::Edge::Bottom, true), "Dock collection still opens");
    collection.Settle(); Pump();
    Check(GetWindowRect(collection.Handle(), &bounds) && !collection.Maximized() && !collection.CoversScreen() &&
        bounds.right - bounds.left <= dip(390), "Dock collection keeps its independent compact layout");
    checkBars();
    collection.Stop();
    bar.Shutdown();
}
}
int wmain(int argc, wchar_t** argv) {
    if (argc == 1) {
        const auto name = L"LumeClassicLaunchpad-" + std::to_wstring(GetCurrentProcessId());
        const auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!desktop) return 2;
        STARTUPINFOW startup{sizeof(startup)}; startup.lpDesktop = const_cast<wchar_t*>(name.c_str());
        PROCESS_INFORMATION child{};
        auto command = std::wstring(L"\"") + argv[0] + L"\" --isolated";
        DWORD code = 1;
        if (CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &child)) {
            if (WaitForSingleObject(child.hProcess, 30000) == WAIT_OBJECT_0) GetExitCodeProcess(child.hProcess, &code);
            else TerminateProcess(child.hProcess, 1);
            CloseHandle(child.hThread); CloseHandle(child.hProcess);
        }
        CloseDesktop(desktop); return static_cast<int>(code);
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 2;
    win::window_layer::contextReader = [] { return win::window_layer::Context{}; };
    int result = 0;
    try { Run(); } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; result = 1; }
    win::window_layer::contextReader = {}; CoUninitialize();
    if (!result) std::cout << "PASS: classic panel bounds, search, arrow pagination, app activation, display changes and independent collections\n";
    return result;
}
