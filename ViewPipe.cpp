// ViewPipe.cpp - Win32 entry point, message loop, input routing.

#include "framework.h"
#include <windowsx.h>
#include "ViewPipe.h"
#include "platform/Win32GdiBackBuffer.h"
#include "raster/RasterBuffer.h"
#include "demo/DemoScene.h"

#define MAX_LOADSTRING 100

static HINSTANCE g_hInst;
static HWND      g_hWnd;
static WCHAR     szTitle[MAX_LOADSTRING];
static WCHAR     szWindowClass[MAX_LOADSTRING];

static RasterBuffer g_buf;
static DemoScene    g_scene;

// High-resolution timer state
static LARGE_INTEGER g_freq  = {};
static LARGE_INTEGER g_prev  = {};
static bool          g_timerOk = false;

static float getDt() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    float dt = g_timerOk
        ? (float)(now.QuadPart - g_prev.QuadPart) / (float)g_freq.QuadPart
        : 0.016f;
    if (dt > 0.1f) dt = 0.1f;  // clamp to avoid spiral-of-death on window moves
    g_prev = now;
    return dt;
}

ATOM             MyRegisterClass(HINSTANCE hInstance);
BOOL             InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK About(HWND, UINT, WPARAM, LPARAM);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                      _In_opt_ HINSTANCE,
                      _In_ LPWSTR,
                      _In_ int nCmdShow)
{
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle,       MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_VIEWPIPE,  szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);
    if (!InitInstance(hInstance, nCmdShow)) return FALSE;

    g_scene.init();

    // Start timer
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_prev);
    g_timerOk = true;

    HACCEL hAccel = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_VIEWPIPE));
    MSG msg = {};
    while (true) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
            if (!TranslateAccelerator(msg.hwnd, hAccel, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }

        float dt = getDt();
        g_scene.tick(dt);

        if (g_buf.pixels) {
            g_scene.render(g_buf, g_buf.width, g_buf.height);
            HDC dc = GetDC(g_hWnd);
            Win32Gdi::present(dc, g_buf);
            g_scene.drawHUD(dc);
            ReleaseDC(g_hWnd, dc);
        }
    }
}

ATOM MyRegisterClass(HINSTANCE hInstance) {
    WNDCLASSEXW wcex{};
    wcex.cbSize        = sizeof(WNDCLASSEX);
    wcex.style         = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc   = WndProc;
    wcex.hInstance     = hInstance;
    wcex.hIcon         = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_VIEWPIPE));
    wcex.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = nullptr;
    wcex.lpszMenuName  = MAKEINTRESOURCEW(IDC_VIEWPIPE);
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm       = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_SMALL));
    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow) {
    g_hInst = hInstance;
    g_hWnd  = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, 0, 1280, 720, nullptr, nullptr, hInstance, nullptr);
    if (!g_hWnd) return FALSE;
    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);
    return TRUE;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {

    case WM_SIZE: {
        int w = LOWORD(lParam), h = HIWORD(lParam);
        if (w > 0 && h > 0) Win32Gdi::resize(w, h, g_buf);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        Win32Gdi::present(hdc, g_buf);
        g_scene.drawHUD(hdc);
        EndPaint(hWnd, &ps);
        return 0;
    }

    // ---- Mouse ----
    case WM_LBUTTONDOWN:
        SetCapture(hWnd);
        g_scene.onMouseDown(0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_MBUTTONDOWN:
        SetCapture(hWnd);
        g_scene.onMouseDown(1, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_RBUTTONDOWN:
        SetCapture(hWnd);
        g_scene.onMouseDown(2, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_LBUTTONUP:
        g_scene.onMouseUp(0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (!(wParam & (MK_MBUTTON|MK_RBUTTON))) ReleaseCapture();
        return 0;
    case WM_MBUTTONUP:
        g_scene.onMouseUp(1, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (!(wParam & (MK_LBUTTON|MK_RBUTTON))) ReleaseCapture();
        return 0;
    case WM_RBUTTONUP:
        g_scene.onMouseUp(2, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        if (!(wParam & (MK_LBUTTON|MK_MBUTTON))) ReleaseCapture();
        return 0;

    case WM_MOUSEMOVE:
        g_scene.onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;

    case WM_MOUSEWHEEL: {
        float delta = (float)GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
        g_scene.onWheel(delta);
        return 0;
    }

    // ---- Keyboard ----
    case WM_KEYDOWN:
        g_scene.onKeyDown(wParam);
        return 0;
    case WM_SYSKEYDOWN:
        // Pass Alt+key events so Alt+LMB orbit detection works
        g_scene.onKeyDown(wParam);
        return DefWindowProc(hWnd, message, wParam, lParam);
    case WM_KEYUP:
        g_scene.onKeyUp(wParam);
        return 0;

    // ---- Menu ----
    case WM_COMMAND: {
        int wmId = LOWORD(wParam);
        switch (wmId) {
        case IDM_ABOUT:
            DialogBox(g_hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
            break;
        case IDM_EXIT:
            DestroyWindow(hWnd);
            break;
        default:
            return DefWindowProc(hWnd, message, wParam, lParam);
        }
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
}

INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam) {
    UNREFERENCED_PARAMETER(lParam);
    switch (message) {
    case WM_INITDIALOG: return (INT_PTR)TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
