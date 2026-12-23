#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "MainWindow.h"

#include "Dialogs.h"
#include "UiDraw.h"
#include "Utils.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <gdiplus.h>

#include <algorithm>
#include <cstddef>
#include <string>

using namespace Gdiplus;
using namespace Ui;

namespace {

const wchar_t* kMainClass = L"WarehouseMainWindow";
const int kAppIconResource = 101;

const int kSidebarW = 232;
const int kContentX = 260;
const int kRightMargin = 28;
const int kStatusH = 30;
const int kToolbarY = 90;
const int kToolbarH = 38;
const int kTableY = 142;
const int kTableHeadH = 40;
const int kItemRowH = 44;
const int kOpRowH = 42;
const int kSearchId = 9001;
const int kToastTimer = 10;
const int kReportCardY = 96;
const int kReportCardH = 146;
const int kReportCardGap = 14;
const int kReportsPanelY = 578;
const UINT kHotkeyMessage = WM_APP + 1;

// Перечисление ButtonId задаёт номера кнопок главного окна:
// навигация по разделам, быстрые действия, операции с товаром, отчёты.
enum ButtonId {
    ID_NAV_DASHBOARD = 100,
    ID_NAV_ITEMS = 101,
    ID_NAV_OPS = 102,
    ID_NAV_REPORTS = 103,
    ID_HELP_NAV = 110,
    ID_Q_ADD = 120,
    ID_Q_OPS = 121,
    ID_Q_REPORTS = 122,
    ID_Q_HELP = 123,
    ID_ADD = 200,
    ID_RECEIVE = 201,
    ID_ISSUE = 202,
    ID_INVENTORY = 203,
    ID_CATEGORY = 204,
    ID_EDIT = 205,
    ID_DELETE = 206,
    ID_OPS_FILTER = 210,
    ID_OPS_EXPORT = 211,
    ID_REPORT_BASE = 300,
    ID_REPORTS_FOLDER = 320
};

// Структура TableGeometry хранит размеры таблицы: положение, ширину, высоту
// и область строк под заголовком. Вычисляется по размеру окна.
struct TableGeometry {
    float x;
    float y;
    float w;
    float h;
    float rowsTop;
    float rowsH;
};

// Функция tableGeometry вычисляет положение и размеры таблицы по размеру окна.
// Если окно слишком маленькое, ширина и высота ограничиваются минимальными значениями,
// чтобы таблица оставалась читаемой.
TableGeometry tableGeometry(int w, int h) {
    TableGeometry t;
    t.x = static_cast<float>(kContentX);
    t.y = static_cast<float>(kTableY);
    t.w = static_cast<float>(w - kContentX - kRightMargin);
    t.h = static_cast<float>(h - kStatusH - 14 - kTableY);
    if (t.w < 320.0f) {
        t.w = 320.0f;
    }
    if (t.h < 140.0f) {
        t.h = 140.0f;
    }
    t.rowsTop = t.y + kTableHeadH;
    t.rowsH = t.h - kTableHeadH - 4.0f;
    return t;
}

// Функция trimWide — удаляет пробелы, табуляцию и переводы строк по краям
// широкой строки. Аналог функции trim для std::wstring.
std::wstring trimWide(const std::wstring& value) {
    std::size_t first = 0;
    std::size_t last = value.size();
    while (first < last && (value[first] == L' ' || value[first] == L'\t' || value[first] == L'\r' || value[first] == L'\n')) {
        ++first;
    }
    while (last > first && (value[last - 1] == L' ' || value[last - 1] == L'\t' || value[last - 1] == L'\r' || value[last - 1] == L'\n')) {
        --last;
    }
    return value.substr(first, last - first);
}

// Функция shorten — обрезает длинную строку до заданной длины и ставит многоточие.
// Нужна, чтобы длинный текст помещался в ограниченную область интерфейса.
std::wstring shorten(const std::wstring& text, std::size_t maxLength) {
    if (text.size() <= maxLength) {
        return text;
    }
    std::wstring cut = text.substr(0, maxLength);
    while (!cut.empty() && cut.back() == L' ') {
        cut.pop_back();
    }
    return cut + L"…";
}

// Функция isLowStock — проверяет, требует ли позиция пополнения:
// остаток ниже минимального или равен нулю.
bool isLowStock(const Item& item) {
    return item.quantity < item.minStock || item.quantity == 0;
}

// Функция operationColor — возвращает цвет текста для типа операции в журнале:
// приход и добавление — зелёный, расход — оранжевый, инвентаризация — синий,
// удаление — красный, остальные — серый.
COLORREF operationColor(const std::string& type) {
    if (type == "Приход" || type == "Добавление") {
        return Theme::GreenDark;
    }
    if (type == "Расход") {
        return Theme::AmberDark;
    }
    if (type == "Инвентаризация") {
        return Theme::Accent;
    }
    if (type == "Удаление") {
        return Theme::RedDark;
    }
    return Theme::Muted;
}

// Функция drawPanel — рисует белую панель-карточку с тенью, скруглёнными углами
// и тонкой рамкой. Основа всех блоков интерфейса.
void drawPanel(Graphics& g, const RectF& rect, float radius) {
    drawCardShadow(g, rect, radius);
    fillRound(g, rect, radius, color(Theme::Card));
    strokeRound(g, RectF(rect.X + 0.5f, rect.Y + 0.5f, rect.Width - 1.0f, rect.Height - 1.0f), radius,
                color(Theme::Border), 1.0f);
}

// Функция drawBadge — рисует небольшой цветной значок-плашку с текстом по центру
// (например, статус «В норме» или «Дефицит» в таблице).
void drawBadge(Graphics& g, const RectF& rect, const std::wstring& text, COLORREF fill, COLORREF border,
               COLORREF textColor) {
    float radius = rect.Height / 2.0f;
    fillRound(g, rect, radius, color(fill));
    strokeRound(g, RectF(rect.X + 0.5f, rect.Y + 0.5f, rect.Width - 1.0f, rect.Height - 1.0f), radius, color(border),
                1.0f);
    drawText(g, text, rect, 10.8f, color(textColor), FontStyleBold, StringAlignmentCenter,
             StringAlignmentCenter, false);
}

// Функция pointInScrollArea — проверяет, попал ли курсор в область полосы прокрутки
// с небольшим запасом по краям, чтобы по ней было удобно попадать мышью.
bool pointInScrollArea(const RectF& track, int x, int y) {
    if (track.Width <= 0.0f) {
        return false;
    }
    return static_cast<float>(x) >= track.X - 7.0f && static_cast<float>(x) <= track.X + track.Width + 7.0f &&
           static_cast<float>(y) >= track.Y - 2.0f && static_cast<float>(y) <= track.Y + track.Height + 2.0f;
}

// Оконная процедура поля поиска (подкласс стандартного поля EDIT).
// Перехватывает нажатия Enter, Esc, F1, F5, Ctrl+N и Ctrl+F и пересылает их
// главному окну, чтобы горячие клавиши работали и при вводе текста в поиске.
LRESULT CALLBACK searchSubclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR,
                                    DWORD_PTR) {
    if (message == WM_KEYDOWN) {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        WPARAM forward = 0;
        if (wParam == VK_RETURN || wParam == VK_ESCAPE || wParam == VK_F1 || wParam == VK_F5) {
            forward = wParam;
        } else if (ctrl && (wParam == 'N' || wParam == 'F')) {
            forward = wParam;
        }
        if (forward != 0) {
            PostMessageW(GetParent(hwnd), kHotkeyMessage, forward, 0);
            return 0;
        }
    } else if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(hwnd, searchSubclassProc, 1);
    }
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

}  // namespace

// Конструктор главного окна — задаёт начальные значения всех полей:
// пустая страница «Обзор», нулевая прокрутка, фильтры «все», нет выбранной строки.
// Затем определяет папку программы (baseDir_) по пути к исполняемому файлу —
// от неё считаются папки data и reports.
MainWindow::MainWindow(HINSTANCE instance, bool showHelpOnStart)
    : instance_(instance),
      hwnd_(nullptr),
      searchEdit_(nullptr),
      editFont_(nullptr),
      whiteBrush_(nullptr),
      showHelpOnStart_(showHelpOnStart),
      page_(PAGE_DASHBOARD),
      itemScroll_(0),
      opScroll_(0),
      categoryFilter_(-1),
      opTypeFilter_(0),
      categoryCount_(0),
      filteredCount_(0),
      opFilteredCount_(0),
      buttonCount_(0),
      hoverButton_(-1),
      pressedButton_(-1),
      hoverRow_(-1),
      hoverRowTable_(-1),
      trackingMouse_(false),
      scrollDrag_(0),
      scrollDragOffset_(0.0f),
      itemVisibleRows_(0),
      opVisibleRows_(0),
      toastColor_(Theme::Accent),
      toastUntil_(0),
      clientWidth_(1380),
      clientHeight_(860) {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring full(path, static_cast<std::size_t>(length));
    std::size_t slash = full.find_last_of(L"\\/");
    baseDir_ = (slash == std::wstring::npos) ? L"." : full.substr(0, slash);
    if (baseDir_.empty()) {
        baseDir_ = L".";
    }
    selectedCode_.clear();
}

// Деструктор — освобождает шрифт и кисть, созданные для поля поиска.
MainWindow::~MainWindow() {
    if (editFont_ != nullptr) {
        DeleteObject(editFont_);
    }
    if (whiteBrush_ != nullptr) {
        DeleteObject(whiteBrush_);
    }
}

// Метод fullPathFor — превращает относительный путь (например, data/warehouse.csv)
// в полный путь от папки программы: заменяет «/» на «\» и добавляет baseDir_.
std::wstring MainWindow::fullPathFor(const std::wstring& relative) const {
    std::wstring rel = relative;
    for (std::size_t i = 0; i < rel.size(); ++i) {
        if (rel[i] == L'/') {
            rel[i] = L'\\';
        }
    }
    while (!rel.empty() && rel[0] == L'\\') {
        rel.erase(rel.begin());
    }
    return baseDir_ + L"\\" + rel;
}

// Метод create — регистрирует класс окна и создаёт главное окно размером 1380×860.
// Если экран меньше, размер окна уменьшается под него. Окно ставится по центру,
// показывается вызывающему потоку, а при необходимости сразу открывается справка.
bool MainWindow::create() {
    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance_, MAKEINTRESOURCEW(kAppIconResource));
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kMainClass;
    RegisterClassExW(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    RECT rc = {0, 0, 1380, 860};
    AdjustWindowRectEx(&rc, style, FALSE, 0);
    int windowWidth = rc.right - rc.left;
    int windowHeight = rc.bottom - rc.top;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    if (windowWidth > screenW) {
        windowWidth = screenW;
    }
    if (windowHeight > screenH - 48) {
        windowHeight = screenH - 48;
    }
    int x = (screenW - windowWidth) / 2;
    int y = (screenH - windowHeight) / 2 - 12;
    if (y < 0) {
        y = 0;
    }
    hwnd_ = CreateWindowExW(0, kMainClass, L"Складской учёт — Инвентаризация склада", style, x, y, windowWidth,
                            windowHeight, nullptr, nullptr, instance_, this);
    if (hwnd_ == nullptr) {
        return false;
    }
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    if (showHelpOnStart_) {
        showHelpDialog(instance_, hwnd_, 0);
    }
    return true;
}

// Метод run — главный цикл программы: получает сообщения Windows,
// переводит их и передаёт нужному окну, пока окно не закроется.
// Возвращает код выхода из сообщения WM_QUIT.
int MainWindow::run() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

