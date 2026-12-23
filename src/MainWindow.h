#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

#include "Item.h"
#include "Report.h"
#include "UiTheme.h"
#include "Warehouse.h"

// Класс MainWindow — главное окно программы.
// Окно целиком рисуется через GDI+: боковая панель навигации, шапка, карточки
// показателей, таблицы, отчёты, кнопки, полоса прокрутки и всплывающие уведомления.
class MainWindow {
public:
    // Конструктор запоминает приложение и признак «открыть справку после заставки».
    MainWindow(HINSTANCE instance, bool showHelpOnStart);
    // Деструктор освобождает шрифт и кисть, созданные для поля поиска.
    ~MainWindow();

    // Создаёт окно и загружает данные склада. Возвращает false при ошибке.
    bool create();
    // Запускает цикл обработки сообщений окна и возвращает код выхода.
    int run();

private:
    // Страницы (разделы) приложения, между которыми переключает боковая панель.
    enum Page {
        PAGE_DASHBOARD = 0, // главная страница с показателями и диаграммой
        PAGE_ITEMS = 1,     // номенклатура: таблица позиций
        PAGE_OPERATIONS = 2,// журнал операций: таблица операций
        PAGE_REPORTS = 3    // отчёты и экспорт
    };

    static const int kMaxCategories = 32;   // предел числа категорий товаров
    static const int kMaxButtons = 48;      // предел числа кнопок на экране

    HINSTANCE instance_;        // дескриптор приложения
    HWND hwnd_;                 // дескриптор главного окна
    HWND searchEdit_;           // поле ввода поиска (стандартный элемент Windows)
    HFONT editFont_;            // шрифт поля поиска
    HBRUSH whiteBrush_;         // белая кисть для фона поля поиска
    bool showHelpOnStart_;      // нужно ли открыть справку сразу после запуска
    std::wstring baseDir_;      // папка программы (для файлов данных и отчётов)
    std::wstring loadWarning_;  // предупреждение о повреждённых строках при загрузке

    Warehouse warehouse_;       // данные склада: номенклатура и журнал операций
    Page page_;                 // текущая открытая страница
    std::string selectedCode_;  // артикул выбранной позиции
    int itemScroll_;            // прокрутка таблицы номенклатуры
    int opScroll_;              // прокрутка таблицы журнала операций
    int categoryFilter_;        // выбранная категория (-1 — все категории)
    int opTypeFilter_;          // выбранный тип операции (-1 — все типы)
    std::string categories_[kMaxCategories]; // список категорий для фильтра
    int categoryCount_;         // сколько категорий найдено
    int filtered_[Warehouse::kMaxItems];     // индексы позиций после фильтра и поиска
    int filteredCount_;         // сколько позиций прошло фильтр
    int opFiltered_[Warehouse::kMaxOperations]; // индексы операций после фильтра
    int opFilteredCount_;       // сколько операций прошло фильтр

    UiButton buttons_[kMaxButtons]; // кнопки текущего экрана
    int buttonCount_;           // сколько кнопок сейчас на экране
    int hoverButton_;           // номер кнопки под курсором (-1 — нет)
    int pressedButton_;         // номер нажатой кнопки (-1 — нет)
    int hoverRow_;              // строка под курсором (для подсветки)
    int hoverRowTable_;         // таблица, в которой строка под курсором
    bool trackingMouse_;        // включено ли отслеживание курсора (TrackMouseEvent)
    int scrollDrag_;            // какой ползунок прокрутки сейчас перетаскивается (0 — нет)
    float scrollDragOffset_;    // смещение курсора от начала ползунка при перетаскивании
    Gdiplus::RectF searchRect_;     // область поля поиска
    Gdiplus::RectF itemScrollTrack_; // дорожка прокрутки таблицы номенклатуры
    Gdiplus::RectF itemScrollThumb_; // ползунок прокрутки таблицы номенклатуры
    Gdiplus::RectF opScrollTrack_;   // дорожка прокрутки журнала операций
    Gdiplus::RectF opScrollThumb_;   // ползунок прокрутки журнала операций
    int itemVisibleRows_;       // сколько строк номенклатуры видно на экране
    int opVisibleRows_;         // сколько строк журнала видно на экране

    std::wstring toastText_;    // текст всплывающего уведомления
    COLORREF toastColor_;       // цвет уведомления (зелёный, жёлтый, красный)
    ULONGLONG toastUntil_;      // момент времени, до которого уведомление видно
    std::wstring lastReportName_; // имя последнего созданного файла отчёта
    std::wstring lastReportPath_; // путь к последнему созданному файлу отчёта
    int clientWidth_;           // ширина клиентской области окна
    int clientHeight_;          // высота клиентской области окна

    // Оконная процедура и обработчик сообщений окна.
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);

    // Работа с данными: загрузка, сохранение, перечитывание, списки фильтров.
    void loadData();
    bool saveData(bool showError);
    void reloadData();
    void refreshCategories();
    void rebuildFilter();
    void rebuildOpFilter();
    // Переключение страницы и расстановка кнопок под текущий размер окна.
    void setPage(Page page);
    void layoutButtons(int w, int h);
    void positionSearchEdit();
    // Создание окна и обработка горячих клавиш (F1, F5, Ctrl+F и др.).
    void onCreate();
    void handleHotkey(WPARAM key);
    // Строка поиска: получить текст, перевести на неё фокус, нарисовать кнопки диапазона.
    std::wstring searchQuery() const;
    void focusSearch();
    void paintButtons(Gdiplus::Graphics& g, int minId, int maxId) const;

    // Выбор строки в таблицах и прокрутка.
    const Item* selectedItem() const;
    int selectedRow() const;
    void ensureSelectionVisible();
    void moveSelection(int delta);
    void selectRow(int row);
    int itemRowAt(int x, int y, int w, int h) const;
    int opRowAt(int x, int y, int w, int h) const;
    // Работа с кнопками: поиск кнопки под курсором, нажатие, меню и диалоги.
    int hitButton(int x, int y) const;
    const UiButton* findButton(int id) const;
    void handleButton(int id);
    void showCategoryMenu();
    void showOperationFilterMenu();
    void openAddDialog();
    void openEditDialog();
    void openReceiveDialog();
    void openIssueDialog();
    void openInventoryDialog();
    void deleteSelectedItem();
    // Открытие отчёта (action: 0 — просмотр, 1 — сохранить CSV, 2 — сохранить TXT).
    void openReport(ReportKind kind, int action);
    void openReportsFolder();
    // Показать всплывающее уведомление в правом нижнем углу.
    void showToast(const std::wstring& text, COLORREF accent);
    // Получить полный путь к файлу относительно папки программы.
    std::wstring fullPathFor(const std::wstring& relative) const;
    // Прокрутка таблицы при перетаскивании ползунка.
    void updateScrollFromMouse(int y);

    // Функции рисования страниц и элементов интерфейса.
    void paint(Gdiplus::Graphics& g, int w, int h);
    void paintSidebar(Gdiplus::Graphics& g, int w, int h);
    void paintHeader(Gdiplus::Graphics& g, int w, int h);
    void paintDashboard(Gdiplus::Graphics& g, int w, int h);
    void paintItems(Gdiplus::Graphics& g, int w, int h);
    void paintOperations(Gdiplus::Graphics& g, int w, int h);
    void paintReports(Gdiplus::Graphics& g, int w, int h);
    void paintStatusBar(Gdiplus::Graphics& g, int w, int h);
    void paintToast(Gdiplus::Graphics& g, int w, int h);
};

#endif
