#include "Dialogs.h"

#include "UiDraw.h"
#include "UiTheme.h"
#include "Utils.h"

#include <windows.h>
#include <windowsx.h>
#include <gdiplus.h>

#include <cstring>
#include <string>

using namespace Gdiplus;
using namespace Ui;

namespace {

const int kAppIconResource = 101;
const wchar_t* kDialogClass = L"WarehouseFormDialog";
const wchar_t* kSplashClass = L"WarehouseSplashWindow";

const int kBtnOk = 4001;
const int kBtnCancel = 4002;
const int kEditIdBase = 5000;

const int kItemW = 540;
const int kItemH = 640;
const int kQtyW = 480;
const int kQtyH = 500;
const int kHelpW = 660;
const int kHelpH = 580;
const int kSplashW = 600;
const int kSplashH = 400;

// Перечисление DialogKind задаёт, какое окно открывает диалог:
// карточку товара, приход, расход, инвентаризацию или справку.
enum DialogKind {
    DK_ITEM = 0,
    DK_RECEIVE,
    DK_ISSUE,
    DK_INVENTORY,
    DK_HELP
};

// Структура FormDialog хранит всё состояние одного диалогового окна:
// дескрипторы окон и полей ввода, кнопки, введённые значения, текст ошибки,
// строку предпросмотра результата и служебные данные для рисования.
struct FormDialog {
    HWND hwnd;
    HWND owner;
    HINSTANCE instance;
    DialogKind kind;
    bool editMode;
    bool ok;
    bool trackingMouse;
    Warehouse* warehouse;
    Item initial;
    Item resultItem;
    int accountingQty;
    int quantity;
    std::string note;
    int helpPage;
    HWND edits[8];
    int editCount;
    UiButton buttons[4];
    int buttonCount;
    int hoverButton;
    int pressedButton;
    std::wstring errorText;
    std::wstring previewText;
    COLORREF previewColor;
    std::wstring unitText;
    int clientWidth;
    int clientHeight;
    HFONT editFont;
    HBRUSH whiteBrush;
    HBRUSH disabledBrush;
};

// Структура SplashState хранит состояние заставки:
// была ли нажата клавиша F1 и время запуска заставки (для полосы загрузки).
struct SplashState {
    bool f1Pressed;
    ULONGLONG startTime;
};

LRESULT CALLBACK dialogWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK splashWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

// Функция registerDialogClass регистрирует класс окна для всех диалогов программы.
// Окно рисуется полностью через GDI+, поэтому системная кисть фона не задаётся.
void registerDialogClass(HINSTANCE instance) {
    WNDCLASSEXW wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = dialogWindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(kAppIconResource));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kDialogClass;
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);
}

// Функция getEditText читает текст из стандартного поля ввода Windows.
// Возвращает широкую строку; для пустого поля возвращает пустую строку.
std::wstring getEditText(HWND edit) {
    if (edit == nullptr) {
        return L"";
    }
    int length = GetWindowTextLengthW(edit);
    if (length <= 0) {
        return L"";
    }
    std::wstring text(static_cast<std::size_t>(length) + 1, L'\0');
    int copied = GetWindowTextW(edit, &text[0], length + 1);
    text.resize(static_cast<std::size_t>(copied));
    return text;
}

// Функция setDialogError запоминает текст ошибки для диалога, подаёт звуковой сигнал
// и перерисовывает окно, чтобы ошибка сразу появилась на экране.
void setDialogError(FormDialog& dlg, const std::wstring& message) {
    dlg.errorText = message;
    MessageBeep(MB_ICONWARNING);
    InvalidateRect(dlg.hwnd, nullptr, FALSE);
}

// Функция addEdit создаёт стандартное поле ввода внутри диалога и запоминает его.
// Настраивает шрифт, отступы, ограничение длины и (если нужно) режим «только чтение».
// Возвращает дескриптор созданного поля.
HWND addEdit(FormDialog& dlg, int valueLimit, const std::wstring& value, bool readOnly,
             const RectF& box) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    if (readOnly) {
        style |= ES_READONLY;
    }
    int index = dlg.editCount;
    int left = static_cast<int>(box.X) + 10;
    int top = static_cast<int>(box.Y) + 6;
    int width = static_cast<int>(box.Width) - 20;
    int height = static_cast<int>(box.Height) - 12;
    HWND edit = CreateWindowExW(0, L"EDIT", value.c_str(), style, left, top, width, height, dlg.hwnd,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kEditIdBase + index)),
                                dlg.instance, nullptr);
    SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(dlg.editFont), TRUE);
    SendMessageW(edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(0, 0));
    SendMessageW(edit, EM_LIMITTEXT, static_cast<WPARAM>(valueLimit), 0);
    dlg.edits[dlg.editCount++] = edit;
    return edit;
}

// Функция addDialogButton добавляет кнопку в список кнопок диалога:
// задаёт номер, положение, подпись, стиль и значок.
void addDialogButton(FormDialog& dlg, int id, const std::wstring& text, ButtonStyle style, int icon,
                     float x, float y, float width, float height) {
    UiButton& button = dlg.buttons[dlg.buttonCount++];
    button.id = id;
    button.rect = RectF(x, y, width, height);
    button.text = text;
    button.style = style;
    button.icon = icon;
    button.enabled = true;
    button.visible = true;
}

// Функция paintInputBox рисует рамку и фон поля ввода.
// Если поле в фокусе, рамка становится синей; поле «только чтение» — серым.
void paintInputBox(Graphics& g, const FormDialog& dlg, int editIndex, const RectF& rect, bool readOnly) {
    bool focused = editIndex >= 0 && editIndex < dlg.editCount && GetFocus() == dlg.edits[editIndex];
    fillRound(g, rect, 9.0f, color(readOnly ? Theme::InputDisabled : Theme::White));
    Color border = focused ? color(Theme::Accent)
                           : color(readOnly ? Theme::Border : Theme::BorderStrong);
    strokeRound(g, RectF(rect.X + 0.5f, rect.Y + 0.5f, rect.Width - 1.0f, rect.Height - 1.0f), 9.0f,
                border, focused ? 1.6f : 1.0f);
}

// Функция paintFieldLabel рисует подпись к полю ввода в форме диалога.
void paintFieldLabel(Graphics& g, const wchar_t* text, float x, float y, float width) {
    drawText(g, text, RectF(x, y, width, 18.0f), 12.5f, color(Theme::TextSoft));
}

