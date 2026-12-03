#include "Game.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>

#include <memory>
#include <string>

namespace {

constexpr UINT_PTR TIMER_ID = 1;

kendall::CampusDashGame* g_game = nullptr;
LARGE_INTEGER g_freq{};
LARGE_INTEGER g_lastTick{};

// Persistent double-buffer DIB to prevent allocations on every frame!
HDC g_backDC = nullptr;
HBITMAP g_backBmp = nullptr;
HBITMAP g_backOld = nullptr;
int g_backW = 0;
int g_backH = 0;

void releaseBackBuffer() {
    if (g_backDC) {
        if (g_backOld) SelectObject(g_backDC, g_backOld);
        DeleteDC(g_backDC);
        g_backDC = nullptr;
        g_backOld = nullptr;
    }
    if (g_backBmp) {
        DeleteObject(g_backBmp);
        g_backBmp = nullptr;
    }
    g_backW = 0;
    g_backH = 0;
}

void ensureBackBuffer(HDC refDC, int w, int h) {
    if (w <= 0 || h <= 0) return;
    if (g_backDC && g_backW == w && g_backH == h) return;

    releaseBackBuffer();
    g_backDC = CreateCompatibleDC(refDC);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    g_backBmp = CreateDIBSection(g_backDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    g_backOld = static_cast<HBITMAP>(SelectObject(g_backDC, g_backBmp));
    g_backW = w;
    g_backH = h;
}

std::wstring getExeDirectory() {
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf, len);
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        return path.substr(0, slash);
    }
    return L".";
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_MOUSEMOVE:
            if (g_game) {
                g_game->onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            }
            return 0;

        case WM_LBUTTONDOWN:
            if (g_game) {
                g_game->onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_KEYDOWN:
            if (g_game && ((lParam & (1 << 30)) == 0)) {
                g_game->onKeyDown(wParam);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_KEYUP:
            if (g_game) {
                g_game->onKeyUp(wParam);
            }
            return 0;

        case WM_KILLFOCUS:
            if (g_game) {
                g_game->onKeyUp('W');
                g_game->onKeyUp('A');
                g_game->onKeyUp('S');
                g_game->onKeyUp('D');
                g_game->onKeyUp(VK_UP);
                g_game->onKeyUp(VK_DOWN);
                g_game->onKeyUp(VK_LEFT);
                g_game->onKeyUp(VK_RIGHT);
                g_game->onKeyUp(VK_SHIFT);
                g_game->onKeyUp(VK_SPACE);
            }
            return 0;

        case WM_TIMER:
            if (wParam == TIMER_ID && g_game) {
                LARGE_INTEGER now{};
                QueryPerformanceCounter(&now);
                float dt = static_cast<float>(now.QuadPart - g_lastTick.QuadPart) /
                           static_cast<float>(g_freq.QuadPart);
                g_lastTick = now;
                if (dt > 0.05f) dt = 0.05f;
                if (dt < 0.0f) dt = 0.0f;
                g_game->update(dt);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 0 && h > 0 && g_game) {
                ensureBackBuffer(hdc, w, h);
                g_game->render(g_backDC, w, h);
                BitBlt(hdc, 0, 0, w, h, g_backDC, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, TIMER_ID);
            releaseBackBuffer();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    SetProcessDPIAware();

    // Initialize GDI+
    Gdiplus::GdiplusStartupInput gdiInput;
    ULONG_PTR gdiToken = 0;
    if (Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr) != Gdiplus::Ok) {
        return 1;
    }

    const wchar_t* CLASS_NAME = L"MDCKendallCampusDashWindow";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.lpszClassName = CLASS_NAME;
    RegisterClassExW(&wc);

    RECT wr = { 0, 0, kendall::DEFAULT_WIN_W, kendall::DEFAULT_WIN_H };
    DWORD style = WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&wr, style, FALSE);

    int winW = wr.right - wr.left;
    int winH = wr.bottom - wr.top;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = std::max(0, (screenW - winW) / 2);
    int posY = std::max(0, (screenH - winH) / 2);

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"MDC Kendall Campus Dash",
        style, posX, posY, winW, winH,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        Gdiplus::GdiplusShutdown(gdiToken);
        return 1;
    }

    auto game = std::make_unique<kendall::CampusDashGame>();
    game->initialize(getExeDirectory());
    g_game = game.get();

    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_lastTick);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    // 60 FPS update/render timer (~16ms)
    SetTimer(hwnd, TIMER_ID, 16, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_game = nullptr;
    game->shutdown();
    game.reset();

    Gdiplus::GdiplusShutdown(gdiToken);
    return 0;
}
