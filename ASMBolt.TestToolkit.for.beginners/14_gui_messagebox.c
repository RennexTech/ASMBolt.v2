#include <windows.h>
/* WinMain => ASMBolt should link it as a GUI app (no console window) and infer user32. */
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR cmd, int show) {
    MessageBoxA(NULL, "Hello from a WinMain program!", "ASMBolt GUI test", MB_OK | MB_ICONINFORMATION);
    return 0;
}
