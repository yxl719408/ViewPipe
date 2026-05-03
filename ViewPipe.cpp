// ViewPipe.cpp - Win32 entry point, message loop, window proc.

#include "framework.h"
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

ATOM             MyRegisterClass(HINSTANCE hInstance);
BOOL             InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK About(HWND, UINT, WPARAM, LPARAM);

static void DrawHUD(HDC dc) {
    const wchar_t* camLine =
        (g_scene.activeCamIdx == 0)
        ? L"[C] Camera     : UVN"
        : L"[C] Camera     : Euler";
    const wchar_t* projLine =
        (g_scene.pipeline.projMode == ProjectionMode::ViewPlaneThenScreen)
        ? L"[R] Projection : Direct  (two-step)"
        : L"[R] Projection : Matrix  (NDC)";

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 220, 0));
    TextOutW(dc, 8,  8, camLine,  lstrlenW(camLine));
    TextOutW(dc, 8, 24, projLine, lstrlenW(projLine));
}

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

    HACCEL hAccel = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_VIEWPIPE));

    MSG msg = {};
    while (true) {
        // Drain all pending messages before rendering.
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return static_cast<int>(msg.wParam);
            if (!TranslateAccelerator(msg.hwnd, hAccel, &msg)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }

        // Render + present one frame.
        if (g_buf.pixels) {
            g_scene.render(g_buf, g_buf.width, g_buf.height);
            HDC dc = GetDC(g_hWnd);
            Win32Gdi::present(dc, g_buf);
            DrawHUD(dc);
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
    wcex.hbrBackground = nullptr;   // no GDI background; we paint everything ourselves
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
        int w = LOWORD(lParam);
        int h = HIWORD(lParam);
        if (w > 0 && h > 0)
            Win32Gdi::resize(w, h, g_buf);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;   // suppress GDI background erase; we fill every pixel ourselves

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        Win32Gdi::present(hdc, g_buf);
        DrawHUD(hdc);
        EndPaint(hWnd, &ps);
        return 0;
    }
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
    case WM_KEYDOWN:
        if (wParam == 'R') {
            g_scene.pipeline.projMode =
                (g_scene.pipeline.projMode == ProjectionMode::ViewPlaneThenScreen)
                ? ProjectionMode::ModernClipNDC
                : ProjectionMode::ViewPlaneThenScreen;
        }
        if (wParam == 'C') {
            g_scene.activeCamIdx = 1 - g_scene.activeCamIdx;  // toggle 0=UVN ↔ 1=Euler
        }
        return 0;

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
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
