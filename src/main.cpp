// =============================================================================
//  main.cpp  ·  程序入口（A 模块）
//  ---------------------------------------------------------------------------
//  入口只做这些事：
//      1. 打开 Per-Monitor V2 DPI 感知（不支持时回退系统级 DPI 感知）；
//      2. 注册窗口类，按工作区计算初始尺寸创建可缩放窗口（最小 960×540）；
//      3. 创建 Game（D3D11/Direct2D 资源在 Renderer 构造时初始化）；
//      4. 进入 Game::run()，并对外层未预期异常兜底提示。
// =============================================================================
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <exception>
#include <string>

#include "core/Game.h"
#include "core/Renderer.h"

namespace {

constexpr wchar_t kWindowClass[] = L"CampusWordDefenseWindow";
constexpr wchar_t kWindowTitle[] =
    L"\u6821\u56ED\u6587\u5B57\u9632\u7EBF \u00B7 \u671F\u672B\u8003\u573A";

LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam,
                            LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(hwnd, &paint);
            EndPaint(hwnd, &paint);
            (void)dc;
            return 0;
        }

        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = 960;
            info->ptMinTrackSize.y = 540;
            return 0;
        }

        case WM_SETCURSOR:
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
            return TRUE;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    // 先声明 Per-Monitor V2；若系统不支持再退回系统级 DPI 感知。
    using SetDpiContextFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    auto setDpiContext = reinterpret_cast<SetDpiContextFn>(
        GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
    if (!setDpiContext ||
        !setDpiContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        SetProcessDPIAware();
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClass;

    if (!RegisterClassExW(&wc)) {
        MessageBoxW(nullptr, L"窗口类注册失败。", L"校园文字防线",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                        WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME;

    //====================================五、窗口样式、大小和居中========================
    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int workW = workArea.right - workArea.left;
    const int workH = workArea.bottom - workArea.top;

    int clientW = 1920;
    int clientH = clientW * 9 / 16;
    if (clientW > workW - 80) {
        clientW = workW - 80;
        clientH = clientW * 9 / 16;
    }
    if (clientH > workH - 120) {
        clientH = workH - 120;
        clientW = clientH * 16 / 9;
    }
    if (clientW < 960) {
        clientW = 960;
        clientH = 540;
    }

    RECT windowRect{0, 0, clientW, clientH};
    AdjustWindowRect(&windowRect, style, FALSE);
    const int windowW = windowRect.right - windowRect.left;
    const int windowH = windowRect.bottom - windowRect.top;
    int x = workArea.left + ((workArea.right - workArea.left) - windowW) / 2;
    int y = workArea.top + ((workArea.bottom - workArea.top) - windowH) / 2;
    if (x < 20) x = 20;
    if (y < 20) y = 20;
    //=================================六、窗口标题和创建窗口===========================
    const char kTitleUtf8[] =
        "\xE6\xA0\xA1\xE5\x9B\xAD\xE6\x96\x87\xE5\xAD\x97\xE9\x98\xB2\xE7\xBA\xBF"
        " \xC2\xB7 "
        "\xE6\x9C\x9F\xE6\x9C\xAB\xE8\x80\x83\xE5\x9C\xBA";
    wchar_t titleW[128]{};
    MultiByteToWideChar(CP_UTF8, 0, kTitleUtf8, -1, titleW, 128);

    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, kWindowClass, titleW, style,
                                x, y, windowW, windowH, nullptr, nullptr,
                                instance, nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, L"窗口创建失败。", L"校园文字防线",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    //===============================七、创建 Game 并保护异常=====================================
    SetWindowTextW(hwnd, titleW);
    ShowWindow(hwnd, showCommand);
    UpdateWindow(hwnd);

    int exitCode = 0;
    try {
        cwd::Game game;
        if (!game.init(hwnd)) {
            MessageBoxW(nullptr, L"渲染器初始化失败。", L"校园文字防线",
                        MB_OK | MB_ICONERROR);
            exitCode = 1;
        } else {
            exitCode = game.run();
        }
    } catch (const std::exception& error) {
        // 最后一道防线：档案层已经把可预期错误降级为提示；
        // 真的还有漏网异常时，保证 Game 析构并给出对话框，而不是静默崩溃。
        std::string what = error.what();
        std::wstring message = L"程序遇到未处理的错误，已安全退出。";
        const int length = MultiByteToWideChar(CP_UTF8, 0, what.c_str(), -1,
                                               nullptr, 0);
        if (length > 1) {
            std::wstring detail(static_cast<std::size_t>(length - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, what.c_str(), -1, detail.data(),
                                length);
            message += L"\n\n";
            message += detail;
        }
        MessageBoxW(nullptr, message.c_str(), L"校园文字防线",
                    MB_OK | MB_ICONERROR);
        exitCode = 1;
    } catch (...) {
        MessageBoxW(nullptr, L"程序遇到未知错误，已安全退出。", L"校园文字防线",
                    MB_OK | MB_ICONERROR);
        exitCode = 1;
    }

    return exitCode;
}