// Оконная процедура главного окна (статическая). При создании окна (WM_NCCREATE)
// сохраняет указатель на объект MainWindow в данных окна, чтобы потом передавать
// сообщения его методу handleMessage.
LRESULT CALLBACK MainWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* createInfo = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(createInfo->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        // Передаём WM_NCCREATE обработчику по умолчанию, чтобы Windows применила заголовок окна.
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (self == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    return self->handleMessage(message, wParam, lParam);
}

// Метод onCreate — начальная настройка окна после его создания:
// создаёт папки data и reports, шрифт и поле ввода поиска, настраивает подкласс поиска,
// загружает данные склада, строит списки категорий и фильтры, расставляет кнопки
// и показывает предупреждение, если файлы данных были повреждены.
void MainWindow::onCreate() {
    SetCurrentDirectoryW(baseDir_.c_str());
    CreateDirectoryW(fullPathFor(L"data").c_str(), nullptr);
    CreateDirectoryW(fullPathFor(L"reports").c_str(), nullptr);

    editFont_ = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    whiteBrush_ = CreateSolidBrush(Theme::White);
    searchEdit_ = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 10, 10, hwnd_,
                                  reinterpret_cast<HMENU>(static_cast<INT_PTR>(kSearchId)), instance_, nullptr);
    if (searchEdit_ != nullptr) {
        SendMessageW(searchEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(editFont_), TRUE);
        SendMessageW(searchEdit_, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
        SendMessageW(searchEdit_, EM_LIMITTEXT, 80, 0);
        SetWindowSubclass(searchEdit_, searchSubclassProc, 1, reinterpret_cast<DWORD_PTR>(this));
    }

    loadData();
    refreshCategories();
    rebuildFilter();
    rebuildOpFilter();

    RECT rc;
    GetClientRect(hwnd_, &rc);
    clientWidth_ = rc.right - rc.left;
    clientHeight_ = rc.bottom - rc.top;
    layoutButtons(clientWidth_, clientHeight_);
    positionSearchEdit();
    if (!loadWarning_.empty()) {
        showToast(loadWarning_, Theme::RedDark);
    }
}

// Метод loadData — загружает данные склада из CSV-файлов при запуске.
// Если файла номенклатуры ещё нет (первый запуск), заполняет склад
// демонстрационными данными и сразу сохраняет их. Если файлы не читаются,
// также показывает демонстрационные данные и выводит предупреждение.
void MainWindow::loadData() {
    loadWarning_.clear();
    std::string error;
    DWORD attributes = GetFileAttributesW(fullPathFor(L"data\\warehouse.csv").c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        warehouse_.seedDemoData();
        saveData(false);
        showToast(L"Первый запуск: созданы демонстрационные данные", Theme::Accent);
        return;
    }
    if (!warehouse_.load("data/warehouse.csv", "data/operations.csv", &error)) {
        warehouse_.seedDemoData();
        loadWarning_ = L"Файлы данных не прочитаны — показаны демонстрационные данные";
    }
}

// Метод saveData — сохраняет данные склада в файлы data/warehouse.csv и data/operations.csv.
// При ошибке (и если showError=true) показывает всплывающее уведомление с текстом ошибки.
// Возвращает true при успешном сохранении.
bool MainWindow::saveData(bool showError) {
    std::string error;
    if (warehouse_.save("data/warehouse.csv", "data/operations.csv", &error)) {
        return true;
    }
    if (showError) {
        std::wstring message = error.empty() ? L"Не удалось сохранить данные" : widen(error);
        showToast(message, Theme::RedDark);
    }
    return false;
}

// Метод reloadData — перечитывает данные с диска по клавише F5 (или после правки файлов).
// После загрузки обновляет категории, фильтры, прокрутку и выделение,
// затем перерисовывает окно.
void MainWindow::reloadData() {
    std::string error;
    if (!warehouse_.load("data/warehouse.csv", "data/operations.csv", &error)) {
        showToast(error.empty() ? L"Не удалось перечитать данные" : widen(error), Theme::RedDark);
        return;
    }
    if (selectedItem() == nullptr) {
        selectedCode_.clear();
    }
    refreshCategories();
    rebuildFilter();
    rebuildOpFilter();
    itemScroll_ = std::min(itemScroll_, std::max(0, filteredCount_ - itemVisibleRows_));
    opScroll_ = std::min(opScroll_, std::max(0, opFilteredCount_ - opVisibleRows_));
    if (itemScroll_ < 0) {
        itemScroll_ = 0;
    }
    if (opScroll_ < 0) {
        opScroll_ = 0;
    }
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// Метод refreshCategories — собирает список уникальных категорий товаров
// из текущей номенклатуры для выпадающего фильтра на странице «Номенклатура».
// Если выбранная категория исчезла, фильтр сбрасывается на «Все категории».
void MainWindow::refreshCategories() {
    categoryCount_ = 0;
    const Item* items = warehouse_.items();
    int count = warehouse_.itemCount();
    for (int i = 0; i < count; ++i) {
        bool found = false;
        for (int c = 0; c < categoryCount_; ++c) {
            if (categories_[c] == items[i].category) {
                found = true;
                break;
            }
        }
        if (!found && categoryCount_ < kMaxCategories) {
            categories_[categoryCount_++] = items[i].category;
        }
    }
    if (categoryFilter_ >= categoryCount_) {
        categoryFilter_ = -1;
    }
}

// Метод searchQuery — возвращает текст из поля поиска без пробелов по краям.
// Если поле ещё не создано, возвращает пустую строку.
std::wstring MainWindow::searchQuery() const {
    if (searchEdit_ == nullptr) {
        return L"";
    }
    int length = GetWindowTextLengthW(searchEdit_);
    if (length <= 0) {
        return L"";
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    int copied = GetWindowTextW(searchEdit_, &text[0], length + 1);
    text.resize(static_cast<std::size_t>(copied > 0 ? copied : 0));
    return trimWide(text);
}

// Метод focusSearch — переводит фокус на поле поиска и выделяет в нём весь текст.
// Работает только на страницах «Номенклатура» и «Журнал операций».
void MainWindow::focusSearch() {
    if (searchEdit_ == nullptr || (page_ != PAGE_ITEMS && page_ != PAGE_OPERATIONS)) {
        return;
    }
    SetFocus(searchEdit_);
    SendMessageW(searchEdit_, EM_SETSEL, 0, -1);
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// Метод rebuildFilter — заново строит список видимых позиций номенклатуры
// с учётом выбранной категории и строки поиска (поиск по названию, артикулу и категории).
// Если выбранная позиция пропала из списка, выделение сбрасывается.
// В конце ограничивает прокрутку, чтобы не уйти за пределы списка.
void MainWindow::rebuildFilter() {
    filteredCount_ = 0;
    std::wstring query = lowerWide(searchQuery());
    const Item* items = warehouse_.items();
    int count = warehouse_.itemCount();
    for (int i = 0; i < count && filteredCount_ < Warehouse::kMaxItems; ++i) {
        if (categoryFilter_ >= 0 && categoryFilter_ < categoryCount_ &&
            items[i].category != categories_[categoryFilter_]) {
            continue;
        }
        if (!query.empty()) {
            std::wstring haystack = lowerWide(widen(items[i].name + " " + items[i].code + " " + items[i].category));
            if (haystack.find(query) == std::wstring::npos) {
                continue;
            }
        }
        filtered_[filteredCount_++] = i;
    }
    if (!selectedCode_.empty() && selectedRow() < 0) {
        selectedCode_.clear();
    }
    int maxScroll = std::max(0, filteredCount_ - itemVisibleRows_);
    if (itemScroll_ > maxScroll) {
        itemScroll_ = maxScroll;
    }
    if (itemScroll_ < 0) {
        itemScroll_ = 0;
    }
}

// Метод rebuildOpFilter — строит список видимых операций журнала без учёта выбранного типа
// (все / поступление / расход / инвентаризация / изменения) и строки поиска.
// Операции показываются от новых к старым (цикл идёт с конца журнала).
void MainWindow::rebuildOpFilter() {
    opFilteredCount_ = 0;
    std::wstring query = lowerWide(searchQuery());
    const Operation* ops = warehouse_.operations();
    int count = warehouse_.operationCount();
    for (int i = count - 1; i >= 0 && opFilteredCount_ < Warehouse::kMaxOperations; --i) {
        const Operation& op = ops[i];
        if (opTypeFilter_ == 1) {
            if (op.type != "Приход" && op.type != "Добавление") {
                continue;
            }
        } else if (opTypeFilter_ == 2) {
            if (op.type != "Расход") {
                continue;
            }
        } else if (opTypeFilter_ == 3) {
            if (op.type != "Инвентаризация") {
                continue;
            }
        } else if (opTypeFilter_ == 4) {
            if (op.type != "Редактирование" && op.type != "Удаление") {
                continue;
            }
        }
        if (!query.empty()) {
            std::wstring haystack = lowerWide(widen(op.itemName + " " + op.itemCode + " " + op.note + " " + op.type));
            if (haystack.find(query) == std::wstring::npos) {
                continue;
            }
        }
        opFiltered_[opFilteredCount_++] = i;
    }
    int maxScroll = std::max(0, opFilteredCount_ - opVisibleRows_);
    if (opScroll_ > maxScroll) {
        opScroll_ = maxScroll;
    }
    if (opScroll_ < 0) {
        opScroll_ = 0;
    }
}

// Метод setPage — переключает страницу приложения (обзор, номенклатура, журнал, отчёты).
// При смене страницы сбрасывает подсветку и состояние кнопок, очищает поиск,
// меняет подсказку в поле поиска, перестраивает фильтр и расставляет кнопки.
void MainWindow::setPage(Page page) {
    if (page_ != page) {
        page_ = page;
        hoverRow_ = -1;
        hoverRowTable_ = -1;
        hoverButton_ = -1;
        pressedButton_ = -1;
        scrollDrag_ = 0;
    }
    if (searchEdit_ != nullptr) {
        if (page_ == PAGE_ITEMS || page_ == PAGE_OPERATIONS) {
            if (!searchQuery().empty()) {
                SetWindowTextW(searchEdit_, L"");
            }
            const wchar_t* cue = (page_ == PAGE_ITEMS) ? L"Поиск по названию или артикулу..."
                                                      : L"Поиск по товару или комментарию...";
            SendMessageW(searchEdit_, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(cue));
        }
    }
    if (page_ == PAGE_ITEMS) {
        rebuildFilter();
    } else if (page_ == PAGE_OPERATIONS) {
        rebuildOpFilter();
    }
    layoutButtons(clientWidth_, clientHeight_);
    positionSearchEdit();
    InvalidateRect(hwnd_, nullptr, FALSE);
}

// Метод positionSearchEdit — показывает поле поиска на нужной странице
// и размещает его поверх нарисованной области поиска. На других страницах поле скрыто.
void MainWindow::positionSearchEdit() {
    if (searchEdit_ == nullptr) {
        return;
    }
    bool visible = (page_ == PAGE_ITEMS || page_ == PAGE_OPERATIONS);
    if (!visible) {
        ShowWindow(searchEdit_, SW_HIDE);
        return;
    }
    int x = static_cast<int>(searchRect_.X) + 40;
    int y = static_cast<int>(searchRect_.Y) + 8;
    int width = static_cast<int>(searchRect_.Width) - 54;
    int height = static_cast<int>(searchRect_.Height) - 16;
    SetWindowPos(searchEdit_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    ShowWindow(searchEdit_, SW_SHOWNA);
}

// Метод layoutButtons — расставляет кнопки текущей страницы в зависимости от размера окна.
// Кнопки боковой панели (навигация) создаются всегда, остальные — по странице:
// быстрые действия на обзоре, операции с товаром в номенклатуре, фильтр и экспорт в журнале,
// кнопки отчётов. Здесь же включаются или выключаются кнопки по наличию выделения
// и пересчитываются размеры области таблицы и прокрутка.
void MainWindow::layoutButtons(int w, int h) {
    buttonCount_ = 0;
    if (w <= 0 || h <= 0) {
        return;
    }
    auto add = [this](int id, const std::wstring& text, ButtonStyle style, int icon, float x, float y, float width,
                      float height) {
        if (buttonCount_ >= kMaxButtons) {
            return;
        }
        UiButton& button = buttons_[buttonCount_++];
        button.id = id;
        button.rect = RectF(x, y, width, height);
        button.text = text;
        button.style = style;
        button.icon = icon;
        button.enabled = true;
        button.visible = true;
    };

    const float cx = static_cast<float>(kContentX);
    const float cw = static_cast<float>(w - kContentX - kRightMargin);
    const float ty = static_cast<float>(kToolbarY);
    const float th = static_cast<float>(kToolbarH);
    searchRect_ = RectF(static_cast<float>(w - kRightMargin - 340), 26.0f, 340.0f, 40.0f);

    for (int i = 0; i < 4; ++i) {
        add(ID_NAV_DASHBOARD + i, L"", BTN_GHOST, ICON_NONE, 14.0f, 124.0f + i * 46.0f, 204.0f, 40.0f);
    }
    add(ID_HELP_NAV, L"", BTN_GHOST, ICON_NONE, 14.0f, static_cast<float>(h) - 168.0f, 204.0f, 64.0f);

    switch (page_) {
        case PAGE_DASHBOARD:
            add(ID_Q_ADD, L"Добавить товар", BTN_PRIMARY, ICON_PLUS, cx, ty, 172.0f, th);
            add(ID_Q_OPS, L"Журнал операций", BTN_SECONDARY, ICON_LIST, cx + 180.0f, ty, 182.0f, th);
            add(ID_Q_REPORTS, L"Отчёты", BTN_SECONDARY, ICON_REPORT, cx + 370.0f, ty, 128.0f, th);
            add(ID_Q_HELP, L"Справка", BTN_SECONDARY, ICON_HELP, cx + 506.0f, ty, 130.0f, th);
            break;
        case PAGE_ITEMS: {
            float x = cx;
            add(ID_ADD, L"Товар", BTN_PRIMARY, ICON_PLUS, x, ty, 116.0f, th);
            x += 124.0f;
            add(ID_RECEIVE, L"Приход", BTN_SOFT_GREEN, ICON_DOWNLOAD, x, ty, 120.0f, th);
            x += 128.0f;
            add(ID_ISSUE, L"Расход", BTN_SOFT_AMBER, ICON_UPLOAD, x, ty, 120.0f, th);
            x += 128.0f;
            add(ID_INVENTORY, L"Инвентаризация", BTN_SOFT_BLUE, ICON_CLIPBOARD, x, ty, 178.0f, th);

            float rx = cx + cw;
            add(ID_DELETE, L"", BTN_SECONDARY, ICON_TRASH, rx - 42.0f, ty, 42.0f, th);
            rx -= 50.0f;
            add(ID_EDIT, L"Изменить", BTN_SECONDARY, ICON_EDIT, rx - 128.0f, ty, 128.0f, th);
            rx -= 136.0f;
            std::wstring categoryText = L"Все категории";
            if (categoryFilter_ >= 0 && categoryFilter_ < categoryCount_) {
                categoryText = widen(categories_[categoryFilter_]);
            }
            add(ID_CATEGORY, categoryText, BTN_SECONDARY, ICON_FOLDER, rx - 200.0f, ty, 200.0f, th);

            bool hasSelection = selectedItem() != nullptr;
            for (int i = 0; i < buttonCount_; ++i) {
                int id = buttons_[i].id;
                if (id >= ID_RECEIVE && id <= ID_DELETE) {
                    buttons_[i].enabled = hasSelection;
                }
            }
            break;
        }
        case PAGE_OPERATIONS: {
            const wchar_t* labels[5] = {L"Все операции", L"Поступление", L"Расход", L"Инвентаризация", L"Изменения"};
            int filter = opTypeFilter_;
            if (filter < 0 || filter > 4) {
                filter = 0;
            }
            add(ID_OPS_FILTER, labels[filter], BTN_SECONDARY, ICON_FOLDER, cx, ty, 214.0f, th);
            add(ID_OPS_EXPORT, L"Экспорт журнала в TXT", BTN_PRIMARY, ICON_DOWNLOAD, cx + cw - 226.0f, ty, 226.0f, th);
            break;
        }
        case PAGE_REPORTS: {
            for (int i = 0; i < 3; ++i) {
                float by = static_cast<float>(kReportCardY + i * (kReportCardH + kReportCardGap) + kReportCardH - 52);
                float bx = cx + cw - 16.0f - 352.0f;
                add(ID_REPORT_BASE + i * 3 + 0, L"TXT", BTN_SECONDARY, ICON_DOWNLOAD, bx, by, 112.0f, 36.0f);
                add(ID_REPORT_BASE + i * 3 + 1, L"CSV", BTN_SECONDARY, ICON_DOWNLOAD, bx + 120.0f, by, 112.0f, 36.0f);
                add(ID_REPORT_BASE + i * 3 + 2, L"Печать", BTN_PRIMARY, ICON_PRINT, bx + 240.0f, by, 112.0f, 36.0f);
            }
            add(ID_REPORTS_FOLDER, L"Открыть папку отчётов", BTN_SECONDARY, ICON_FOLDER,
                cx + cw - 16.0f - 236.0f, static_cast<float>(kReportsPanelY + 18), 236.0f, 38.0f);
            break;
        }
    }

    TableGeometry table = tableGeometry(w, h);
    itemVisibleRows_ = std::max(0, static_cast<int>(table.rowsH) / kItemRowH);
    opVisibleRows_ = std::max(0, static_cast<int>(table.rowsH) / kOpRowH);
    itemScroll_ = std::min(itemScroll_, std::max(0, filteredCount_ - itemVisibleRows_));
    opScroll_ = std::min(opScroll_, std::max(0, opFilteredCount_ - opVisibleRows_));
    if (itemScroll_ < 0) {
        itemScroll_ = 0;
    }
    if (opScroll_ < 0) {
        opScroll_ = 0;
    }
}

// Метод selectedItem — возвращает карточку выбранной позиции или nullptr,
// если ничего не выбрано или позиция удалена.
const Item* MainWindow::selectedItem() const {
    if (selectedCode_.empty()) {
        return nullptr;
    }
    return warehouse_.findItem(selectedCode_);
}

// Метод selectedRow — возвращает номер выбранной строки в отфильтрованном списке
// или -1, если строка не выбрана.
int MainWindow::selectedRow() const {
    if (selectedCode_.empty()) {
        return -1;
    }
    const Item* items = warehouse_.items();
    for (int row = 0; row < filteredCount_; ++row) {
        if (items[filtered_[row]].code == selectedCode_) {
            return row;
        }
    }
    return -1;
}

// Метод ensureSelectionVisible — прокручивает таблицу так, чтобы выбранная строка
// была видна на экране (если она выше или ниже видимой области).
void MainWindow::ensureSelectionVisible() {
    int row = selectedRow();
    if (row < 0 || itemVisibleRows_ <= 0) {
        return;
    }
    if (row < itemScroll_) {
        itemScroll_ = row;
    } else if (row >= itemScroll_ + itemVisibleRows_) {
        itemScroll_ = row - itemVisibleRows_ + 1;
    }
    int maxScroll = std::max(0, filteredCount_ - itemVisibleRows_);
    if (itemScroll_ > maxScroll) {
        itemScroll_ = maxScroll;
    }
    if (itemScroll_ < 0) {
        itemScroll_ = 0;
    }
}

// Метод moveSelection — перемещает выделение на delta строк вверх или вниз.
// Если ничего не выбрано, выбирает первую или последнюю строку.
// После перемещения следит, чтобы строка осталась видимой.
void MainWindow::moveSelection(int delta) {
    if (filteredCount_ <= 0) {
        return;
    }
    int row = selectedRow();
    if (row < 0) {
        row = (delta >= 0) ? 0 : filteredCount_ - 1;
    } else {
        row += delta;
        if (row < 0) {
            row = 0;
        }
        if (row > filteredCount_ - 1) {
            row = filteredCount_ - 1;
        }
    }
    selectRow(row);
    ensureSelectionVisible();
}

// Метод selectRow — выбирает строку по её номеру в отфильтрованном списке:
// запоминает артикул позиции и включает кнопки операций (приход, расход, удаление и др.).
void MainWindow::selectRow(int row) {
    if (row < 0 || row >= filteredCount_) {
        return;
    }
    selectedCode_ = warehouse_.items()[filtered_[row]].code;
    for (int i = 0; i < buttonCount_; ++i) {
        int id = buttons_[i].id;
        if (id >= ID_RECEIVE && id <= ID_DELETE) {
            buttons_[i].enabled = true;
        }
    }
}

// Метод itemRowAt — определяет, на какую строку таблицы номенклатуры попал курсор (x, y).
// Возвращает индекс строки в отфильтрованном списке или -1, если курсор вне строк.
int MainWindow::itemRowAt(int x, int y, int w, int h) const {
    if (page_ != PAGE_ITEMS) {
        return -1;
    }
    TableGeometry table = tableGeometry(w, h);
    if (static_cast<float>(x) < table.x || static_cast<float>(x) > table.x + table.w) {
        return -1;
    }
    if (static_cast<float>(y) < table.rowsTop) {
        return -1;
    }
    int row = static_cast<int>(static_cast<float>(y - static_cast<int>(table.rowsTop)) / kItemRowH);
    if (row < 0 || row >= itemVisibleRows_) {
        return -1;
    }
    int index = itemScroll_ + row;
    if (index < 0 || index >= filteredCount_) {
        return -1;
    }
    return index;
}

// Метод opRowAt — определяет, на какую строку таблицы журнала операций попал курсор.
// Возвращает индекс строки в отфильтрованном списке или -1, если курсор вне строк.
int MainWindow::opRowAt(int x, int y, int w, int h) const {
    if (page_ != PAGE_OPERATIONS) {
        return -1;
    }
    TableGeometry table = tableGeometry(w, h);
    if (static_cast<float>(x) < table.x || static_cast<float>(x) > table.x + table.w) {
        return -1;
    }
    if (static_cast<float>(y) < table.rowsTop) {
        return -1;
    }
    int row = static_cast<int>(static_cast<float>(y - static_cast<int>(table.rowsTop)) / kOpRowH);
    if (row < 0 || row >= opVisibleRows_) {
        return -1;
    }
    int index = opScroll_ + row;
    if (index < 0 || index >= opFilteredCount_) {
        return -1;
    }
    return index;
}

// Метод hitButton — находит видимую доступную кнопку под точкой (x, y).
// Возвращает номер кнопки или -1, если под курсором кнопки нет.
int MainWindow::hitButton(int x, int y) const {
    for (int i = 0; i < buttonCount_; ++i) {
        const UiButton& button = buttons_[i];
        if (button.visible && button.enabled && contains(button.rect, static_cast<float>(x), static_cast<float>(y))) {
            return button.id;
        }
    }
    return -1;
}

// Метод findButton — находит кнопку по её номеру среди кнопок текущей страницы.
// Возвращает указатель на кнопку или nullptr, если такой кнопки нет.
const UiButton* MainWindow::findButton(int id) const {
    for (int i = 0; i < buttonCount_; ++i) {
        if (buttons_[i].id == id) {
            return &buttons_[i];
        }
    }
    return nullptr;
}

// Метод showToast — показывает всплывающее уведомление в правом нижнем углу окна.
// Текст и цвет запоминаются, включается таймер, чтобы уведомление исчезло через 3,2 секунды.
void MainWindow::showToast(const std::wstring& text, COLORREF accent) {
    toastText_ = text;
    toastColor_ = accent;
    toastUntil_ = GetTickCount64() + 3200;
    if (hwnd_ != nullptr) {
        SetTimer(hwnd_, kToastTimer, 100, nullptr);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// Метод updateScrollFromMouse — пересчитывает прокрутку при перетаскивании ползунка.
// Для таблицы номенклатуры (scrollDrag_ == 1) и журнала операций (scrollDrag_ == 2)
// положение курсора переводится в номер верхней видимой строки.
void MainWindow::updateScrollFromMouse(int y) {
    if (scrollDrag_ == 1) {
        int maxScroll = std::max(0, filteredCount_ - itemVisibleRows_);
        float span = itemScrollTrack_.Height - itemScrollThumb_.Height;
        if (maxScroll <= 0 || span <= 0.0f) {
            itemScroll_ = 0;
            return;
        }
        float t = (static_cast<float>(y) - scrollDragOffset_ - itemScrollTrack_.Y) / span;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (t > 1.0f) {
            t = 1.0f;
        }
        itemScroll_ = static_cast<int>(t * static_cast<float>(maxScroll) + 0.5f);
        InvalidateRect(hwnd_, nullptr, FALSE);
    } else if (scrollDrag_ == 2) {
        int maxScroll = std::max(0, opFilteredCount_ - opVisibleRows_);
        float span = opScrollTrack_.Height - opScrollThumb_.Height;
        if (maxScroll <= 0 || span <= 0.0f) {
            opScroll_ = 0;
            return;
        }
        float t = (static_cast<float>(y) - scrollDragOffset_ - opScrollTrack_.Y) / span;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (t > 1.0f) {
            t = 1.0f;
        }
        opScroll_ = static_cast<int>(t * static_cast<float>(maxScroll) + 0.5f);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// Метод handleHotkey — обрабатывает горячие клавиши главного окна:
// F1 — справка, F5 — перечитать данные, Ctrl+N — добавить товар, Ctrl+F — поиск,
// Esc — снять выделение или очистить поиск, Enter — редактировать товар,
// Delete — удалить выбранный товар.
void MainWindow::handleHotkey(WPARAM key) {
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (key == VK_F1) {
        showHelpDialog(instance_, hwnd_, static_cast<int>(page_));
        return;
    }
    if (key == VK_F5) {
        reloadData();
        showToast(L"Данные перечитаны с диска", Theme::Accent);
        return;
    }
    if (ctrl && (key == 'N' || key == 'n')) {
        openAddDialog();
        return;
    }
    if (ctrl && (key == 'F' || key == 'f')) {
        if (page_ != PAGE_ITEMS && page_ != PAGE_OPERATIONS) {
            setPage(PAGE_ITEMS);
        }
        focusSearch();
        return;
    }
    if (key == VK_ESCAPE) {
        if (page_ == PAGE_ITEMS && !selectedCode_.empty()) {
            selectedCode_.clear();
            layoutButtons(clientWidth_, clientHeight_);
            InvalidateRect(hwnd_, nullptr, FALSE);
            return;
        }
        if ((page_ == PAGE_ITEMS || page_ == PAGE_OPERATIONS) && !searchQuery().empty()) {
            SetWindowTextW(searchEdit_, L"");
            return;
        }
        if (GetFocus() == searchEdit_) {
            SetFocus(hwnd_);
        }
        return;
    }
    if (key == VK_RETURN) {
        if (GetFocus() == searchEdit_) {
            return;
        }
        if (page_ == PAGE_ITEMS) {
            openEditDialog();
        }
        return;
    }
    if (key == VK_DELETE) {
        if (page_ == PAGE_ITEMS) {
            deleteSelectedItem();
        }
        return;
    }
}

// Метод showCategoryMenu — открывает выпадающее меню выбора категории
// под кнопкой фильтра. В меню пункт «Все категории» и все найденные категории;
// выбранная категория отмечается галочкой. После выбора список товаров фильтруется.
void MainWindow::showCategoryMenu() {
    const UiButton* button = findButton(ID_CATEGORY);
    if (button == nullptr) {
        return;
    }
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    AppendMenuW(menu, MF_STRING | (categoryFilter_ < 0 ? MF_CHECKED : 0), 1, L"Все категории");
    if (categoryCount_ > 0) {
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    }
    for (int i = 0; i < categoryCount_; ++i) {
        UINT flags = MF_STRING | (categoryFilter_ == i ? MF_CHECKED : 0);
        AppendMenuW(menu, flags, static_cast<UINT_PTR>(100 + i), widen(categories_[i]).c_str());
    }
    POINT point;
    point.x = static_cast<LONG>(button->rect.X);
    point.y = static_cast<LONG>(button->rect.Y + button->rect.Height + 4.0f);
    ClientToScreen(hwnd_, &point);
    SetForegroundWindow(hwnd_);
    int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, point.x,
                                 point.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (command == 0) {
        return;
    }
    int newFilter = -1;
    if (command >= 100 && command - 100 < categoryCount_) {
        newFilter = command - 100;
    }
    if (newFilter != categoryFilter_) {
        categoryFilter_ = newFilter;
        itemScroll_ = 0;
        rebuildFilter();
        layoutButtons(clientWidth_, clientHeight_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// Метод showOperationFilterMenu — открывает выпадающее меню фильтра журнала операций:
// все операции, поступление, расход, инвентаризация, изменения карточек.
// После выбора список операций перестраивается.
void MainWindow::showOperationFilterMenu() {
    const UiButton* button = findButton(ID_OPS_FILTER);
    if (button == nullptr) {
        return;
    }
    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) {
        return;
    }
    const wchar_t* labels[5] = {L"Все операции", L"Поступление (приход)", L"Расход", L"Инвентаризация",
                                L"Изменения карточек"};
    for (int i = 0; i < 5; ++i) {
        UINT flags = MF_STRING | (opTypeFilter_ == i ? MF_CHECKED : 0);
        AppendMenuW(menu, flags, static_cast<UINT_PTR>(i + 1), labels[i]);
    }
    POINT point;
    point.x = static_cast<LONG>(button->rect.X);
    point.y = static_cast<LONG>(button->rect.Y + button->rect.Height + 4.0f);
    ClientToScreen(hwnd_, &point);
    SetForegroundWindow(hwnd_);
    int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN, point.x,
                                 point.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (command >= 1 && command <= 5 && command - 1 != opTypeFilter_) {
        opTypeFilter_ = command - 1;
        opScroll_ = 0;
        rebuildOpFilter();
        layoutButtons(clientWidth_, clientHeight_);
        InvalidateRect(hwnd_, nullptr, FALSE);
    }
}

// Метод openAddDialog — добавляет новый товар: открывает окно карточки, проверяет
// результат через Warehouse::addItem, сбрасывает мешающий фильтр, обновляет списки,
// сохраняет данные и показывает уведомление об успехе.
void MainWindow::openAddDialog() {
    Item initial;
    initial.unit = "шт";
    initial.quantity = 0;
    initial.minStock = 0;
    initial.price = 0.0;
    Item result;
    if (!showItemDialog(instance_, hwnd_, warehouse_, false, initial, result)) {
        return;
    }
    std::string error;
    if (!warehouse_.addItem(result, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    selectedCode_ = result.code;
    if (categoryFilter_ >= 0 && categoryFilter_ < categoryCount_ &&
        result.category != categories_[categoryFilter_]) {
        categoryFilter_ = -1;
    }
    if (!searchQuery().empty()) {
        SetWindowTextW(searchEdit_, L"");
    }
    refreshCategories();
    rebuildFilter();
    rebuildOpFilter();
    ensureSelectionVisible();
    layoutButtons(clientWidth_, clientHeight_);
    ensureSelectionVisible();
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    showToast(L"Товар «" + shorten(widen(result.name), 28) + L"» добавлен", Theme::GreenDark);
}

// Метод openEditDialog — редактирует выбранный товар: открывает окно карточки
// с текущими данными, сохраняет изменения через Warehouse::updateItem,
// обновляет списки и данные на диске, показывает уведомление.
void MainWindow::openEditDialog() {
    const Item* item = selectedItem();
    if (item == nullptr) {
        showToast(L"Сначала выберите товар в таблице", Theme::Accent);
        return;
    }
    Item initial = *item;
    Item result;
    if (!showItemDialog(instance_, hwnd_, warehouse_, true, initial, result)) {
        return;
    }
    std::string error;
    if (!warehouse_.updateItem(initial.code, result, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    refreshCategories();
    rebuildFilter();
    rebuildOpFilter();
    ensureSelectionVisible();
    layoutButtons(clientWidth_, clientHeight_);
    ensureSelectionVisible();
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    showToast(L"Карточка товара обновлена", Theme::GreenDark);
}

// Метод openReceiveDialog — оформляет приход выбранного товара: открывает окно ввода
// количества и комментария, вызывает Warehouse::receive, обновляет таблицы,
// сохраняет данные и показывает сообщение «Приход оформлен».
void MainWindow::openReceiveDialog() {
    const Item* item = selectedItem();
    if (item == nullptr) {
        showToast(L"Сначала выберите товар в таблице", Theme::Accent);
        return;
    }
    Item snapshot = *item;
    int quantity = 0;
    std::string note;
    if (!showQuantityDialog(instance_, hwnd_, snapshot, false, quantity, note)) {
        return;
    }
    std::string error;
    if (!warehouse_.receive(snapshot.code, quantity, note, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    rebuildFilter();
    rebuildOpFilter();
    ensureSelectionVisible();
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    showToast(L"Приход оформлен: +" + intText(quantity) + L" " + widen(snapshot.unit), Theme::GreenDark);
}

// Метод openIssueDialog — оформляет расход выбранного товара: открывает окно ввода
// количества и комментария, вызывает Warehouse::issue, обновляет таблицы,
// сохраняет данные и показывает сообщение «Расход оформлен».
void MainWindow::openIssueDialog() {
    const Item* item = selectedItem();
    if (item == nullptr) {
        showToast(L"Сначала выберите товар в таблице", Theme::Accent);
        return;
    }
    Item snapshot = *item;
    int quantity = 0;
    std::string note;
    if (!showQuantityDialog(instance_, hwnd_, snapshot, true, quantity, note)) {
        return;
    }
    std::string error;
    if (!warehouse_.issue(snapshot.code, quantity, note, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    rebuildFilter();
    rebuildOpFilter();
    ensureSelectionVisible();
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    showToast(L"Расход оформлен: −" + intText(quantity) + L" " + widen(snapshot.unit), Theme::AmberDark);
}

// Метод openInventoryDialog — проводит инвентаризацию выбранного товара:
// открывает окно ввода фактического остатка, вызывает Warehouse::inventory,
// сохраняет данные и сообщает результат: недостача, излишек или расхождений нет.
void MainWindow::openInventoryDialog() {
    const Item* item = selectedItem();
    if (item == nullptr) {
        showToast(L"Сначала выберите товар в таблице", Theme::Accent);
        return;
    }
    Item snapshot = *item;
    int actual = snapshot.quantity;
    std::string note;
    if (!showInventoryDialog(instance_, hwnd_, snapshot, actual, note)) {
        return;
    }
    std::string error;
    if (!warehouse_.inventory(snapshot.code, actual, note, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    rebuildFilter();
    rebuildOpFilter();
    ensureSelectionVisible();
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    int delta = actual - snapshot.quantity;
    if (delta < 0) {
        showToast(L"Инвентаризация: недостача " + intText(-delta) + L" " + widen(snapshot.unit), Theme::AmberDark);
    } else if (delta > 0) {
        showToast(L"Инвентаризация: излишек +" + intText(delta) + L" " + widen(snapshot.unit), Theme::GreenDark);
    } else {
        showToast(L"Инвентаризация: расхождений нет", Theme::GreenDark);
    }
}

// Метод deleteSelectedItem — удаляет выбранный товар после подтверждения.
// В окне подтверждения предупреждает, что остаток будет списан, а запись
// об удалении останется в журнале. После удаления обновляет списки и сохраняет данные.
void MainWindow::deleteSelectedItem() {
    const Item* item = selectedItem();
    if (item == nullptr) {
        showToast(L"Сначала выберите товар в таблице", Theme::Accent);
        return;
    }
    std::string code = item->code;
    std::wstring name = widen(item->name);
    std::wstring unit = widen(item->unit);
    int quantity = item->quantity;
    std::wstring message = L"Удалить товар «" + shorten(name, 44) + L"» (" + widen(code) + L")?\n\n" +
                           L"Остаток " + intText(quantity) + L" " + unit +
                           L" будет списан. Запись об удалении останется в журнале операций.";
    if (MessageBoxW(hwnd_, message.c_str(), L"Удаление товара", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return;
    }
    std::string error;
    if (!warehouse_.removeItem(code, &error)) {
        showToast(widen(error), Theme::RedDark);
        return;
    }
    selectedCode_.clear();
    refreshCategories();
    rebuildFilter();
    rebuildOpFilter();
    layoutButtons(clientWidth_, clientHeight_);
    saveData(true);
    InvalidateRect(hwnd_, nullptr, FALSE);
    showToast(L"Товар «" + shorten(name, 28) + L"» удалён", Theme::GreenDark);
}

// Метод openReport — формирует и сохраняет отчёт выбранного вида.
// action: 0 — сохранить TXT, 1 — сохранить CSV, 2 — отправить на печать.
// Если печать не удалась, отчёт открывается в Блокноте с подсказкой про Ctrl+P.
// Путь к последнему сохранённому файлу запоминается.
void MainWindow::openReport(ReportKind kind, int action) {
    std::string generatedAt = currentDateTime();
    std::string saved;
    std::string error;
    bool asCsv = (action == 1);
    if (!saveReportFile(kind, asCsv, warehouse_, generatedAt, "reports", saved, error)) {
        showToast(L"Не удалось сохранить отчёт: " + widen(error), Theme::RedDark);
        return;
    }
    lastReportName_ = widen(saved);
    lastReportPath_ = fullPathFor(lastReportName_);
    InvalidateRect(hwnd_, nullptr, FALSE);
    if (action == 0) {
        showToast(L"TXT сохранён: " + lastReportName_, Theme::GreenDark);
        return;
    }
    if (action == 1) {
        showToast(L"CSV сохранён: " + lastReportName_, Theme::GreenDark);
        return;
    }
    INT_PTR result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(hwnd_, L"print", lastReportPath_.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result > 32) {
        showToast(L"Отчёт отправлен на печать: " + lastReportName_, Theme::GreenDark);
    } else {
        ShellExecuteW(hwnd_, L"open", L"notepad.exe", lastReportPath_.c_str(), nullptr, SW_SHOWNORMAL);
        showToast(L"Отчёт открыт в Блокноте — нажмите Ctrl+P для печати", Theme::Accent);
    }
}

// Метод openReportsFolder — открывает папку reports в Проводнике Windows.
// Если папки нет, она предварительно создаётся.
void MainWindow::openReportsFolder() {
    std::wstring folder = fullPathFor(L"reports");
    CreateDirectoryW(folder.c_str(), nullptr);
    INT_PTR result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(hwnd_, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        showToast(L"Не удалось открыть папку отчётов", Theme::RedDark);
    } else {
        showToast(L"Открыта папка reports", Theme::Accent);
    }
}

// Метод handleButton — обрабатывает нажатие кнопки по её номеру:
// переходы по разделам, добавление и редактирование товара, приход, расход,
// инвентаризация, фильтры, экспорт журнала и кнопки отчётов.
void MainWindow::handleButton(int id) {
    switch (id) {
        case ID_NAV_DASHBOARD:
            setPage(PAGE_DASHBOARD);
            return;
        case ID_NAV_ITEMS:
            setPage(PAGE_ITEMS);
            return;
        case ID_NAV_OPS:
            setPage(PAGE_OPERATIONS);
            return;
        case ID_NAV_REPORTS:
            setPage(PAGE_REPORTS);
            return;
        case ID_HELP_NAV:
        case ID_Q_HELP:
            showHelpDialog(instance_, hwnd_, static_cast<int>(page_));
            return;
        case ID_Q_ADD:
        case ID_ADD:
            openAddDialog();
            return;
        case ID_Q_OPS:
            setPage(PAGE_OPERATIONS);
            return;
        case ID_Q_REPORTS:
            setPage(PAGE_REPORTS);
            return;
        case ID_RECEIVE:
            openReceiveDialog();
            return;
        case ID_ISSUE:
            openIssueDialog();
            return;
        case ID_INVENTORY:
            openInventoryDialog();
            return;
        case ID_CATEGORY:
            showCategoryMenu();
            return;
        case ID_EDIT:
            openEditDialog();
            return;
        case ID_DELETE:
            deleteSelectedItem();
            return;
        case ID_OPS_FILTER:
            showOperationFilterMenu();
            return;
        case ID_OPS_EXPORT:
            openReport(REPORT_OPERATIONS, 0);
            if (!lastReportPath_.empty()) {
                ShellExecuteW(hwnd_, L"open", L"notepad.exe", lastReportPath_.c_str(), nullptr, SW_SHOWNORMAL);
            }
            return;
        case ID_REPORTS_FOLDER:
            openReportsFolder();
            return;
        default:
            break;
    }
    if (id >= ID_REPORT_BASE && id < ID_REPORT_BASE + 9) {
        int offset = id - ID_REPORT_BASE;
        openReport(static_cast<ReportKind>(offset / 3), offset % 3);
    }
}

// Метод paintButtons — рисует кнопки с номерами в заданном диапазоне.
// Нужен, чтобы рисовать кнопки в нужном порядке: например, кнопки шапки —
// после левой панели, а не все сразу.
void MainWindow::paintButtons(Graphics& g, int minId, int maxId) const {
    for (int i = 0; i < buttonCount_; ++i) {
        const UiButton& button = buttons_[i];
        if (button.id < minId || button.id > maxId || !button.visible) {
            continue;
        }
        drawButton(g, button, hoverButton_ == button.id, pressedButton_ == button.id);
    }
}

// Метод paint — полностью перерисовывает окно: фон, боковую панель, шапку,
// содержимое текущей страницы, строку состояния и всплывающее уведомление.
void MainWindow::paint(Graphics& g, int w, int h) {
    g.Clear(color(Theme::Bg));
    paintSidebar(g, w, h);
    paintHeader(g, w, h);
    switch (page_) {
        case PAGE_DASHBOARD:
            paintDashboard(g, w, h);
            break;
        case PAGE_ITEMS:
            paintItems(g, w, h);
            break;
        case PAGE_OPERATIONS:
            paintOperations(g, w, h);
            break;
        case PAGE_REPORTS:
            paintReports(g, w, h);
            break;
    }
    paintStatusBar(g, w, h);
    paintToast(g, w, h);
}

// Метод paintSidebar — рисует левую боковую панель: логотип и название,
// кнопки разделов с подсветкой активного и счётчиками, блок помощи
// и подпись с автором и версией.
void MainWindow::paintSidebar(Graphics& g, int w, int h) {
    (void)w;
    LinearGradientBrush background(PointF(0.0f, 0.0f), PointF(0.0f, static_cast<float>(h)), Color(255, 17, 24, 39),
                                   Color(255, 12, 18, 31));
    g.FillRectangle(&background, 0, 0, kSidebarW, h);

    fillRound(g, RectF(22.0f, 22.0f, 42.0f, 42.0f), 12.0f, color(Theme::Accent));
    drawIcon(g, ICON_BOX, RectF(32.0f, 32.0f, 22.0f, 22.0f), color(Theme::White), 2.0f);
    drawText(g, L"Складской учёт", RectF(74.0f, 24.0f, 146.0f, 22.0f), 15.0f, color(Theme::White), FontStyleBold,
             StringAlignmentNear, StringAlignmentCenter, true);
    drawText(g, L"Инвентаризация склада", RectF(74.0f, 46.0f, 146.0f, 18.0f), 10.6f, color(Theme::SidebarMuted),
             FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);

    Pen divider(Color(255, 30, 41, 59), 1.0f);
    g.DrawLine(&divider, 20.0f, 86.5f, 212.0f, 86.5f);
    drawText(g, L"РАЗДЕЛЫ", RectF(24.0f, 102.0f, 120.0f, 16.0f), 10.0f, color(Theme::SidebarMuted), FontStyleBold);

    const wchar_t* navText[4] = {L"Панель управления", L"Номенклатура", L"Журнал операций", L"Отчёты"};
    const int navIcon[4] = {ICON_DASHBOARD, ICON_BOX, ICON_LIST, ICON_REPORT};
    for (int i = 0; i < 4; ++i) {
        int id = ID_NAV_DASHBOARD + i;
        bool active = static_cast<int>(page_) == i;
        bool hovered = (hoverButton_ == id) && !active;
        RectF rect(14.0f, 124.0f + i * 46.0f, 204.0f, 40.0f);
        if (active) {
            fillRound(g, rect, 10.0f, color(Theme::SidebarActive));
        } else if (hovered) {
            fillRound(g, rect, 10.0f, color(Theme::SidebarHover));
        }
        Color textColor = (active || hovered) ? color(Theme::White) : color(Theme::SidebarText);
        Color iconColor = (active || hovered) ? color(Theme::White) : color(Theme::SidebarMuted);
        drawIcon(g, navIcon[i], RectF(rect.X + 14.0f, rect.Y + 11.0f, 18.0f, 18.0f), iconColor, 2.0f);
        drawText(g, navText[i], RectF(rect.X + 42.0f, rect.Y, 138.0f, rect.Height), 12.8f, textColor,
                 active ? FontStyleBold : FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        if (i == 1 || i == 2) {
            std::wstring count = intText(i == 1 ? warehouse_.itemCount() : warehouse_.operationCount());
            drawText(g, count, RectF(rect.X + rect.Width - 52.0f, rect.Y, 38.0f, rect.Height), 11.2f,
                     active ? Color(255, 219, 234, 254) : color(Theme::SidebarMuted), FontStyleRegular,
                     StringAlignmentFar, StringAlignmentCenter, false);
        }
    }

    float helpY = static_cast<float>(h) - 168.0f;
    RectF help(14.0f, helpY, 204.0f, 64.0f);
    bool helpHover = hoverButton_ == ID_HELP_NAV;
    fillRound(g, help, 12.0f, helpHover ? color(Theme::SidebarHover) : Color(255, 24, 33, 50));
    strokeRound(g, RectF(help.X + 0.5f, help.Y + 0.5f, help.Width - 1.0f, help.Height - 1.0f), 12.0f,
                helpHover ? color(RGB(59, 130, 246)) : Color(255, 38, 52, 74), 1.0f);
    fillRound(g, RectF(26.0f, helpY + 16.0f, 32.0f, 32.0f), 9.0f, Color(60, 96, 165, 250));
    drawIcon(g, ICON_HELP, RectF(33.0f, helpY + 23.0f, 18.0f, 18.0f), color(RGB(147, 197, 253)), 2.0f);
    drawText(g, L"Нужна помощь?", RectF(68.0f, helpY + 13.0f, 140.0f, 20.0f), 12.5f, color(Theme::White),
             FontStyleBold);
    drawText(g, L"Нажмите F1", RectF(68.0f, helpY + 33.0f, 140.0f, 18.0f), 11.2f, color(Theme::SidebarMuted));

    drawText(g, L"Салахов А. Л. · 861-ТОП243", RectF(24.0f, static_cast<float>(h) - 78.0f, 192.0f, 18.0f), 10.6f,
             color(Theme::SidebarMuted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    drawText(g, L"Версия 1.0 · КНИТУ, 2026", RectF(24.0f, static_cast<float>(h) - 58.0f, 192.0f, 18.0f), 10.6f,
             color(RGB(100, 116, 139)), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
}

// Метод paintHeader — рисует верхнюю часть страницы: заголовок раздела,
// подзаголовок с текущими показателями и поле поиска на страницах
// «Номенклатура» и «Журнал операций».
void MainWindow::paintHeader(Graphics& g, int w, int h) {
    (void)h;
    const wchar_t* title = L"Панель управления";
    std::wstring subtitle;
    switch (page_) {
        case PAGE_DASHBOARD:
            title = L"Панель управления";
            subtitle = L"Обзор остатков, дефицита и последних операций";
            break;
        case PAGE_ITEMS:
            title = L"Номенклатура";
            subtitle = L"Позиций: " + intText(warehouse_.itemCount()) + L" · стоимость запасов " +
                       moneyText(warehouse_.totalValue());
            break;
        case PAGE_OPERATIONS:
            title = L"Журнал операций";
            subtitle = L"Всего записей: " + intText(warehouse_.operationCount()) + L" · показано: " +
                       intText(opFilteredCount_) + L" · новые сверху";
            break;
        case PAGE_REPORTS:
            title = L"Отчёты";
            subtitle = L"Готовые документы для печати и выгрузки в Excel";
            break;
    }
    drawText(g, title, RectF(static_cast<float>(kContentX), 20.0f, 620.0f, 36.0f), 25.0f, color(Theme::Text),
             FontStyleBold, StringAlignmentNear, StringAlignmentCenter, false);
    drawText(g, subtitle, RectF(static_cast<float>(kContentX), 56.0f, 780.0f, 20.0f), 12.3f, color(Theme::Muted),
             FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);

    if (page_ == PAGE_ITEMS || page_ == PAGE_OPERATIONS) {
        bool focused = (GetFocus() == searchEdit_);
        fillRound(g, searchRect_, 11.0f, color(Theme::White));
        strokeRound(g, RectF(searchRect_.X + 0.5f, searchRect_.Y + 0.5f, searchRect_.Width - 1.0f,
                             searchRect_.Height - 1.0f),
                    11.0f, focused ? color(Theme::Accent) : color(Theme::BorderStrong), focused ? 1.6f : 1.0f);
        drawIcon(g, ICON_SEARCH, RectF(searchRect_.X + 14.0f, searchRect_.Y + 11.0f, 18.0f, 18.0f),
                 focused ? color(Theme::Accent) : color(Theme::Muted), 2.0f);
    }
    (void)w;
}

// Метод paintDashboard — рисует главную страницу «Панель управления»:
// четыре карточки показателей (позиции, стоимость запасов, дефицит, операции),
// диаграмму стоимости по категориям, список дефицитных позиций и последние операции.
void MainWindow::paintDashboard(Graphics& g, int w, int h) {
    const float cx = static_cast<float>(kContentX);
    const float cw = static_cast<float>(w - kContentX - kRightMargin);
    paintButtons(g, ID_Q_ADD, ID_Q_HELP);

    // Верхний ряд — четыре карточки с основными показателями склада.
    const float gap = 16.0f;
    const float cardW = (cw - gap * 3.0f) / 4.0f;
    const float cardY = 142.0f;
    const float cardH = 116.0f;
    int lowCount = warehouse_.lowStockCount();
    for (int i = 0; i < 4; ++i) {
        RectF card(cx + i * (cardW + gap), cardY, cardW, cardH);
        drawPanel(g, card, 16.0f);
        COLORREF tint = Theme::Accent;
        COLORREF soft = Theme::BlueSoft;
        int icon = ICON_BOX;
        std::wstring title;
        std::wstring value;
        std::wstring sub;
        float valueSize = 25.0f;
        if (i == 0) {
            tint = Theme::Accent;
            soft = Theme::BlueSoft;
            icon = ICON_BOX;
            title = L"Позиций на складе";
            value = intText(warehouse_.itemCount());
            sub = L"Категорий: " + intText(categoryCount_);
        } else if (i == 1) {
            tint = Theme::GreenDark;
            soft = Theme::GreenSoft;
            icon = ICON_REPORT;
            title = L"Стоимость запасов";
            value = moneyText(warehouse_.totalValue());
            valueSize = 20.0f;
            sub = L"Общий остаток: " + intText(warehouse_.totalQuantity()) + L" ед.";
        } else if (i == 2) {
            bool alarm = lowCount > 0;
            tint = alarm ? Theme::RedDark : Theme::GreenDark;
            soft = alarm ? Theme::RedSoft : Theme::GreenSoft;
            icon = alarm ? ICON_WARNING : ICON_CHECK;
            title = L"Ниже минимума";
            value = intText(lowCount);
            sub = alarm ? L"Требуют пополнения" : L"Все позиции в норме";
        } else {
            tint = Theme::Violet;
            soft = RGB(245, 243, 255);
            icon = ICON_LIST;
            title = L"Операций в журнале";
            value = intText(warehouse_.operationCount());
            sub = L"История не удаляется";
        }
        drawCardShadow(g, card, 16.0f);
        fillRound(g, card, 16.0f, color(Theme::Card));
        strokeRound(g, RectF(card.X + 0.5f, card.Y + 0.5f, card.Width - 1.0f, card.Height - 1.0f), 16.0f,
                    color(Theme::Border), 1.0f);
        fillRound(g, RectF(card.X + 16.0f, card.Y + 16.0f, 38.0f, 38.0f), 11.0f, color(soft));
        drawIcon(g, icon, RectF(card.X + 25.0f, card.Y + 25.0f, 20.0f, 20.0f), color(tint), 2.0f);
        drawText(g, title, RectF(card.X + 64.0f, card.Y + 15.0f, card.Width - 76.0f, 18.0f), 11.8f,
                 color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, value, RectF(card.X + 64.0f, card.Y + 34.0f, card.Width - 76.0f, 36.0f), valueSize,
                 color(Theme::Text), FontStyleBold, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, sub, RectF(card.X + 16.0f, card.Y + 82.0f, card.Width - 32.0f, 20.0f), 11.0f,
                 (i == 2 && lowCount > 0) ? color(Theme::RedDark) : color(Theme::Muted), FontStyleRegular,
                 StringAlignmentNear, StringAlignmentCenter, true);
    }

    // Второй ряд — позиции, требующие пополнения, и последние операции журнала.
    const float row2Y = cardY + cardH + 16.0f;
    const float row2H = 232.0f;
    const float leftW = (cw - 16.0f) * 0.56f;
    const float rightW = cw - 16.0f - leftW;

    RectF leftCard(cx, row2Y, leftW, row2H);
    drawPanel(g, leftCard, 16.0f);
    drawText(g, L"Требуют пополнения", RectF(leftCard.X + 20.0f, leftCard.Y + 14.0f, 240.0f, 24.0f), 14.5f,
             color(Theme::Text), FontStyleBold);
    if (lowCount > 0) {
        RectF badge(leftCard.X + leftCard.Width - 62.0f, leftCard.Y + 17.0f, 42.0f, 22.0f);
        drawBadge(g, badge, intText(lowCount), Theme::RedSoft, Theme::RedBorder, Theme::RedDark);
    }
    const Item* items = warehouse_.items();
    int lowShown = 0;
    int lowLimit = 4;
    for (int i = 0; i < warehouse_.itemCount() && lowShown < lowLimit; ++i) {
        const Item& item = items[i];
        if (!isLowStock(item)) {
            continue;
        }
        float ry = leftCard.Y + 50.0f + lowShown * 42.0f;
        bool hovered = hoverRowTable_ == 2 && hoverRow_ == i;
        if (hovered) {
            fillRound(g, RectF(leftCard.X + 10.0f, ry + 2.0f, leftCard.Width - 20.0f, 38.0f), 9.0f,
                      color(Theme::RowHover));
        }
        drawText(g, widen(item.code), RectF(leftCard.X + 22.0f, ry, 82.0f, 42.0f), 12.2f, color(Theme::Accent),
                 FontStyleBold, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(item.name), RectF(leftCard.X + 108.0f, ry, leftCard.Width - 108.0f - 132.0f, 42.0f), 12.6f,
                 color(Theme::Text), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        std::wstring qtyText = intText(item.quantity) + L" / " + intText(item.minStock);
        drawText(g, qtyText, RectF(leftCard.X + leftCard.Width - 138.0f, ry, 74.0f, 42.0f), 12.0f,
                 color(Theme::RedDark), FontStyleBold, StringAlignmentFar, StringAlignmentCenter, true);
        int deficit = item.minStock - item.quantity;
        if (deficit < 0) {
            deficit = 0;
        }
        RectF badge(leftCard.X + leftCard.Width - 58.0f, ry + 10.0f, 40.0f, 22.0f);
        drawBadge(g, badge, L"−" + intText(deficit), Theme::RedSoft, Theme::RedBorder, Theme::RedDark);
        ++lowShown;
    }
    if (lowShown == 0) {
        fillRound(g, RectF(leftCard.X + 22.0f, leftCard.Y + 64.0f, 44.0f, 44.0f), 12.0f, color(Theme::GreenSoft));
        drawIcon(g, ICON_CHECK, RectF(leftCard.X + 33.0f, leftCard.Y + 75.0f, 22.0f, 22.0f), color(Theme::GreenDark),
                 2.0f);
        drawText(g, L"Все позиции в норме", RectF(leftCard.X + 78.0f, leftCard.Y + 64.0f, leftCard.Width - 100.0f, 24.0f),
                 14.0f, color(Theme::Text), FontStyleBold);
        drawText(g, L"Остатки не ниже минимального запаса", RectF(leftCard.X + 78.0f, leftCard.Y + 88.0f, leftCard.Width - 100.0f, 20.0f),
                 11.5f, color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    }

    RectF rightCard(cx + leftW + 16.0f, row2Y, rightW, row2H);
    drawPanel(g, rightCard, 16.0f);
    drawText(g, L"Последние операции", RectF(rightCard.X + 20.0f, rightCard.Y + 14.0f, 240.0f, 24.0f), 14.5f,
             color(Theme::Text), FontStyleBold);
    const Operation* ops = warehouse_.operations();
    int opCount = warehouse_.operationCount();
    int opsShown = 0;
    for (int i = opCount - 1; i >= 0 && opsShown < 4; --i) {
        const Operation& op = ops[i];
        float ry = rightCard.Y + 50.0f + opsShown * 42.0f;
        COLORREF tint = operationColor(op.type);
        SolidBrush dot(color(tint));
        g.FillEllipse(&dot, rightCard.X + 22.0f, ry + 17.0f, 7.0f, 7.0f);
        drawText(g, widen(op.type), RectF(rightCard.X + 36.0f, ry, 108.0f, 42.0f), 11.8f, color(tint), FontStyleBold,
                 StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(op.itemName), RectF(rightCard.X + 146.0f, ry, rightCard.Width - 146.0f - 112.0f, 42.0f),
                 12.3f, color(Theme::Text), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(op.dateTime), RectF(rightCard.X + rightCard.Width - 112.0f, ry, 94.0f, 42.0f), 10.6f,
                 color(Theme::Muted), FontStyleRegular, StringAlignmentFar, StringAlignmentCenter, true);
        ++opsShown;
    }
    if (opCount == 0) {
        drawText(g, L"Операций пока нет", RectF(rightCard.X + 20.0f, rightCard.Y + 64.0f, rightCard.Width - 40.0f, 24.0f),
                 13.0f, color(Theme::Muted));
    }

    // Третий ряд — диаграмма стоимости запасов по категориям.
    const float row3Y = row2Y + row2H + 16.0f;
    float row3H = static_cast<float>(h - kStatusH - 14) - row3Y;
    if (row3H < 80.0f) {
        row3H = 80.0f;
    }
    RectF chartCard(cx, row3Y, cw, row3H);
    drawPanel(g, chartCard, 16.0f);
    drawText(g, L"Структура запасов по категориям", RectF(chartCard.X + 20.0f, chartCard.Y + 14.0f, 360.0f, 24.0f),
             14.5f, color(Theme::Text), FontStyleBold);
    drawText(g, L"Стоимость запасов, ₽", RectF(chartCard.X + chartCard.Width - 236.0f, chartCard.Y + 14.0f, 216.0f, 24.0f),
             11.2f, color(Theme::Muted), FontStyleRegular, StringAlignmentFar, StringAlignmentCenter, true);

    double values[kMaxCategories];
    double maxValue = 0.0;
    for (int c = 0; c < categoryCount_; ++c) {
        values[c] = 0.0;
        for (int i = 0; i < warehouse_.itemCount(); ++i) {
            if (items[i].category == categories_[c]) {
                values[c] += items[i].price * items[i].quantity;
            }
        }
        if (values[c] > maxValue) {
            maxValue = values[c];
        }
    }
    static const COLORREF palette[6] = {Theme::Accent, Theme::Green, Theme::Amber,
                                        Theme::Violet, Theme::Teal,    Theme::Rose};
    float barsTop = chartCard.Y + 48.0f;
    float barsAvail = chartCard.Height - 48.0f - 12.0f;
    int rowsFit = std::max(1, static_cast<int>(barsAvail / 34.0f));
    float rowH = std::min(34.0f, barsAvail / static_cast<float>(std::max(1, std::min(categoryCount_, rowsFit))));
    if (rowH < 20.0f) {
        rowH = 20.0f;
    }
    int shown = std::min(categoryCount_, std::max(0, static_cast<int>(barsAvail / rowH)));
    if (categoryCount_ == 0) {
        drawText(g, L"Добавьте товары, чтобы увидеть структуру запасов", RectF(chartCard.X + 20.0f, barsTop, chartCard.Width - 40.0f, 24.0f),
                 12.5f, color(Theme::Muted));
    }
    for (int c = 0; c < shown; ++c) {
        float ry = barsTop + c * rowH;
        float barH = std::min(10.0f, rowH - 10.0f);
        if (barH < 5.0f) {
            barH = 5.0f;
        }
        drawText(g, widen(categories_[c]), RectF(chartCard.X + 20.0f, ry, 186.0f, rowH), 12.0f, color(Theme::TextSoft),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        float trackX = chartCard.X + 214.0f;
        float trackW = chartCard.Width - 214.0f - 150.0f;
        float trackY = ry + (rowH - barH) / 2.0f;
        fillRound(g, RectF(trackX, trackY, trackW, barH), barH / 2.0f, color(RGB(238, 242, 247)));
        if (maxValue > 0.0 && values[c] > 0.0) {
            float fillW = static_cast<float>(values[c] / maxValue) * trackW;
            if (fillW < 8.0f) {
                fillW = 8.0f;
            }
            fillRound(g, RectF(trackX, trackY, fillW, barH), barH / 2.0f, color(palette[c % 6]));
        }
        drawText(g, moneyText(values[c]), RectF(chartCard.X + chartCard.Width - 138.0f, ry, 118.0f, rowH), 12.0f,
                 color(Theme::Text), FontStyleBold, StringAlignmentFar, StringAlignmentCenter, true);
    }
}

// Метод paintItems — рисует страницу «Номенклатура»: таблицу с заголовками столбцов,
// строками товаров (выделение, подсветка под курсором, статус «В норме» или «Дефицит»),
// полосу прокрутки и сообщение «Ничего не найдено», если фильтр ничего не дал.
void MainWindow::paintItems(Graphics& g, int w, int h) {
    paintButtons(g, ID_ADD, ID_DELETE);
    TableGeometry t = tableGeometry(w, h);
    drawPanel(g, RectF(t.x, t.y, t.w, t.h), 14.0f);

    {
        GraphicsState state = g.Save();
        g.SetClip(RectF(t.x, t.y, t.w, static_cast<float>(kTableHeadH)));
        fillRound(g, RectF(t.x, t.y, t.w, static_cast<float>(kTableHeadH) + 16.0f), 14.0f, color(Theme::TableHeader));
        g.Restore(state);
    }
    Pen headerLine(color(Theme::Border), 1.0f);
    g.DrawLine(&headerLine, t.x, t.y + kTableHeadH - 0.5f, t.x + t.w, t.y + kTableHeadH - 0.5f);

    const float cCode = t.x + 20.0f;
    const float cName = t.x + 132.0f;
    const float cCat = t.x + t.w - 556.0f;
    const float cQty = t.x + t.w - 398.0f;
    const float cMin = t.x + t.w - 290.0f;
    const float cPrice = t.x + t.w - 214.0f;
    const float cStatus = t.x + t.w - 100.0f;
    const float headY = t.y;
    drawText(g, L"АРТИКУЛ", RectF(cCode, headY, 100.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"НАИМЕНОВАНИЕ", RectF(cName, headY, 200.0f, static_cast<float>(kTableHeadH)), 10.4f,
             color(Theme::Muted), FontStyleBold);
    drawText(g, L"КАТЕГОРИЯ", RectF(cCat, headY, 140.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ОСТАТОК", RectF(cQty, headY, 94.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"МИНИМУМ", RectF(cMin, headY, 66.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ЦЕНА", RectF(cPrice, headY, 98.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold, StringAlignmentFar);
    drawText(g, L"СТАТУС", RectF(cStatus, headY, 82.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);

    const Item* items = warehouse_.items();
    GraphicsState state = g.Save();
    g.SetClip(RectF(t.x + 1.0f, t.rowsTop, t.w - 2.0f, t.rowsH));
    for (int row = 0; row < itemVisibleRows_; ++row) {
        int index = itemScroll_ + row;
        if (index >= filteredCount_) {
            break;
        }
        const Item& item = items[filtered_[index]];
        float ry = t.rowsTop + row * kItemRowH;
        bool selected = (!selectedCode_.empty() && item.code == selectedCode_);
        bool hovered = (hoverRowTable_ == 0 && hoverRow_ == index);
        if (selected) {
            fillRound(g, RectF(t.x + 6.0f, ry + 2.0f, t.w - 12.0f, kItemRowH - 4.0f), 9.0f, color(Theme::RowSelected));
            fillRound(g, RectF(t.x + 11.0f, ry + 10.0f, 3.0f, kItemRowH - 20.0f), 1.5f, color(Theme::Accent));
        } else if (hovered) {
            fillRound(g, RectF(t.x + 6.0f, ry + 2.0f, t.w - 12.0f, kItemRowH - 4.0f), 9.0f, color(Theme::RowHover));
        }
        bool low = isLowStock(item);
        drawText(g, widen(item.code), RectF(cCode, ry, 104.0f, kItemRowH), 12.4f, color(Theme::Accent), FontStyleBold,
                 StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(item.name), RectF(cName, ry, cCat - cName - 12.0f, kItemRowH), 13.0f, color(Theme::Text),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(item.category), RectF(cCat, ry, 150.0f, kItemRowH), 11.8f, color(Theme::Muted),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, intText(item.quantity) + L" " + widen(item.unit), RectF(cQty, ry, 100.0f, kItemRowH), 13.0f,
                 low ? color(Theme::RedDark) : color(Theme::Text), FontStyleBold, StringAlignmentNear,
                 StringAlignmentCenter, true);
        drawText(g, intText(item.minStock), RectF(cMin, ry, 66.0f, kItemRowH), 12.2f, color(Theme::Muted),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, moneyText(item.price), RectF(cPrice, ry, 98.0f, kItemRowH), 12.2f, color(Theme::TextSoft),
                 FontStyleRegular, StringAlignmentFar, StringAlignmentCenter, true);
        RectF badge(cStatus, ry + (kItemRowH - 22.0f) / 2.0f, 82.0f, 22.0f);
        if (low) {
            drawBadge(g, badge, L"Дефицит", Theme::RedSoft, Theme::RedBorder, Theme::RedDark);
        } else {
            drawBadge(g, badge, L"В норме", Theme::GreenSoft, Theme::GreenBorder, Theme::GreenDark);
        }
    }
    g.Restore(state);

    if (filteredCount_ == 0) {
        float centerY = t.rowsTop + t.rowsH / 2.0f - 44.0f;
        RectF circle(t.x + t.w / 2.0f - 28.0f, centerY, 56.0f, 56.0f);
        fillRound(g, circle, 16.0f, color(Theme::BlueSoft));
        drawIcon(g, ICON_SEARCH, RectF(circle.X + 16.0f, circle.Y + 16.0f, 24.0f, 24.0f), color(Theme::Accent), 2.0f);
        drawText(g, L"Ничего не найдено", RectF(t.x, centerY + 68.0f, t.w, 26.0f), 15.0f, color(Theme::Text),
                 FontStyleBold, StringAlignmentCenter);
        drawText(g, L"Измените поисковый запрос или выберите другую категорию",
                 RectF(t.x, centerY + 96.0f, t.w, 20.0f), 12.0f, color(Theme::Muted), FontStyleRegular,
                 StringAlignmentCenter, StringAlignmentCenter, true);
    }

    itemScrollTrack_ = RectF();
    itemScrollThumb_ = RectF();
    if (filteredCount_ > itemVisibleRows_ && itemVisibleRows_ > 0) {
        float trackH = t.rowsH - 8.0f;
        float trackX = t.x + t.w - 13.0f;
        float trackY = t.rowsTop + 4.0f;
        float thumbH = std::max(28.0f, trackH * static_cast<float>(itemVisibleRows_) / static_cast<float>(filteredCount_));
        int maxScroll = filteredCount_ - itemVisibleRows_;
        float thumbY = trackY + (trackH - thumbH) * (maxScroll > 0 ? static_cast<float>(itemScroll_) / maxScroll : 0.0f);
        itemScrollTrack_ = RectF(trackX, trackY, 6.0f, trackH);
        itemScrollThumb_ = RectF(trackX, thumbY, 6.0f, thumbH);
        fillRound(g, itemScrollTrack_, 3.0f, color(RGB(241, 245, 249)));
        fillRound(g, itemScrollThumb_, 3.0f, color(scrollDrag_ == 1 ? Theme::Accent : Theme::BorderStrong));
    }
}

// Метод paintOperations — рисует страницу «Журнал операций»: таблицу операций
// (дата, тип с цветной точкой, товар, изменение со знаком, остаток до и после,
// комментарий), полосу прокрутки и сообщение, если операций не найдено.
void MainWindow::paintOperations(Graphics& g, int w, int h) {
    paintButtons(g, ID_OPS_FILTER, ID_OPS_EXPORT);
    TableGeometry t = tableGeometry(w, h);
    drawPanel(g, RectF(t.x, t.y, t.w, t.h), 14.0f);

    {
        GraphicsState state = g.Save();
        g.SetClip(RectF(t.x, t.y, t.w, static_cast<float>(kTableHeadH)));
        fillRound(g, RectF(t.x, t.y, t.w, static_cast<float>(kTableHeadH) + 16.0f), 14.0f, color(Theme::TableHeader));
        g.Restore(state);
    }
    Pen headerLine(color(Theme::Border), 1.0f);
    g.DrawLine(&headerLine, t.x, t.y + kTableHeadH - 0.5f, t.x + t.w, t.y + kTableHeadH - 0.5f);

    const float cDate = t.x + 20.0f;
    const float cType = t.x + 154.0f;
    const float cItem = t.x + 308.0f;
    const float cDelta = t.x + t.w - 432.0f;
    const float cBalance = t.x + t.w - 350.0f;
    const float cNote = t.x + t.w - 212.0f;
    drawText(g, L"ДАТА И ВРЕМЯ", RectF(cDate, t.y, 130.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ОПЕРАЦИЯ", RectF(cType, t.y, 140.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ТОВАР", RectF(cItem, t.y, 200.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ИЗМЕНЕНИЕ", RectF(cDelta, t.y, 74.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"ОСТАТОК", RectF(cBalance, t.y, 130.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);
    drawText(g, L"КОММЕНТАРИЙ", RectF(cNote, t.y, 194.0f, static_cast<float>(kTableHeadH)), 10.4f, color(Theme::Muted),
             FontStyleBold);

    const Operation* ops = warehouse_.operations();
    GraphicsState state = g.Save();
    g.SetClip(RectF(t.x + 1.0f, t.rowsTop, t.w - 2.0f, t.rowsH));
    for (int row = 0; row < opVisibleRows_; ++row) {
        int index = opScroll_ + row;
        if (index >= opFilteredCount_) {
            break;
        }
        const Operation& op = ops[opFiltered_[index]];
        float ry = t.rowsTop + row * kOpRowH;
        bool hovered = (hoverRowTable_ == 1 && hoverRow_ == index);
        if (hovered) {
            fillRound(g, RectF(t.x + 6.0f, ry + 2.0f, t.w - 12.0f, kOpRowH - 4.0f), 9.0f, color(Theme::RowHover));
        }
        COLORREF tint = operationColor(op.type);
        drawText(g, widen(op.dateTime), RectF(cDate, ry, 132.0f, kOpRowH), 11.8f, color(Theme::TextSoft),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        SolidBrush dot(color(tint));
        g.FillEllipse(&dot, cType, ry + kOpRowH / 2.0f - 3.0f, 7.0f, 7.0f);
        drawText(g, widen(op.type), RectF(cType + 14.0f, ry, 140.0f, kOpRowH), 12.0f, color(tint), FontStyleBold,
                 StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(op.itemName), RectF(cItem, ry + 4.0f, t.w - 308.0f - 440.0f, 18.0f), 12.4f,
                 color(Theme::Text), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, widen(op.itemCode), RectF(cItem, ry + 21.0f, t.w - 308.0f - 440.0f, 16.0f), 10.6f,
                 color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        std::wstring deltaText;
        COLORREF deltaColor = Theme::Muted;
        if (op.delta > 0) {
            deltaText = L"+" + intText(op.delta);
            deltaColor = Theme::GreenDark;
        } else if (op.delta < 0) {
            deltaText = L"−" + intText(-op.delta);
            deltaColor = Theme::RedDark;
        } else {
            deltaText = L"0";
        }
        drawText(g, deltaText, RectF(cDelta, ry, 74.0f, kOpRowH), 13.0f, color(deltaColor), FontStyleBold,
                 StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, intText(op.beforeQty) + L" → " + intText(op.afterQty), RectF(cBalance, ry, 130.0f, kOpRowH), 11.8f,
                 color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        drawText(g, op.note.empty() ? std::wstring(L"—") : widen(op.note), RectF(cNote, ry, 194.0f, kOpRowH), 11.6f,
                 color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    }
    g.Restore(state);

    if (opFilteredCount_ == 0) {
        float centerY = t.rowsTop + t.rowsH / 2.0f - 44.0f;
        RectF circle(t.x + t.w / 2.0f - 28.0f, centerY, 56.0f, 56.0f);
        fillRound(g, circle, 16.0f, color(Theme::BlueSoft));
        drawIcon(g, ICON_LIST, RectF(circle.X + 16.0f, circle.Y + 16.0f, 24.0f, 24.0f), color(Theme::Accent), 2.0f);
        drawText(g, L"Операций не найдено", RectF(t.x, centerY + 68.0f, t.w, 26.0f), 15.0f, color(Theme::Text),
                 FontStyleBold, StringAlignmentCenter);
        drawText(g, L"Измените фильтр по типу операции или поисковый запрос",
                 RectF(t.x, centerY + 96.0f, t.w, 20.0f), 12.0f, color(Theme::Muted), FontStyleRegular,
                 StringAlignmentCenter, StringAlignmentCenter, true);
    }

    opScrollTrack_ = RectF();
    opScrollThumb_ = RectF();
    if (opFilteredCount_ > opVisibleRows_ && opVisibleRows_ > 0) {
        float trackH = t.rowsH - 8.0f;
        float trackX = t.x + t.w - 13.0f;
        float trackY = t.rowsTop + 4.0f;
        float thumbH = std::max(28.0f, trackH * static_cast<float>(opVisibleRows_) / static_cast<float>(opFilteredCount_));
        int maxScroll = opFilteredCount_ - opVisibleRows_;
        float thumbY = trackY + (trackH - thumbH) * (maxScroll > 0 ? static_cast<float>(opScroll_) / maxScroll : 0.0f);
        opScrollTrack_ = RectF(trackX, trackY, 6.0f, trackH);
        opScrollThumb_ = RectF(trackX, thumbY, 6.0f, thumbH);
        fillRound(g, opScrollTrack_, 3.0f, color(RGB(241, 245, 249)));
        fillRound(g, opScrollThumb_, 3.0f, color(scrollDrag_ == 2 ? Theme::Accent : Theme::BorderStrong));
    }
}

// Метод paintReports — рисует страницу «Отчёты»: три карточки отчётов
// (ведомость остатков, дефицит запасов, журнал операций) с кнопками TXT, CSV и «Печать»,
// а также панель папки отчётов с именем последнего сохранённого файла.
void MainWindow::paintReports(Graphics& g, int w, int h) {
    const float cx = static_cast<float>(kContentX);
    const float cw = static_cast<float>(w - kContentX - kRightMargin);
    (void)h;

    struct ReportCard {
        const wchar_t* title;
        const wchar_t* description;
        int icon;
        COLORREF tint;
        COLORREF soft;
    };
    const ReportCard cards[3] = {
        {L"Ведомость остатков",
         L"Полный список позиций склада: артикул, категория, остаток, минимальный запас, цена и сумма по каждой позиции.",
         ICON_BOX, Theme::Accent, Theme::BlueSoft},
        {L"Дефицит запасов",
         L"Позиции, остаток которых ниже минимального. Для каждой позиции указана нехватка и сумма, нужная на пополнение.",
         ICON_WARNING, Theme::AmberDark, Theme::AmberFill},
        {L"Журнал операций",
         L"Все движения товаров: приход, расход, инвентаризация, добавление и редактирование. Помогает проверить историю учёта.",
         ICON_LIST, Theme::GreenDark, Theme::GreenSoft},
    };
    for (int i = 0; i < 3; ++i) {
        float cardY = static_cast<float>(kReportCardY + i * (kReportCardH + kReportCardGap));
        RectF card(cx, cardY, cw, static_cast<float>(kReportCardH));
        drawPanel(g, card, 16.0f);
        fillRound(g, RectF(card.X + 20.0f, card.Y + 20.0f, 44.0f, 44.0f), 12.0f, color(cards[i].soft));
        drawIcon(g, cards[i].icon, RectF(card.X + 31.0f, card.Y + 31.0f, 22.0f, 22.0f), color(cards[i].tint), 2.0f);
        drawText(g, cards[i].title, RectF(card.X + 80.0f, card.Y + 16.0f, card.Width - 100.0f, 26.0f), 16.5f,
                 color(Theme::Text), FontStyleBold);
        drawWrapped(g, cards[i].description, RectF(card.X + 80.0f, card.Y + 45.0f, card.Width - 104.0f, 40.0f), 12.0f,
                    color(Theme::TextSoft), 17.0f);
        drawText(g, L"Файлы сохраняются в папку reports", RectF(card.X + 80.0f, card.Y + static_cast<float>(kReportCardH) - 44.0f, 360.0f, 20.0f),
                 11.2f, color(Theme::Muted));
    }
    paintButtons(g, ID_REPORT_BASE, ID_REPORTS_FOLDER);

    RectF panel(cx, static_cast<float>(kReportsPanelY), cw, static_cast<float>(h - kStatusH - 14 - kReportsPanelY));
    if (panel.Height < 130.0f) {
        panel.Height = 130.0f;
    }
    drawPanel(g, panel, 16.0f);
    drawText(g, L"Папка отчётов", RectF(panel.X + 22.0f, panel.Y + 15.0f, 320.0f, 24.0f), 14.5f, color(Theme::Text),
             FontStyleBold);
    drawText(g, L"Файлы сохраняются рядом с программой в папке reports. Отсюда их удобно открыть и распечатать.",
             RectF(panel.X + 22.0f, panel.Y + 42.0f, panel.Width - 290.0f, 20.0f), 12.0f, color(Theme::Muted),
             FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    if (!lastReportName_.empty()) {
        fillRound(g, RectF(panel.X + 22.0f, panel.Y + 74.0f, panel.Width - 44.0f, 40.0f), 10.0f, color(Theme::BlueSoft));
        drawIcon(g, ICON_CHECK, RectF(panel.X + 36.0f, panel.Y + 85.0f, 18.0f, 18.0f), color(Theme::Accent), 2.0f);
        drawText(g, L"Последний сохранённый файл: " + lastReportName_,
                 RectF(panel.X + 64.0f, panel.Y + 74.0f, panel.Width - 88.0f, 40.0f), 12.2f, color(Theme::Text),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    } else {
        drawText(g, L"В этой сессии отчёты ещё не формировались", RectF(panel.X + 22.0f, panel.Y + 74.0f, panel.Width - 44.0f, 40.0f),
                 12.0f, color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    }
}

// Метод paintStatusBar — рисует нижнюю строку состояния: зелёную точку,
// сведения об автоматическом сохранении данных и подсказку по горячим клавишам.
void MainWindow::paintStatusBar(Graphics& g, int w, int h) {
    float y = static_cast<float>(h - kStatusH);
    SolidBrush background(color(Theme::Card));
    g.FillRectangle(&background, static_cast<REAL>(kSidebarW), y, static_cast<REAL>(w - kSidebarW),
                    static_cast<REAL>(kStatusH));
    Pen line(color(Theme::Border), 1.0f);
    g.DrawLine(&line, static_cast<float>(kSidebarW), y + 0.5f, static_cast<float>(w), y + 0.5f);
    SolidBrush dot(color(Theme::Green));
    g.FillEllipse(&dot, static_cast<float>(kContentX), y + 12.0f, 6.0f, 6.0f);
    drawText(g, L"Данные сохраняются автоматически · data/warehouse.csv, data/operations.csv",
             RectF(static_cast<float>(kContentX + 14), y, 620.0f, static_cast<float>(kStatusH)), 11.0f,
             color(Theme::Muted), FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    drawText(g, L"F1 — справка  ·  Ctrl+N — новый товар  ·  F5 — обновить",
             RectF(static_cast<float>(w - kRightMargin - 420), y, 420.0f, static_cast<float>(kStatusH)), 11.0f,
             color(Theme::Muted), FontStyleRegular, StringAlignmentFar, StringAlignmentCenter, true);
}

// Метод paintToast — рисует всплывающее уведомление в правом нижнем углу окна.
// Если текста нет или время показа истекло, уведомление не рисуется.
// Ширина плашки подбирается по длине текста и ограничивается шириной окна.
void MainWindow::paintToast(Graphics& g, int w, int h) {
    if (toastText_.empty() || GetTickCount64() > toastUntil_) {
        return;
    }
    FontFamily family(L"Segoe UI");
    Font font(&family, 12.8f, FontStyleRegular, UnitPixel);
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF measured(0.0f, 0.0f, 0.0f, 0.0f);
    g.MeasureString(toastText_.c_str(), static_cast<INT>(toastText_.size()), &font, PointF(0.0f, 0.0f), &format,
                    &measured);
    float textWidth = measured.Width + 6.0f;
    float maxTextWidth = static_cast<float>(w - kSidebarW) - 130.0f;
    if (textWidth > maxTextWidth) {
        textWidth = maxTextWidth;
    }
    float width = textWidth + 66.0f;
    float height = 44.0f;
    float x = static_cast<float>(w - kRightMargin) - width;
    float y = static_cast<float>(h - kStatusH) - 16.0f - height;
    fillRound(g, RectF(x, y + 4.0f, width, height), 12.0f, color(RGB(15, 23, 42), 36));
    fillRound(g, RectF(x, y, width, height), 12.0f, color(toastColor_));
    drawIcon(g, ICON_CHECK, RectF(x + 16.0f, y + 13.0f, 18.0f, 18.0f), color(Theme::White), 2.0f);
    drawText(g, toastText_, RectF(x + 42.0f, y, width - 56.0f, height), 12.8f, color(Theme::White),
             FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
}

// Метод handleMessage обрабатывает все сообщения главного окна:
// WM_PAINT — перерисовка окна через двойную буферизацию (в отдельный буфер, без мерцания),
// WM_CREATE — начальная настройка окна, WM_SIZE — пересчёт раскладки при изменении размера,
// WM_GETMINMAXINFO — минимальный размер окна, WM_MOUSEMOVE / WM_MOUSELEAVE — подсветка
// под курсором, WM_LBUTTONDOWN / WM_LBUTTONUP — кнопки и перетаскивание ползунка,
// WM_LBUTTONDBLCLK — редактирование товара по двойному щелчку,
// WM_MOUSEWHEEL — прокрутка колесом, WM_SETCURSOR — курсор «рука»,
// WM_KEYDOWN и kHotkeyMessage — горячие клавиши, WM_COMMAND — ввод в поле поиска,
// WM_TIMER — скрытие уведомления, WM_CTLCOLOREDIT — цвета поля поиска,
// WM_CLOSE и WM_DESTROY — завершение работы программы.
LRESULT MainWindow::handleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd_, &ps);
            RECT rc;
            GetClientRect(hwnd_, &rc);
            int width = rc.right - rc.left;
            int height = rc.bottom - rc.top;
            if (width > 0 && height > 0) {
                HDC memDC = CreateCompatibleDC(hdc);
                HBITMAP bitmap = CreateCompatibleBitmap(hdc, width, height);
                HBITMAP oldBitmap = reinterpret_cast<HBITMAP>(SelectObject(memDC, bitmap));
                {
                    Graphics g(memDC);
                    g.SetSmoothingMode(SmoothingModeAntiAlias);
                    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
                    paint(g, width, height);
                }
                BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
                SelectObject(memDC, oldBitmap);
                DeleteObject(bitmap);
                DeleteDC(memDC);
            }
            EndPaint(hwnd_, &ps);
            return 0;
        }
        case WM_CREATE:
            onCreate();
            return 0;
        case WM_SIZE:
            clientWidth_ = LOWORD(lParam);
            clientHeight_ = HIWORD(lParam);
            if (clientWidth_ > 0 && clientHeight_ > 0 && searchEdit_ != nullptr) {
                layoutButtons(clientWidth_, clientHeight_);
                positionSearchEdit();
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam);
            RECT rc = {0, 0, 1320, 780};
            AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
            info->ptMinTrackSize.x = rc.right - rc.left;
            info->ptMinTrackSize.y = rc.bottom - rc.top;
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            if (scrollDrag_ != 0) {
                updateScrollFromMouse(y);
            }
            int hit = hitButton(x, y);
            int table = -1;
            int row = -1;
            int itemRow = itemRowAt(x, y, clientWidth_, clientHeight_);
            if (itemRow >= 0) {
                table = 0;
                row = itemRow;
            } else {
                int operationRow = opRowAt(x, y, clientWidth_, clientHeight_);
                if (operationRow >= 0) {
                    table = 1;
                    row = operationRow;
                }
            }
            if (hit != hoverButton_ || table != hoverRowTable_ || row != hoverRow_) {
                hoverButton_ = hit;
                hoverRowTable_ = table;
                hoverRow_ = row;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            if (!trackingMouse_) {
                TRACKMOUSEEVENT track;
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd_;
                track.dwHoverTime = 0;
                TrackMouseEvent(&track);
                trackingMouse_ = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            trackingMouse_ = false;
            if (hoverButton_ != -1 || hoverRow_ != -1 || hoverRowTable_ != -1) {
                hoverButton_ = -1;
                hoverRow_ = -1;
                hoverRowTable_ = -1;
                InvalidateRect(hwnd_, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            SetFocus(hwnd_);
            int hit = hitButton(x, y);
            pressedButton_ = hit;
            if (hit != -1) {
                SetCapture(hwnd_);
            } else if (page_ == PAGE_ITEMS && pointInScrollArea(itemScrollTrack_, x, y) && itemScrollThumb_.Width > 0.0f) {
                scrollDrag_ = 1;
                scrollDragOffset_ = (static_cast<float>(y) >= itemScrollThumb_.Y &&
                                     static_cast<float>(y) <= itemScrollThumb_.Y + itemScrollThumb_.Height)
                                        ? static_cast<float>(y) - itemScrollThumb_.Y
                                        : itemScrollThumb_.Height / 2.0f;
                SetCapture(hwnd_);
                updateScrollFromMouse(y);
            } else if (page_ == PAGE_OPERATIONS && pointInScrollArea(opScrollTrack_, x, y) && opScrollThumb_.Width > 0.0f) {
                scrollDrag_ = 2;
                scrollDragOffset_ = (static_cast<float>(y) >= opScrollThumb_.Y &&
                                     static_cast<float>(y) <= opScrollThumb_.Y + opScrollThumb_.Height)
                                        ? static_cast<float>(y) - opScrollThumb_.Y
                                        : opScrollThumb_.Height / 2.0f;
                SetCapture(hwnd_);
                updateScrollFromMouse(y);
            } else {
                int itemRow = itemRowAt(x, y, clientWidth_, clientHeight_);
                if (itemRow >= 0) {
                    selectRow(itemRow);
                    layoutButtons(clientWidth_, clientHeight_);
                }
            }
            InvalidateRect(hwnd_, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int pressed = pressedButton_;
            pressedButton_ = -1;
            scrollDrag_ = 0;
            if (GetCapture() == hwnd_) {
                ReleaseCapture();
            }
            int hit = hitButton(x, y);
            hoverButton_ = hit;
            InvalidateRect(hwnd_, nullptr, FALSE);
            if (pressed != -1 && hit == pressed) {
                handleButton(pressed);
            }
            return 0;
        }
        case WM_LBUTTONDBLCLK: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            if (page_ == PAGE_ITEMS) {
                int itemRow = itemRowAt(x, y, clientWidth_, clientHeight_);
                if (itemRow >= 0) {
                    selectRow(itemRow);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    openEditDialog();
                }
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            int lines = (delta / WHEEL_DELTA) * 3;
            if (page_ == PAGE_ITEMS) {
                int maxScroll = std::max(0, filteredCount_ - itemVisibleRows_);
                int next = itemScroll_ - lines;
                if (next < 0) {
                    next = 0;
                }
                if (next > maxScroll) {
                    next = maxScroll;
                }
                if (next != itemScroll_) {
                    itemScroll_ = next;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            } else if (page_ == PAGE_OPERATIONS) {
                int maxScroll = std::max(0, opFilteredCount_ - opVisibleRows_);
                int next = opScroll_ - lines;
                if (next < 0) {
                    next = 0;
                }
                if (next > maxScroll) {
                    next = maxScroll;
                }
                if (next != opScroll_) {
                    opScroll_ = next;
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
            }
            return 0;
        }
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                if (hoverButton_ != -1 || scrollDrag_ != 0) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
                POINT point;
                GetCursorPos(&point);
                ScreenToClient(hwnd_, &point);
                if ((page_ == PAGE_ITEMS && pointInScrollArea(itemScrollTrack_, point.x, point.y) &&
                     itemScrollThumb_.Width > 0.0f) ||
                    (page_ == PAGE_OPERATIONS && pointInScrollArea(opScrollTrack_, point.x, point.y) &&
                     opScrollThumb_.Width > 0.0f)) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
            return DefWindowProcW(hwnd_, message, wParam, lParam);
        case WM_KEYDOWN: {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (wParam == VK_F1 || wParam == VK_F5 || wParam == VK_RETURN || wParam == VK_ESCAPE ||
                wParam == VK_DELETE) {
                handleHotkey(wParam);
                return 0;
            }
            if (ctrl && (wParam == 'N' || wParam == 'F')) {
                handleHotkey(wParam);
                return 0;
            }
            if (wParam == VK_UP || wParam == VK_DOWN) {
                if (page_ == PAGE_ITEMS) {
                    moveSelection(wParam == VK_UP ? -1 : 1);
                    layoutButtons(clientWidth_, clientHeight_);
                    InvalidateRect(hwnd_, nullptr, FALSE);
                }
                return 0;
            }
            break;
        }
        case kHotkeyMessage:
            handleHotkey(wParam);
            return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == kSearchId && HIWORD(wParam) == EN_CHANGE) {
                if (page_ == PAGE_ITEMS) {
                    rebuildFilter();
                } else if (page_ == PAGE_OPERATIONS) {
                    rebuildOpFilter();
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            return 0;
        case WM_TIMER:
            if (wParam == static_cast<WPARAM>(kToastTimer)) {
                if (GetTickCount64() >= toastUntil_) {
                    toastText_.clear();
                    KillTimer(hwnd_, kToastTimer);
                }
                InvalidateRect(hwnd_, nullptr, FALSE);
                return 0;
            }
            break;
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, Theme::Text);
            SetBkColor(hdc, Theme::White);
            return reinterpret_cast<LRESULT>(whiteBrush_);
        }
        case WM_CLOSE:
            DestroyWindow(hwnd_);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0);
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}
