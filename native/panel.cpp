#include "app.h"
#include <commctrl.h>
#include <MddBootstrap.h>
#include <microsoft.ui.xaml.window.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {

using namespace winrt;
using namespace Microsoft::UI;
using namespace Xaml;
using namespace Xaml::Controls;
using namespace Xaml::Controls::Primitives;

constexpr wchar_t RunKey[] = LR"(Software\Microsoft\Windows\CurrentVersion\Run)";
constexpr wchar_t RunName[] = L"Mechrevo.ChargeLimit";
enum class Notice { Info, Warning, Success, Saving };

const wchar_t* saveStartup(bool enabled, const std::wstring& registered) {
    if (!enabled) {
        if (registered.empty()) return nullptr;
        const auto status = RegDeleteKeyValueW(HKEY_CURRENT_USER, RunKey, RunName);
        if (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) return nullptr;
        return L"无法移除启动项，请检查权限";
    }

    const auto path = executablePath();
    if (path.empty()) return L"无法获取程序路径";
    const auto command = L"\"" + path + L"\" --tray";
    if (command == registered) return nullptr;
    // Windows limits the entire Run command line to 260 characters.
    if (command.size() > MAX_PATH) return L"路径过长，请将程序移至较短的路径";
    const auto bytes = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
    if (RegSetKeyValueW(HKEY_CURRENT_USER, RunKey, RunName, REG_SZ, command.c_str(), bytes) != ERROR_SUCCESS)
        return L"无法保存启动项，请检查权限";
    return nullptr;
}

hstring panelMarkup() {
    auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(2), RT_RCDATA);
    auto data = LoadResource(nullptr, resource);
    auto bytes = static_cast<const char*>(LockResource(data));
    if (!bytes) throw_last_error();
    return to_hstring(std::string_view(bytes, SizeofResource(nullptr, resource)));
}

struct ChargePanel : ApplicationT<ChargePanel, Markup::IXamlMetadataProvider> {
    HWND tray;
    HWND hwnd = nullptr;
    XamlTypeInfo::XamlControlsXamlMetaDataProvider metadata;
    Window window{nullptr};
    Grid root{nullptr};
    std::vector<ToggleButton> buttons;
    charge::State current;
    std::wstring registeredStartup;
    int selection = -1;
    bool writing = false;

    explicit ChargePanel(HWND owner) : tray(owner) {}

    auto GetXamlType(const Windows::UI::Xaml::Interop::TypeName& type) {
        return metadata.GetXamlType(type);
    }

    auto GetXamlType(const hstring& name) { return metadata.GetXamlType(name); }
    auto GetXmlnsDefinitions() { return metadata.GetXmlnsDefinitions(); }

    template<typename T>
    T control(const wchar_t* name) const {
        return root.FindName(name).as<T>();
    }

    void startupError(const wchar_t* error) {
        auto hint = control<TextBlock>(L"StartupHint");
        hint.Text(error);
        hint.Visibility(Visibility::Visible);
        if (hwnd) fitWindow();
    }

    void loadStartup() {
        auto startup = control<CheckBox>(L"StartAtLogin");
        wchar_t command[MAX_PATH + 1]{};
        DWORD bytes = sizeof(command);
        const auto status = RegGetValueW(HKEY_CURRENT_USER, RunKey, RunName, RRF_RT_REG_SZ,
                                         nullptr, command, &bytes);
        if (status == ERROR_SUCCESS) {
            registeredStartup = command;
            startup.IsChecked(!registeredStartup.empty());
        } else if (status != ERROR_FILE_NOT_FOUND) {
            startup.IsEnabled(false);
            startupError(L"无法读取 Windows 启动项");
        }
    }

    void finish() {
        if (writing) return;
        const auto startup = control<CheckBox>(L"StartAtLogin");
        if (startup.IsEnabled()) {
            if (auto error = saveStartup(startup.IsChecked().Value(), registeredStartup)) {
                startupError(error);
                return;
            }
        }
        window.Close();
    }

    void updatePower() {
        const Battery battery(current);
        control<TextBlock>(L"Level").Text(battery.percent);
        control<TextBlock>(L"Power").Text(battery.status);
        control<TextBlock>(L"CurrentLimit").Text(limitText(current));
        control<ProgressRing>(L"Meter").Value(std::max(0, battery.level));
    }

    void showMessage(const hstring& text, Notice type = Notice::Info) {
        const auto visible = [type](Notice icon) {
            return type == icon ? Visibility::Visible : Visibility::Collapsed;
        };
        control<FontIcon>(L"Info").Visibility(visible(Notice::Info));
        control<FontIcon>(L"Warning").Visibility(visible(Notice::Warning));
        control<FontIcon>(L"Success").Visibility(visible(Notice::Success));
        control<ProgressRing>(L"Saving").IsActive(type == Notice::Saving);
        control<TextBlock>(L"Message").Text(text);
    }

    void select(int percent) {
        selection = percent;
        const bool available = current.limit >= 0 && !writing;
        for (size_t i = 0; i < buttons.size(); ++i) {
            buttons[i].IsEnabled(available);
            buttons[i].IsChecked(charge::choices[i] == selection);
        }
        const bool changed = current.limit >= 0 && selection > 0 && selection != current.selected();
        auto applyButton = control<Button>(L"Apply");
        auto done = control<Button>(L"Done");
        applyButton.Visibility(changed ? Visibility::Visible : Visibility::Collapsed);
        applyButton.IsEnabled(changed && !writing);
        if (changed) done.ClearValue(FrameworkElement::StyleProperty());
        else done.Style(applyButton.Style());
        done.IsEnabled(!writing);
        control<Button>(L"Refresh").IsEnabled(!writing);
        control<Button>(L"ClosePanel").IsEnabled(!writing);

        if (writing) showMessage(L"正在设置充电上限，约需 10 秒…", Notice::Saving);
        else if (!available) showMessage(L"无法读取 EC，请检查驱动后刷新", Notice::Warning);
        else if (!changed) showMessage(L"选择 100% 可取消限充");
        else if (selection == 100) showMessage(L"点击「应用上限」取消限充");
        else showMessage(L"点击「应用上限」设为 " + to_hstring(selection) + L"%");
    }