// Функция paintDivider рисует тонкую горизонтальную линию-разделитель.
void paintDivider(Graphics& g, float y, float width) {
    Pen pen(color(Theme::Border), 1.0f);
    g.DrawLine(&pen, 28.0f, y + 0.5f, width - 28.0f, y + 0.5f);
}

// Функция paintFooter рисует нижнюю панель диалога: фон, линию и все кнопки.
void paintFooter(Graphics& g, FormDialog& dlg) {
    float top = static_cast<float>(dlg.clientHeight) - 68.0f;
    SolidBrush bg(color(Theme::TableHeader));
    g.FillRectangle(&bg, 0.0f, top, static_cast<float>(dlg.clientWidth), 68.0f);
    Pen line(color(Theme::Border), 1.0f);
    g.DrawLine(&line, 0.0f, top + 0.5f, static_cast<float>(dlg.clientWidth), top + 0.5f);
    for (int i = 0; i < dlg.buttonCount; ++i) {
        const UiButton& button = dlg.buttons[i];
        drawButton(g, button, dlg.hoverButton == button.id, dlg.pressedButton == button.id);
    }
}

// Функция paintItemDialog рисует окно добавления или редактирования товара:
// заголовок, подписи и рамки семи полей ввода, информационную плашку
// и текст ошибки, если он есть.
void paintItemDialog(Graphics& g, FormDialog& dlg) {
    drawText(g, dlg.editMode ? L"Редактирование позиции" : L"Новая позиция", RectF(28.0f, 18.0f, 484.0f, 32.0f),
             22.0f, color(Theme::Text), FontStyleBold);
    drawText(g, L"Заполните карточку товара. Поля со звёздочкой обязательны.",
             RectF(28.0f, 52.0f, 484.0f, 20.0f), 12.5f, color(Theme::Muted));
    paintDivider(g, 80.0f, static_cast<float>(dlg.clientWidth));

    paintFieldLabel(g, L"Артикул *", 28.0f, 92.0f, 200.0f);
    drawText(g, dlg.editMode ? L"не изменяется" : L"например, EL-1005", RectF(352.0f, 92.0f, 160.0f, 18.0f),
             11.5f, color(Theme::Muted), FontStyleRegular, StringAlignmentFar);
    paintFieldLabel(g, L"Наименование *", 28.0f, 166.0f, 484.0f);
    paintFieldLabel(g, L"Категория *", 28.0f, 240.0f, 484.0f);
    paintFieldLabel(g, L"Единица измерения *", 28.0f, 314.0f, 140.0f);
    paintFieldLabel(g, dlg.editMode ? L"Остаток" : L"Начальный остаток", 172.0f, 314.0f, 150.0f);
    paintFieldLabel(g, L"Мин. остаток *", 336.0f, 314.0f, 176.0f);
    paintFieldLabel(g, L"Цена за единицу, \x20BD *", 28.0f, 388.0f, 220.0f);
    drawText(g, L"с копейками, например 128,50", RectF(264.0f, 420.0f, 248.0f, 18.0f), 12.0f,
             color(Theme::Muted));

    const RectF boxes[7] = {
        RectF(28.0f, 112.0f, 484.0f, 40.0f),
        RectF(28.0f, 186.0f, 484.0f, 40.0f),
        RectF(28.0f, 260.0f, 484.0f, 40.0f),
        RectF(28.0f, 334.0f, 130.0f, 40.0f),
        RectF(172.0f, 334.0f, 150.0f, 40.0f),
        RectF(336.0f, 334.0f, 176.0f, 40.0f),
        RectF(28.0f, 408.0f, 220.0f, 40.0f),
    };
    const bool readOnly[7] = {dlg.editMode, false, false, false, dlg.editMode, false, false};
    for (int i = 0; i < 7; ++i) {
        paintInputBox(g, dlg, i, boxes[i], readOnly[i]);
    }

    RectF banner(28.0f, 468.0f, 484.0f, 52.0f);
    fillRound(g, banner, 10.0f, color(Theme::BlueSoft));
    strokeRound(g, banner, 10.0f, color(Theme::BlueBorder));
    drawIcon(g, ICON_INFO, RectF(41.0f, 484.0f, 18.0f, 18.0f), color(Theme::Accent), 2.0f);
    const wchar_t* bannerText =
        dlg.editMode
            ? L"Остаток меняется только через операции «Приход», «Расход» и «Инвентаризация» — так сохраняется история учёта."
            : L"Начальный остаток попадёт в журнал как операция «Добавление». Позже остаток меняют через приход, расход и инвентаризацию.";
    drawWrapped(g, bannerText, RectF(67.0f, 476.0f, 432.0f, 38.0f), 11.5f, color(Theme::TextSoft), 15.5f);

    if (!dlg.errorText.empty()) {
        drawWrapped(g, dlg.errorText, RectF(28.0f, 528.0f, 484.0f, 40.0f), 12.0f, color(Theme::RedDark), 15.0f);
    }
    paintFooter(g, dlg);
}

// Функция quantityLabel возвращает подпись поля количества:
// для инвентаризации — «Фактический остаток», для прихода и расхода — «Количество».
std::wstring quantityLabel(const FormDialog& dlg) {
    if (dlg.kind == DK_INVENTORY) {
        return L"Фактический остаток, " + dlg.unitText + L" *";
    }
    return L"Количество, " + dlg.unitText + L" *";
}

