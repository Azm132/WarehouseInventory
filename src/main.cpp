#include <windows.h>
#include <gdiplus.h>

#include "Dialogs.h"
#include "MainWindow.h"

// Точка входа в программу.
// Порядок работы: запуск графической подсистемы GDI+, показ заставки,
// создание главного окна и запуск цикла обработки сообщений.
// После закрытия окна память освобождается, а GDI+ останавливается.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    // Подключаем GDI+ — без него нельзя рисовать интерфейс и значки.
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Не удалось запустить графическую подсистему GDI+.", L"Складской учёт",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    // Показываем заставку. Она возвращает true, если пользователь нажал F1
    // и попросил открыть справку сразу после запуска.
    bool helpFromSplash = showSplashScreen(instance);

    // Создаём главное окно. Оно само загружает данные склада из папки data.
    int exitCode = 0;
    MainWindow* window = new MainWindow(instance, helpFromSplash);
    if (window->create()) {
        exitCode = window->run();
    }
    delete window;

    // Корректно останавливаем GDI+ перед выходом.
    Gdiplus::GdiplusShutdown(token);
    return exitCode;
}
