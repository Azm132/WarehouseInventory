#include <windows.h>
#include <gdiplus.h>

#include "Dialogs.h"
#include "MainWindow.h"

// Entry point: start GDI+, show the splash screen, then run the main window.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Не удалось запустить графическую подсистему GDI+.", L"Складской учёт",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    bool helpFromSplash = showSplashScreen(instance);

    int exitCode = 0;
    MainWindow* window = new MainWindow(instance, helpFromSplash);
    if (window->create()) {
        exitCode = window->run();
    }
    delete window;

    Gdiplus::GdiplusShutdown(token);
    return exitCode;
}