// Функция paintQuantityDialog рисует окно прихода, расхода или инвентаризации:
// заголовок, карточку с текущим остатком и предпросмотром результата,
// поля количества и комментария, подсказки и текст ошибки.
void paintQuantityDialog(Graphics& g, FormDialog& dlg) {
    const wchar_t* heading = L"Оформление прихода";
    if (dlg.kind == DK_ISSUE) {
        heading = L"Оформление расхода";
    } else if (dlg.kind == DK_INVENTORY) {
        heading = L"Инвентаризация позиции";
    }
    drawText(g, heading, RectF(28.0f, 18.0f, 424.0f, 32.0f), 22.0f, color(Theme::Text), FontStyleBold);
    std::wstring subtitle = widen(dlg.initial.code) + L"  ·  " + widen(dlg.initial.name);
    drawText(g, subtitle, RectF(28.0f, 52.0f, 424.0f, 20.0f), 13.0f, color(Theme::Muted),
             FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
    paintDivider(g, 80.0f, static_cast<float>(dlg.clientWidth));

    RectF card(28.0f, 92.0f, 424.0f, 84.0f);
    COLORREF tint = Theme::BlueSoft;
    COLORREF tintBorder = Theme::BlueBorder;
    if (dlg.kind == DK_ISSUE) {
        tint = Theme::AmberFill;
        tintBorder = Theme::AmberButtonBorder;
    }
    fillRound(g, card, 12.0f, color(tint));
    strokeRound(g, card, 12.0f, color(tintBorder));

    drawText(g, L"Текущий остаток", RectF(48.0f, 104.0f, 170.0f, 18.0f), 11.5f, color(Theme::Muted));
    drawText(g, intText(dlg.accountingQty) + L" " + dlg.unitText, RectF(48.0f, 126.0f, 170.0f, 38.0f),
             26.0f, color(Theme::Text), FontStyleBold, StringAlignmentNear, StringAlignmentCenter, true);

    Pen separator(color(Theme::Border), 1.0f);
    g.DrawLine(&separator, 228.0f, 106.0f, 228.0f, 162.0f);

    const wchar_t* previewLabel = L"Станет после прихода";
    if (dlg.kind == DK_ISSUE) {
        previewLabel = L"Станет после расхода";
    } else if (dlg.kind == DK_INVENTORY) {
        previewLabel = L"Расхождение";
    }
    drawText(g, previewLabel, RectF(242.0f, 104.0f, 194.0f, 18.0f), 11.5f, color(Theme::Muted));
    std::wstring preview = dlg.previewText.empty() ? L"—" : dlg.previewText;
    drawText(g, preview, RectF(242.0f, 124.0f, 194.0f, 40.0f), 19.5f, color(dlg.previewColor),
             FontStyleBold, StringAlignmentNear, StringAlignmentCenter, true);

    drawText(g, quantityLabel(dlg), RectF(28.0f, 194.0f, 424.0f, 18.0f), 12.5f, color(Theme::TextSoft));
    paintInputBox(g, dlg, 0, RectF(28.0f, 218.0f, 424.0f, 40.0f), false);
    const wchar_t* qtyHint = L"Введите целое число больше нуля.";
    if (dlg.kind == DK_ISSUE) {
        drawText(g, L"Доступно к списанию: " + intText(dlg.accountingQty) + L" " + dlg.unitText + L".",
                 RectF(28.0f, 262.0f, 424.0f, 18.0f), 11.5f, color(Theme::Muted));
    } else if (dlg.kind == DK_INVENTORY) {
        drawText(g, L"Укажите количество, найденное при пересчёте.", RectF(28.0f, 262.0f, 424.0f, 18.0f),
                 11.5f, color(Theme::Muted));
    } else {
        drawText(g, qtyHint, RectF(28.0f, 262.0f, 424.0f, 18.0f), 11.5f, color(Theme::Muted));
    }

    drawText(g, L"Комментарий", RectF(28.0f, 288.0f, 424.0f, 18.0f), 12.5f, color(Theme::TextSoft));
    paintInputBox(g, dlg, 1, RectF(28.0f, 312.0f, 424.0f, 40.0f), false);
    drawText(g, L"Необязательно. Например, номер накладной или причина списания.",
             RectF(28.0f, 358.0f, 424.0f, 18.0f), 11.5f, color(Theme::Muted));

    if (!dlg.errorText.empty()) {
        drawWrapped(g, dlg.errorText, RectF(28.0f, 380.0f, 424.0f, 40.0f), 12.0f, color(Theme::RedDark), 15.0f);
    }
    paintFooter(g, dlg);
}

// Функция helpPageTitle возвращает название раздела справки по номеру страницы.
const wchar_t* helpPageTitle(int page) {
    if (page == 1) return L"Раздел «Номенклатура»";
    if (page == 2) return L"Раздел «Журнал операций»";
    if (page == 3) return L"Раздел «Отчёты»";
    return L"Раздел «Обзор»";
}

// Функция paintHelpDialog рисует окно справки: заголовок, вводный абзац,
// список возможностей раздела и таблицу горячих клавиш.
void paintHelpDialog(Graphics& g, FormDialog& dlg) {
    drawText(g, L"Справка", RectF(28.0f, 18.0f, 500.0f, 32.0f), 22.0f, color(Theme::Text), FontStyleBold);
    drawText(g, helpPageTitle(dlg.helpPage), RectF(28.0f, 52.0f, 604.0f, 20.0f), 13.0f, color(Theme::Muted));
    paintDivider(g, 80.0f, static_cast<float>(dlg.clientWidth));

    const wchar_t* intro = L"";
    const wchar_t* bullets[4] = {L"", L"", L"", L""};
    if (dlg.helpPage == 1) {
        intro = L"Раздел «Номенклатура» хранит карточки товаров, остатки и минимальные запасы. Здесь выполняются приход, расход и инвентаризация.";
        bullets[0] = L"Поиск ищет по названию и артикулу, фильтр — по категории.";
        bullets[1] = L"Выберите строку и нажмите «Приход», «Расход» или «Инвентаризация».";
        bullets[2] = L"Двойной щелчок по строке открывает редактирование карточки.";
        bullets[3] = L"Все изменения сразу сохраняются в файлы данных.";
    } else if (dlg.helpPage == 2) {
        intro = L"Журнал операций фиксирует каждое изменение остатков. Записи журнала не удаляются, чтобы историю учёта можно было проверить.";
        bullets[0] = L"Журнал хранит все складские операции без возможности удаления.";
        bullets[1] = L"Фильтр показывает операции только выбранного типа.";
        bullets[2] = L"Кнопка «Экспорт журнала» сохраняет отчёт в TXT и открывает его.";
        bullets[3] = L"История операций помогает контролировать остатки и находить ошибки.";
    } else if (dlg.helpPage == 3) {
        intro = L"В разделе «Отчёты» формируются готовые документы для печати и выгрузки в Excel. Файлы сохраняются в папку reports рядом с программой.";
        bullets[0] = L"Ведомость остатков — полный список позиций с ценами и суммами.";
        bullets[1] = L"Дефицит запасов — позиции ниже минимума и расчёт докупки.";
        bullets[2] = L"Журнал операций — движение товаров за всё время учёта.";
        bullets[3] = L"Отчёты сохраняются в папке reports в форматах TXT и CSV.";
    } else {
        intro = L"Раздел «Обзор» показывает состояние склада на текущий момент: сколько позиций хранится, какова стоимость запасов и что требует пополнения.";
        bullets[0] = L"Карточки сверху: позиции, общий остаток, стоимость запасов и дефицит.";
        bullets[1] = L"Диаграмма сравнивает стоимость запасов по категориям.";
        bullets[2] = L"Список справа — товары, остаток которых ниже минимума.";
        bullets[3] = L"Внизу — последние операции и кнопки быстрого перехода.";
    }

    drawWrapped(g, intro, RectF(28.0f, 94.0f, 604.0f, 42.0f), 13.0f, color(Theme::TextSoft), 19.0f);
    drawText(g, L"Что можно делать", RectF(28.0f, 140.0f, 604.0f, 22.0f), 14.0f, color(Theme::Text),
             FontStyleBold);
    float y = 168.0f;
    SolidBrush dot(color(Theme::Accent));
    for (int i = 0; i < 4; ++i) {
        g.FillEllipse(&dot, 32.0f, y + 7.0f, 5.0f, 5.0f);
        drawText(g, bullets[i], RectF(46.0f, y, 586.0f, 22.0f), 12.5f, color(Theme::TextSoft),
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, true);
        y += 23.0f;
    }

    y += 8.0f;
    drawText(g, L"Горячие клавиши", RectF(28.0f, y, 604.0f, 22.0f), 14.0f, color(Theme::Text), FontStyleBold);
    y += 27.0f;
    const wchar_t* hotkeys[8] = {
        L"F1 — открыть эту справку",
        L"Ctrl+N — добавить товар",
        L"Ctrl+F — перейти к поиску",
        L"F5 — перечитать данные с диска",
        L"Enter — открыть выбранный товар",
        L"Esc — снять выделение или закрыть окно",
        L"Tab / Shift+Tab — переход между полями",
        L"Delete — удалить выбранный товар",
    };
    for (int i = 0; i < 8; ++i) {
        g.FillEllipse(&dot, 32.0f, y + 7.0f, 5.0f, 5.0f);
        drawText(g, hotkeys[i], RectF(46.0f, y, 586.0f, 22.0f), 12.5f, color(Theme::TextSoft));
        y += 22.0f;
    }

    paintFooter(g, dlg);
    drawText(g, L"Складской учёт · версия 1.0 · Салахов А. Л., 861-ТОП243",
             RectF(28.0f, static_cast<float>(dlg.clientHeight) - 68.0f, 450.0f, 68.0f), 11.5f,
             color(Theme::Muted));
}

// Функция paintDialog заливает фон диалога и вызывает рисование нужного вида окна:
// карточки товара, справки или окна количества.
void paintDialog(Graphics& g, FormDialog& dlg) {
    g.Clear(color(Theme::White));
    if (dlg.kind == DK_ITEM) {
        paintItemDialog(g, dlg);
    } else if (dlg.kind == DK_HELP) {
        paintHelpDialog(g, dlg);
    } else {
        paintQuantityDialog(g, dlg);
    }
}

// Функция updateComputedText пересчитывает предпросмотр результата при вводе числа.
// Для прихода показывает будущий остаток, для расхода — остаток после списания
// или сообщение «Недостаточно», для инвентаризации — недостачу или излишек.
// Если введено не число, в предпросмотре остаётся прочерк.
void updateComputedText(FormDialog& dlg) {
    if (dlg.kind == DK_ITEM || dlg.kind == DK_HELP || dlg.editCount == 0) {
        return;
    }
    std::string raw = narrow(getEditText(dlg.edits[0]));
    int value = 0;
    bool valid = parseNonNegativeInt(raw, value) && value <= Warehouse::kMaxQuantity;
    if (dlg.kind == DK_INVENTORY) {
        if (!valid) {
            dlg.previewText = L"—";
            dlg.previewColor = Theme::Muted;
            return;
        }
        int delta = value - dlg.accountingQty;
        if (delta < 0) {
            dlg.previewText = L"Недостача: " + intText(-delta) + L" " + dlg.unitText;
            dlg.previewColor = Theme::RedDark;
        } else if (delta > 0) {
            dlg.previewText = L"Излишек: +" + intText(delta) + L" " + dlg.unitText;
            dlg.previewColor = Theme::GreenDark;
        } else {
            dlg.previewText = L"Расхождений нет";
            dlg.previewColor = Theme::GreenDark;
        }
        return;
    }
    if (!valid || value <= 0) {
        dlg.previewText = L"—";
        dlg.previewColor = Theme::Muted;
        return;
    }
    if (dlg.kind == DK_ISSUE) {
        if (value > dlg.accountingQty) {
            dlg.previewText = L"Недостаточно";
            dlg.previewColor = Theme::RedDark;
        } else {
            dlg.previewText = intText(dlg.accountingQty - value) + L" " + dlg.unitText;
            dlg.previewColor = Theme::Text;
        }
    } else {
        if (dlg.accountingQty > Warehouse::kMaxQuantity - value) {
            dlg.previewText = L"Слишком много";
            dlg.previewColor = Theme::RedDark;
        } else {
            dlg.previewText = intText(dlg.accountingQty + value) + L" " + dlg.unitText;
            dlg.previewColor = Theme::Text;
        }
    }
}

// Функция createDialogChildren создаёт поля ввода и кнопки для текущего вида диалога,
// заполняет их начальными значениями, ставит фокус на первое поле
// и сразу вычисляет предпросмотр результата.
void createDialogChildren(FormDialog& dlg) {
    dlg.editCount = 0;
    dlg.buttonCount = 0;
    dlg.hoverButton = -1;
    dlg.pressedButton = -1;
    dlg.trackingMouse = false;

    if (dlg.kind == DK_ITEM) {
        addEdit(dlg, 30, dlg.editMode ? widen(dlg.initial.code) : L"", dlg.editMode, RectF(28.0f, 112.0f, 484.0f, 40.0f));
        addEdit(dlg, 200, widen(dlg.initial.name), false, RectF(28.0f, 186.0f, 484.0f, 40.0f));
        addEdit(dlg, 100, widen(dlg.initial.category), false, RectF(28.0f, 260.0f, 484.0f, 40.0f));
        std::wstring unit = dlg.initial.unit.empty() ? L"шт" : widen(dlg.initial.unit);
        addEdit(dlg, 24, unit, false, RectF(28.0f, 334.0f, 130.0f, 40.0f));
        addEdit(dlg, 20, intText(dlg.initial.quantity), dlg.editMode, RectF(172.0f, 334.0f, 150.0f, 40.0f));
        addEdit(dlg, 20, intText(dlg.initial.minStock), false, RectF(336.0f, 334.0f, 176.0f, 40.0f));
        addEdit(dlg, 24, widen(formatNumber(dlg.initial.price, 2)), false, RectF(28.0f, 408.0f, 220.0f, 40.0f));
        addDialogButton(dlg, kBtnCancel, L"Отмена", BTN_SECONDARY, ICON_NONE, 190.0f, 588.0f, 120.0f, 40.0f);
        addDialogButton(dlg, kBtnOk, dlg.editMode ? L"Сохранить" : L"Добавить товар", BTN_PRIMARY,
                        dlg.editMode ? ICON_CHECK : ICON_PLUS, 322.0f, 588.0f, 190.0f, 40.0f);
    } else if (dlg.kind == DK_HELP) {
        addDialogButton(dlg, kBtnOk, L"Понятно", BTN_PRIMARY, ICON_NONE, 502.0f, 528.0f, 130.0f, 38.0f);
    } else {
        std::wstring qtyText;
        if (dlg.kind == DK_INVENTORY) {
            qtyText = intText(dlg.accountingQty);
        }
        addEdit(dlg, 20, qtyText, false, RectF(28.0f, 218.0f, 424.0f, 40.0f));
        addEdit(dlg, 200, L"", false, RectF(28.0f, 312.0f, 424.0f, 40.0f));
        const wchar_t* okText = L"Оприходовать";
        int okIcon = ICON_DOWNLOAD;
        if (dlg.kind == DK_ISSUE) {
            okText = L"Списать";
            okIcon = ICON_UPLOAD;
        } else if (dlg.kind == DK_INVENTORY) {
            okText = L"Зафиксировать";
            okIcon = ICON_CLIPBOARD;
        }
        addDialogButton(dlg, kBtnCancel, L"Отмена", BTN_SECONDARY, ICON_NONE, 158.0f, 448.0f, 112.0f, 40.0f);
        addDialogButton(dlg, kBtnOk, okText, BTN_PRIMARY, okIcon, 282.0f, 448.0f, 170.0f, 40.0f);
    }

    dlg.previewText = L"—";
    dlg.previewColor = Theme::Muted;
    updateComputedText(dlg);

    if (dlg.editCount > 0) {
        int focusIndex = 0;
        if (dlg.kind == DK_ITEM && dlg.editMode) {
            focusIndex = 1;
        }
        SetFocus(dlg.edits[focusIndex]);
        SendMessageW(dlg.edits[focusIndex], EM_SETSEL, 0, -1);
    }
}

// Функция commitDialog проверяет введённые данные и закрывает диалог при успехе.
// Для карточки товара разбирает все поля, проверяет уникальность артикула и корректность.
// Для прихода, расхода и инвентаризации проверяет количество по остатку и пределу.
// Если есть ошибка — показывает её в диалоге и оставляет окно открытым.
void commitDialog(FormDialog& dlg) {
    if (dlg.kind == DK_HELP) {
        dlg.ok = true;
        DestroyWindow(dlg.hwnd);
        return;
    }
    if (dlg.kind == DK_ITEM) {
        std::string code = dlg.editMode ? dlg.initial.code : narrow(getEditText(dlg.edits[0]));
        std::string name = narrow(getEditText(dlg.edits[1]));
        std::string category = narrow(getEditText(dlg.edits[2]));
        std::string unit = narrow(getEditText(dlg.edits[3]));
        int quantity = dlg.editMode ? dlg.initial.quantity : 0;
        if (!dlg.editMode && !parseNonNegativeInt(narrow(getEditText(dlg.edits[4])), quantity)) {
            setDialogError(dlg, L"Начальный остаток должен быть целым числом от 0 до 100 000 000.");
            SetFocus(dlg.edits[4]);
            return;
        }
        int minStock = 0;
        if (!parseNonNegativeInt(narrow(getEditText(dlg.edits[5])), minStock)) {
            setDialogError(dlg, L"Минимальный остаток должен быть целым числом от 0 до 100 000 000.");
            SetFocus(dlg.edits[5]);
            return;
        }
        double price = 0.0;
        if (!parseNonNegativeDouble(narrow(getEditText(dlg.edits[6])), price)) {
            setDialogError(dlg, L"Цена должна быть числом, например 128,50.");
            SetFocus(dlg.edits[6]);
            return;
        }
        Item item;
        item.code = normalizeItemCode(code);
        item.name = trim(name);
        item.category = trim(category);
        item.unit = trim(unit);
        item.quantity = quantity;
        item.minStock = minStock;
        item.price = price;
        std::string validationError;
        if (!validateItem(item, &validationError)) {
            setDialogError(dlg, widen(validationError));
            return;
        }
        if (!dlg.editMode && dlg.warehouse->findItem(item.code) != nullptr) {
            setDialogError(dlg, L"Товар с артикулом " + widen(item.code) + L" уже есть в номенклатуре.");
            SetFocus(dlg.edits[0]);
            return;
        }
        dlg.resultItem = item;
        dlg.ok = true;
        DestroyWindow(dlg.hwnd);
        return;
    }

    int value = 0;
    if (!parseNonNegativeInt(narrow(getEditText(dlg.edits[0])), value) || value > Warehouse::kMaxQuantity) {
        setDialogError(dlg, L"Введите целое число от 0 до 100 000 000.");
        SetFocus(dlg.edits[0]);
        return;
    }
    if (dlg.kind == DK_INVENTORY) {
        dlg.quantity = value;
    } else {
        if (value <= 0) {
            setDialogError(dlg, L"Количество должно быть больше нуля.");
            SetFocus(dlg.edits[0]);
            return;
        }
        if (dlg.kind == DK_ISSUE && value > dlg.accountingQty) {
            setDialogError(dlg, L"Недостаточно товара: доступно " + intText(dlg.accountingQty) + L" " +
                                    dlg.unitText + L". Уменьшите количество.");
            SetFocus(dlg.edits[0]);
            SendMessageW(dlg.edits[0], EM_SETSEL, 0, -1);
            return;
        }
        if (dlg.kind == DK_RECEIVE && dlg.accountingQty > Warehouse::kMaxQuantity - value) {
            setDialogError(dlg, L"Итоговый остаток превысит допустимый предел.");
            SetFocus(dlg.edits[0]);
            return;
        }
        dlg.quantity = value;
    }
    dlg.note = trim(narrow(getEditText(dlg.edits[1])));
    dlg.ok = true;
    DestroyWindow(dlg.hwnd);
}

// Функция showFormHelp показывает всплывающее окно справки по клавише F1:
// подсказку по текущему виду диалога и горячим клавишам.
void showFormHelp(const FormDialog& dlg) {
    const wchar_t* text = L"";
    if (dlg.kind == DK_ITEM) {
        text = L"Карточка товара\n\n"
               L"Артикул должен быть уникальным. Наименование, категория, единица измерения, минимальный остаток и цена обязательны.\n\n"
               L"Начальный остаток можно задать только при добавлении товара. В дальнейшем остаток меняется через операции «Приход», «Расход» и «Инвентаризация».\n\n"
               L"Tab / Shift+Tab — переход между полями\nEnter — сохранить\nEsc — отмена";
    } else if (dlg.kind == DK_RECEIVE) {
        text = L"Приход товара\n\n"
               L"Укажите количество, которое поступило на склад. Оно прибавится к текущему остатку. Комментарий необязателен: можно указать номер накладной или поставщика.\n\n"
               L"Enter — оприходовать\nEsc — отмена";
    } else if (dlg.kind == DK_ISSUE) {
        text = L"Расход товара\n\n"
               L"Укажите количество, которое списывается со склада. Оно не может превышать текущий остаток. Комментарий необязателен: можно указать получателя или объект.\n\n"
               L"Enter — списать\nEsc — отмена";
    } else if (dlg.kind == DK_INVENTORY) {
        text = L"Инвентаризация\n\n"
               L"Введите фактическое количество, найденное при пересчёте. Программа сравнит его с учётным остатком, покажет недостачу или излишек и запишет результат в журнал.\n\n"
               L"Enter — зафиксировать результат\nEsc — отмена";
    } else {
        text = L"Справка открывается клавишей F1 в любом разделе программы.";
    }
    MessageBoxW(dlg.hwnd, text, L"Справка", MB_OK | MB_ICONINFORMATION);
}

// Функция handleDialogKey обрабатывает нажатия клавиш в диалоге:
// Enter подтверждает ввод, Esc закрывает окно, F1 открывает подсказку.
// Возвращает true, если клавиша обработана и её не нужно передавать дальше.
bool handleDialogKey(FormDialog& dlg, WPARAM key) {
    if (dlg.kind == DK_HELP) {
        if (key == VK_RETURN || key == VK_ESCAPE || key == VK_SPACE) {
            DestroyWindow(dlg.hwnd);
        }
        return true;
    }
    if (key == VK_RETURN) {
        commitDialog(dlg);
        return true;
    }
    if (key == VK_ESCAPE) {
        DestroyWindow(dlg.hwnd);
        return true;
    }
    if (key == VK_F1) {
        showFormHelp(dlg);
        return true;
    }
    return false;
}

// Функция hitTestButton находит видимую доступную кнопку диалога под точкой (x, y).
// Возвращает номер кнопки или -1, если под курсором кнопки нет.
int hitTestButton(FormDialog& dlg, int x, int y) {
    for (int i = 0; i < dlg.buttonCount; ++i) {
        const UiButton& button = dlg.buttons[i];
        if (button.visible && button.enabled && contains(button.rect, static_cast<float>(x), static_cast<float>(y))) {
            return button.id;
        }
    }
    return -1;
}

// Функция onDialogButton обрабатывает нажатие кнопки диалога:
// «Отмена» закрывает окно, «ОК» подтверждает ввод.
void onDialogButton(FormDialog& dlg, int id) {
    if (id == kBtnCancel) {
        DestroyWindow(dlg.hwnd);
    } else if (id == kBtnOk) {
        commitDialog(dlg);
    }
}

// Оконная процедура диалога. Обрабатывает:
// WM_PAINT — рисование окна через двойную буферизацию (без мерцания),
// WM_MOUSEMOVE / WM_MOUSELEAVE — подсветку кнопки под курсором,
// WM_LBUTTONDOWN / WM_LBUTTONUP — нажатие кнопок,
// WM_COMMAND — изменение текста в полях ввода и пересчёт предпросмотра,
// WM_CLOSE — закрытие окна.
LRESULT CALLBACK dialogWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    FormDialog* dlg = reinterpret_cast<FormDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        dlg = static_cast<FormDialog*>(create->lpCreateParams);
        dlg->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(dlg));
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (dlg == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int width = rc.right - rc.left;
            int height = rc.bottom - rc.top;
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP bitmap = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBitmap = reinterpret_cast<HBITMAP>(SelectObject(memDC, bitmap));
            {
                Graphics g(memDC);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
                paintDialog(g, *dlg);
            }
            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBitmap);
            DeleteObject(bitmap);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, Theme::Text);
            SetBkColor(hdc, Theme::White);
            return reinterpret_cast<LRESULT>(dlg->whiteBrush);
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, Theme::Text);
            SetBkColor(hdc, Theme::InputDisabled);
            return reinterpret_cast<LRESULT>(dlg->disabledBrush);
        }
        case WM_COMMAND: {
            WORD code = HIWORD(wParam);
            if (code == EN_CHANGE) {
                if (!dlg->errorText.empty()) {
                    dlg->errorText.clear();
                }
                updateComputedText(*dlg);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (code == EN_SETFOCUS || code == EN_KILLFOCUS) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int hit = hitTestButton(*dlg, x, y);
            if (hit != dlg->hoverButton) {
                dlg->hoverButton = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (!dlg->trackingMouse) {
                TRACKMOUSEEVENT track;
                track.cbSize = sizeof(track);
                track.dwFlags = TME_LEAVE;
                track.hwndTrack = hwnd;
                track.dwHoverTime = 0;
                TrackMouseEvent(&track);
                dlg->trackingMouse = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE: {
            dlg->trackingMouse = false;
            if (dlg->hoverButton != -1) {
                dlg->hoverButton = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int hit = hitTestButton(*dlg, x, y);
            dlg->pressedButton = hit;
            if (hit != -1) {
                SetCapture(hwnd);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lParam);
            int y = GET_Y_LPARAM(lParam);
            int pressed = dlg->pressedButton;
            if (GetCapture() == hwnd) {
                ReleaseCapture();
            }
            dlg->pressedButton = -1;
            int hit = hitTestButton(*dlg, x, y);
            dlg->hoverButton = hit;
            InvalidateRect(hwnd, nullptr, FALSE);
            if (pressed != -1 && hit == pressed) {
                onDialogButton(*dlg, hit);
            }
            return 0;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// Функция runFormDialog открывает модальный диалог и ждёт его закрытия.
// Создаёт шрифт и кисти, вычисляет положение окна по центру родителя,
// отключает родительское окно на время диалога и запускает свой цикл сообщений.
// Возвращает 1, если пользователь подтвердил ввод, и 0, если отменил или закрыл окно.
int runFormDialog(FormDialog& dlg, int clientWidth, int clientHeight) {
    dlg.clientWidth = clientWidth;
    dlg.clientHeight = clientHeight;
    dlg.ok = false;
    dlg.editFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    dlg.whiteBrush = CreateSolidBrush(Theme::White);
    dlg.disabledBrush = CreateSolidBrush(Theme::InputDisabled);
    registerDialogClass(dlg.instance);

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    DWORD exStyle = WS_EX_DLGMODALFRAME;
    RECT windowRect = {0, 0, clientWidth, clientHeight};
    AdjustWindowRectEx(&windowRect, style, FALSE, exStyle);
    int windowWidth = windowRect.right - windowRect.left;
    int windowHeight = windowRect.bottom - windowRect.top;
    int x = 0;
    int y = 0;
    if (dlg.owner != nullptr && IsWindow(dlg.owner)) {
        RECT ownerRect;
        GetWindowRect(dlg.owner, &ownerRect);
        x = ownerRect.left + ((ownerRect.right - ownerRect.left) - windowWidth) / 2;
        y = ownerRect.top + ((ownerRect.bottom - ownerRect.top) - windowHeight) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - windowWidth) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - windowHeight) / 2;
    }

    std::wstring windowTitle = L"Складской учёт";
    if (dlg.kind == DK_ITEM) {
        windowTitle = dlg.editMode ? L"Редактирование товара" : L"Добавление товара";
    } else if (dlg.kind == DK_RECEIVE) {
        windowTitle = L"Приход товара";
    } else if (dlg.kind == DK_ISSUE) {
        windowTitle = L"Расход товара";
    } else if (dlg.kind == DK_INVENTORY) {
        windowTitle = L"Инвентаризация";
    } else if (dlg.kind == DK_HELP) {
        windowTitle = L"Справка";
    }

    HWND hwnd = CreateWindowExW(exStyle, kDialogClass, windowTitle.c_str(), style, x, y, windowWidth,
                                windowHeight, dlg.owner, nullptr, dlg.instance, &dlg);
    if (hwnd == nullptr) {
        DeleteObject(dlg.editFont);
        DeleteObject(dlg.whiteBrush);
        DeleteObject(dlg.disabledBrush);
        return 0;
    }
    dlg.hwnd = hwnd;
    createDialogChildren(dlg);

    EnableWindow(dlg.owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);
    if (dlg.editCount > 0) {
        SetFocus(dlg.edits[dlg.kind == DK_ITEM && dlg.editMode ? 1 : 0]);
    } else {
        SetFocus(hwnd);
    }

    MSG msg;
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (handleDialogKey(dlg, msg.wParam)) {
                continue;
            }
        }
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (dlg.owner != nullptr && IsWindow(dlg.owner)) {
        EnableWindow(dlg.owner, TRUE);
        SetForegroundWindow(dlg.owner);
    }
    DeleteObject(dlg.editFont);
    DeleteObject(dlg.whiteBrush);
    DeleteObject(dlg.disabledBrush);
    return dlg.ok ? 1 : 0;
}

// Функция paintSplash рисует заставку при запуске: фон с плавным переходом цветов,
// значок, название и подзаголовок, сведения об авторе, полосу загрузки
// и подсказку о клавишах.
void paintSplash(Graphics& g, HWND hwnd, const SplashState& state) {
    RECT rc;
    GetClientRect(hwnd, &rc);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;
    LinearGradientBrush background(PointF(0.0f, 0.0f), PointF(static_cast<float>(width), static_cast<float>(height)),
                                   Color(255, 17, 24, 39), Color(255, 30, 41, 59));
    g.FillRectangle(&background, 0, 0, width, height);

    SolidBrush blueGlow(Color(30, 96, 165, 250));
    g.FillEllipse(&blueGlow, 420.0f, -90.0f, 280.0f, 280.0f);
    SolidBrush tealGlow(Color(20, 20, 184, 166));
    g.FillEllipse(&tealGlow, -80.0f, 290.0f, 220.0f, 220.0f);

    fillRound(g, RectF(36.0f, 32.0f, 44.0f, 44.0f), 12.0f, color(Theme::Accent));
    drawIcon(g, ICON_BOX, RectF(47.0f, 43.0f, 22.0f, 22.0f), color(Theme::White), 2.1f);
    drawText(g, L"КУРСОВАЯ РАБОТА  ·  КНИТУ", RectF(92.0f, 32.0f, 360.0f, 18.0f), 11.0f,
             color(Theme::SidebarMuted), FontStyleBold);
    drawText(g, L"Основы программирования", RectF(92.0f, 52.0f, 360.0f, 18.0f), 12.5f,
             color(Theme::SidebarText));

    drawText(g, L"Складской учёт", RectF(36.0f, 100.0f, 528.0f, 48.0f), 38.0f, color(Theme::White),
             FontStyleBold);
    drawText(g, L"Инвентаризация склада", RectF(36.0f, 148.0f, 528.0f, 30.0f), 22.0f,
             color(RGB(147, 197, 253)));
    drawWrapped(g,
                L"Учёт поступления, расхода и пересчёта товаров. Контроль минимальных остатков, наглядные отчёты и журнал операций.",
                RectF(36.0f, 194.0f, 528.0f, 46.0f), 13.5f, color(Theme::SidebarText), 19.0f);

    Pen line(Color(70, 255, 255, 255), 1.0f);
    g.DrawLine(&line, 36.0f, 256.0f, 564.0f, 256.0f);

    drawText(g, L"Выполнил: Салахов Азамат Ленарович", RectF(36.0f, 272.0f, 528.0f, 22.0f), 14.0f,
             color(Theme::White));
    drawText(g, L"Группа 861-ТОП243  ·  Руководитель: Зеленко О. В.", RectF(36.0f, 298.0f, 528.0f, 20.0f),
             12.5f, color(Theme::SidebarMuted));

    ULONGLONG elapsed = GetTickCount64() - state.startTime;
    float progress = static_cast<float>(elapsed) / 4200.0f;
    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;
    fillRound(g, RectF(36.0f, 352.0f, 528.0f, 4.0f), 2.0f, Color(70, 255, 255, 255));
    if (progress > 0.01f) {
        fillRound(g, RectF(36.0f, 352.0f, 528.0f * progress, 4.0f), 2.0f, color(RGB(96, 165, 250)));
    }
    drawText(g, L"Нажмите любую клавишу, чтобы начать", RectF(36.0f, 368.0f, 360.0f, 18.0f), 11.5f,
             color(Theme::SidebarMuted));
    drawText(g, L"F1 — справка", RectF(400.0f, 368.0f, 164.0f, 18.0f), 11.5f,
             color(Theme::SidebarMuted), FontStyleRegular, StringAlignmentFar);

    strokeRound(g, RectF(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f),
                20.0f, Color(60, 255, 255, 255), 1.2f);
}

// Оконная процедура заставки. По таймеру перерисовывает полосу загрузки
// и закрывает заставку через 4,2 секунды; закрывается также по любой клавише
// или щелчку мыши. Нажатие F1 запоминается для открытия справки.
LRESULT CALLBACK splashWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    SplashState* state = reinterpret_cast<SplashState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        state = static_cast<SplashState*>(create->lpCreateParams);
        state->startTime = GetTickCount64();
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    if (state == nullptr) {
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
    switch (message) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            int width = rc.right - rc.left;
            int height = rc.bottom - rc.top;
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP bitmap = CreateCompatibleBitmap(hdc, width, height);
            HBITMAP oldBitmap = reinterpret_cast<HBITMAP>(SelectObject(memDC, bitmap));
            {
                Graphics g(memDC);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
                paintSplash(g, hwnd, *state);
            }
            BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
            SelectObject(memDC, oldBitmap);
            DeleteObject(bitmap);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER: {
            ULONGLONG elapsed = GetTickCount64() - state->startTime;
            if (elapsed >= 4200) {
                DestroyWindow(hwnd);
            } else {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wParam == VK_F1) {
                state->f1Pressed = true;
            }
            DestroyWindow(hwnd);
            return 0;
        case WM_LBUTTONUP:
            DestroyWindow(hwnd);
            return 0;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_NCDESTROY:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            break;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// Функция registerSplashClass регистрирует класс окна заставки.
void registerSplashClass(HINSTANCE instance) {
    WNDCLASSEXW wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = splashWindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(kAppIconResource));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kSplashClass;
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);
}

// Функция showQuantityDialogInternal — общая реализация окон прихода, расхода
// и инвентаризации: заполняет структуру диалога данными товара, открывает окно
// и при подтверждении возвращает введённые количество и комментарий.
bool showQuantityDialogInternal(HINSTANCE instance, HWND owner, const Item& item, DialogKind kind,
                                int& quantity, std::string& note) {
    FormDialog dlg{};
    dlg.owner = owner;
    dlg.instance = instance;
    dlg.kind = kind;
    dlg.editMode = false;
    dlg.warehouse = nullptr;
    dlg.initial = item;
    dlg.accountingQty = item.quantity;
    dlg.quantity = 0;
    dlg.helpPage = 0;
    dlg.previewColor = Theme::Muted;
    dlg.unitText = widen(item.unit);
    if (runFormDialog(dlg, kQtyW, kQtyH) == 1) {
        quantity = dlg.quantity;
        note = dlg.note;
        return true;
    }
    return false;
}

}  // namespace

// Функция showSplashScreen показывает заставку по центру экрана со скруглёнными углами
// и ждёт её закрытия. Возвращает true, если пользователь нажал F1.
bool showSplashScreen(HINSTANCE instance) {
    registerSplashClass(instance);
    SplashState state;
    state.f1Pressed = false;
    state.startTime = GetTickCount64();
    int x = (GetSystemMetrics(SM_CXSCREEN) - kSplashW) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - kSplashH) / 2 - 24;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST, kSplashClass, L"Складской учёт", WS_POPUP, x, y, kSplashW,
                                kSplashH, nullptr, nullptr, instance, &state);
    if (hwnd == nullptr) {
        return false;
    }
    HRGN region = CreateRoundRectRgn(0, 0, kSplashW + 1, kSplashH + 1, 24, 24);
    SetWindowRgn(hwnd, region, TRUE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    SetTimer(hwnd, 1, 30, nullptr);

    MSG msg;
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return state.f1Pressed;
}

// Функция showItemDialog открывает окно добавления или редактирования товара.
// При подтверждении записывает собранную карточку в result и возвращает true.
bool showItemDialog(HINSTANCE instance, HWND owner, Warehouse& warehouse, bool editMode,
                    const Item& initial, Item& result) {
    FormDialog dlg{};
    dlg.owner = owner;
    dlg.instance = instance;
    dlg.kind = DK_ITEM;
    dlg.editMode = editMode;
    dlg.warehouse = &warehouse;
    dlg.initial = initial;
    dlg.accountingQty = initial.quantity;
    dlg.helpPage = 0;
    dlg.previewColor = Theme::Muted;
    dlg.unitText = widen(initial.unit);
    if (runFormDialog(dlg, kItemW, kItemH) == 1) {
        result = dlg.resultItem;
        return true;
    }
    return false;
}

// Функция showQuantityDialog открывает окно прихода или расхода товара
// в зависимости от isIssue и возвращает введённые количество и комментарий.
bool showQuantityDialog(HINSTANCE instance, HWND owner, const Item& item, bool isIssue, int& quantity,
                        std::string& note) {
    return showQuantityDialogInternal(instance, owner, item, isIssue ? DK_ISSUE : DK_RECEIVE, quantity, note);
}

// Функция showInventoryDialog открывает окно инвентаризации товара
// и возвращает введённый фактический остаток и комментарий.
bool showInventoryDialog(HINSTANCE instance, HWND owner, const Item& item, int& actualQuantity,
                         std::string& note) {
    return showQuantityDialogInternal(instance, owner, item, DK_INVENTORY, actualQuantity, note);
}

// Функция showHelpDialog открывает окно справки на указанной странице.
void showHelpDialog(HINSTANCE instance, HWND owner, int page) {
    FormDialog dlg{};
    dlg.owner = owner;
    dlg.instance = instance;
    dlg.kind = DK_HELP;
    dlg.editMode = false;
    dlg.warehouse = nullptr;
    dlg.helpPage = page;
    dlg.previewColor = Theme::Muted;
    runFormDialog(dlg, kHelpW, kHelpH);
}