    void refresh(int requested = 0) {
        if (writing) return;
        current = charge::readState();
        updatePower();
        select(requested > 0 ? requested : current.selected());
        PostMessageW(tray, RefreshTray, 0, 0);
    }

    fire_and_forget apply() {
        if (writing || current.limit < 0 || selection == current.selected()) co_return;
        auto lifetime = get_strong();
        auto queue = window.DispatcherQueue();
        const auto before = current;
        const int target = selection;
        writing = true;
        select(target);
        co_await resume_background();
        const auto error = charge::apply(target, before);
        queue.TryEnqueue([this, lifetime, error, target] {
            writing = false;
            refresh();
            if (error) showMessage(error, Notice::Warning);
            else if (current.selected() != target) showMessage(L"请刷新确认当前上限", Notice::Warning);
            else showMessage(target == 100 ? L"已取消限充" : L"充电上限已生效", Notice::Success);
        });
    }

    static LRESULT CALLBACK messages(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                     UINT_PTR, DWORD_PTR context) {
        auto& self = *reinterpret_cast<ChargePanel*>(context);
        switch (msg) {
        case SelectLimit:
            self.refresh(static_cast<int>(wp));
            return 0;
        case PowerChanged:
            if (wp == PBT_APMRESUMEAUTOMATIC) self.refresh();
            else self.updatePower();
            return 0;
        case WM_CLOSE:
            if (self.writing) return 0;
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, messages, 1);
            break;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    void fitWindow() {
        constexpr int width = 412;
        root.Measure({width, std::numeric_limits<float>::infinity()});
        const auto dpi = GetDpiForWindow(hwnd);
        const int height = static_cast<int>(std::ceil(root.DesiredSize().Height * dpi / 96.0));
        auto appWindow = window.AppWindow();
        appWindow.ResizeClient({MulDiv(width, dpi, 96), height});

        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        const auto size = appWindow.Size();
        const int gap = MulDiv(12, dpi, 96);
        appWindow.Move({monitor.rcWork.right - size.Width - gap, monitor.rcWork.bottom - size.Height - gap});
    }

    void placeWindow() {
        check_hresult(window.as<IWindowNative>()->get_WindowHandle(&hwnd));
        auto appWindow = window.AppWindow();
        appWindow.IsShownInSwitchers(false);
        auto presenter = appWindow.Presenter().as<Windowing::OverlappedPresenter>();
        presenter.IsResizable(false);
        presenter.IsMaximizable(false);
        presenter.IsMinimizable(false);
        presenter.SetBorderAndTitleBar(true, false);

        POINT cursor{};
        GetCursorPos(&cursor);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
        appWindow.Move({monitor.rcWork.left, monitor.rcWork.top});
        fitWindow();
        check_bool(SetWindowSubclass(hwnd, messages, 1, reinterpret_cast<DWORD_PTR>(this)));
    }

    void OnLaunched(const LaunchActivatedEventArgs&) {
        window = Window();
        window.Title(Title);
        Application::Current().Resources(XamlControlsResources());
        root = Markup::XamlReader::Load(panelMarkup()).as<Grid>();
        auto choices = control<Grid>(L"Choices");
        for (size_t i = 0; i < std::size(charge::choices); ++i) {
            choices.ColumnDefinitions().Append(ColumnDefinition());
            const int percent = charge::choices[i];
            auto& button = buttons.emplace_back();
            button.Content(box_value(to_hstring(percent) + L"%"));
            button.Padding({0, 8, 0, 8});
            button.CornerRadius({6, 6, 6, 6});
            button.HorizontalAlignment(HorizontalAlignment::Stretch);
            button.Click([this, percent](auto&&, auto&&) { select(percent); });
            Grid::SetColumn(button, static_cast<int>(i));
            choices.Children().Append(button);
        }
        control<Button>(L"Refresh").Click([this](auto&&, auto&&) { refresh(); });
        control<Button>(L"Apply").Click([this](auto&&, auto&&) { apply(); });
        control<Button>(L"Done").Click([this](auto&&, auto&&) { finish(); });
        control<Button>(L"ClosePanel").Click([this](auto&&, auto&&) { window.Close(); });
        root.KeyDown([this](auto&&, const Xaml::Input::KeyRoutedEventArgs& args) {
            if (!writing && args.Key() == Windows::System::VirtualKey::Escape) window.Close();
        });
        window.Content(root);
        loadStartup();
        refresh();
        placeWindow();
        window.Activate();
        PostMessageW(tray, PanelReady, reinterpret_cast<WPARAM>(hwnd), 0);
    }
};

}  // namespace

int runPanel(HWND tray) {
    if (FAILED(MddBootstrapInitialize(0x00010008, nullptr, {}))) {
        MessageBoxW(nullptr, L"请安装 Microsoft Windows App Runtime 1.8 (x64) 后重试。", Title, MB_ICONERROR);
        return 1;
    }
    int result = 0;
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        winrt::Microsoft::UI::Xaml::Application::Start([tray](auto&&) {
            winrt::make<ChargePanel>(tray);
        });
    } catch (const winrt::hresult_error& error) {
        MessageBoxW(nullptr, error.message().c_str(), Title, MB_ICONERROR);
        result = 1;
    }
    MddBootstrapShutdown();
    return result;
}
