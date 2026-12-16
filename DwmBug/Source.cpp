// DwmBug
//
// With the frame extended into the client area, the caption band that DWM paints for a
// MAXIMIZED window is taller than the standard caption and covers the top of the client area.
//
// Run, then maximize the window:
//   normal    -> the green line is visible right below the orange caption band;
//   maximized -> the orange band covers the green line (it ends some pixels below the client top).

#include <windows.h>
#include <dwmapi.h>
#include <uxtheme.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

// Same setup as the WPF Fluent theme: Mica under the whole window.
static void SetTitleBarStyle(HWND hwnd)
{
    // "Sheet of glass": the frame extends over the whole client area.
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MAINWINDOW;   // Mica
    DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));

    COLORREF captionColor = RGB(255, 128, 0);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &captionColor, sizeof(captionColor));
}

static void DrawTransparentBackground(HWND hwnd, HDC hdc)
{
    RECT client;
    GetClientRect(hwnd, &client);
    FillRect(hdc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
}

// Opaque green 1-pixel line on the first row of the client area (client y = 0).
static void DrawGreenTopLine(HWND hwnd, HDC hdc)
{
    RECT client;
    GetClientRect(hwnd, &client);
    RECT line = { 0, 0, client.right, 1 };

    BP_PAINTPARAMS params = { sizeof(params) };
    HDC bufferDc = nullptr;
    HPAINTBUFFER buffer = BeginBufferedPaint(hdc, &line, BPBF_TOPDOWNDIB, &params, &bufferDc);
    if (!buffer)
        return;

    HBRUSH green = CreateSolidBrush(RGB(0, 160, 0));
    FillRect(bufferDc, &line, green);
    DeleteObject(green);

    BufferedPaintSetAlpha(buffer, &line, 255);
    EndBufferedPaint(buffer, TRUE);
}

static void DrawLabel(HWND hwnd, HDC hdc, int x, int y, const wchar_t* text)
{
    const UINT dpi = GetDpiForWindow(hwnd);
    RECT rect = { MulDiv(x, dpi, 96), MulDiv(y, dpi, 96), MulDiv(x + 600, dpi, 96), MulDiv(y + 30, dpi, 96) };

    BP_PAINTPARAMS params = { sizeof(params), BPPF_ERASE };
    HDC bufferDc = nullptr;
    HPAINTBUFFER buffer = BeginBufferedPaint(hdc, &rect, BPBF_TOPDOWNDIB, &params, &bufferDc);
    if (!buffer)
        return;

    NONCLIENTMETRICSW metrics = { sizeof(metrics) };
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi);
    HFONT font = CreateFontIndirectW(&metrics.lfMessageFont);
    HGDIOBJ oldFont = SelectObject(bufferDc, font);

    HTHEME theme = OpenThemeData(hwnd, L"WINDOW");
    if (theme)
    {
        DTTOPTS options = { sizeof(options) };
        options.dwFlags = DTT_COMPOSITED | DTT_TEXTCOLOR;
        options.crText = RGB(0, 0, 0);
        DrawThemeTextEx(theme, bufferDc, 0, 0, text, -1, DT_LEFT | DT_TOP | DT_SINGLELINE, &rect, &options);
        CloseThemeData(theme);
    }

    SelectObject(bufferDc, oldFont);
    DeleteObject(font);
    EndBufferedPaint(buffer, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        DrawTransparentBackground(hwnd, hdc);
        DrawLabel(hwnd, hdc, 10, 0, L"The green line is the top of the client area");
        DrawGreenTopLine(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_SIZE:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int main()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    BufferedPaintInit();

    HINSTANCE instance = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc = { sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"DwmBugWindow";
    RegisterClassExW(&wc);

    // Standard frame, no WM_NCCALCSIZE handling.
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"DwmBug", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 900, 600, nullptr, nullptr, instance, nullptr);

    SetTitleBarStyle(hwnd);
    ShowWindow(hwnd, SW_SHOWNORMAL);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    BufferedPaintUnInit();
    return 0;
}
