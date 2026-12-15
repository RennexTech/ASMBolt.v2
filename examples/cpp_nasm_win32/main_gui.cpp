#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include "asm_engine.h"

constexpr int ID_BTN_RUN = 101;
HWND hOutputLabel = nullptr;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        CreateWindowA("BUTTON", "Run x64 ASM Crunch (5,000,000 values)",
            WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
            20, 20, 340, 36, hwnd, (HMENU)ID_BTN_RUN,
            (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE), nullptr);
        hOutputLabel = CreateWindowA("STATIC", "Ready. Click the button to execute x64 NASM.",
            WS_VISIBLE | WS_CHILD, 20, 75, 420, 80, hwnd, nullptr,
            (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE), nullptr);
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_BTN_RUN) {
            SetWindowTextA(hOutputLabel, "Crunching in x64 Assembly...");
            UpdateWindow(hOutputLabel);
            constexpr uint64_t limit = 5000000ULL;
            const uint64_t t0 = asm_read_tsc();
            const uint64_t total = asm_heavy_collatz(limit);
            const uint64_t t1 = asm_read_tsc();
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer),
                "Completed!\r\nRange: 1 to %llu\r\nTotal Collatz steps: %llu\r\nRDTSC cycles: %llu",
                static_cast<unsigned long long>(limit),
                static_cast<unsigned long long>(total),
                static_cast<unsigned long long>(t1 - t0));
            SetWindowTextA(hOutputLabel, buffer);
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show)
{
    constexpr char CLASS_NAME[] = "ASMBoltWin32Test";
    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassA(&wc)) return 1;

    HWND hwnd = CreateWindowExA(0, CLASS_NAME,
        "ASMBolt Multi-File Test (C++ Win32 + NASM x64)",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 480, 210,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, show);
    MSG msg{};
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return static_cast<int>(msg.wParam);
}
