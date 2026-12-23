#ifndef UI_THEME_H
#define UI_THEME_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

// Пространство Theme хранит палитру интерфейса: все цвета в одном месте,
// чтобы оформление было единым на всех экранах.
namespace Theme {

// Основные цвета: светлый фон, тёмная боковая панель, белые карточки, синий акцент.
const COLORREF Bg = RGB(244, 246, 251);
const COLORREF Sidebar = RGB(17, 24, 39);
const COLORREF SidebarHover = RGB(30, 41, 59);
const COLORREF SidebarActive = RGB(37, 99, 235);
const COLORREF SidebarText = RGB(203, 213, 225);
const COLORREF SidebarMuted = RGB(148, 163, 184);

// Акцентный цвет кнопок и ссылок и его состояния (наведение, нажатие).
const COLORREF Accent = RGB(37, 99, 235);
const COLORREF AccentHover = RGB(29, 78, 216);
const COLORREF AccentPressed = RGB(30, 64, 175);
const COLORREF Card = RGB(255, 255, 255);
const COLORREF Border = RGB(226, 232, 240);
const COLORREF BorderStrong = RGB(203, 213, 225);

// Цвета текста: основной, дополнительный и приглушённый.
const COLORREF Text = RGB(15, 23, 42);
const COLORREF TextSoft = RGB(51, 65, 85);
const COLORREF Muted = RGB(100, 116, 139);
const COLORREF LightMuted = RGB(148, 163, 184);
const COLORREF White = RGB(255, 255, 255);

// Зелёные оттенки: «в норме», успешные операции.
const COLORREF Green = RGB(16, 185, 129);
const COLORREF GreenDark = RGB(5, 150, 105);
const COLORREF GreenSoft = RGB(236, 253, 245);
const COLORREF GreenBorder = RGB(167, 243, 208);

// Жёлто-оранжевые оттенки: предупреждения и низкий остаток.
const COLORREF Amber = RGB(245, 158, 11);
const COLORREF AmberDark = RGB(180, 83, 9);
const COLORREF AmberSoft = RGB(255, 251, 235);
const COLORREF AmberFill = RGB(255, 247, 237);
const COLORREF AmberBorder = RGB(253, 230, 138);
const COLORREF AmberButtonBorder = RGB(254, 215, 170);
const COLORREF AmberButtonText = RGB(194, 65, 12);

// Красные оттенки: дефицит, ошибки, удаление.
const COLORREF Red = RGB(239, 68, 68);
const COLORREF RedDark = RGB(185, 28, 28);
const COLORREF RedSoft = RGB(254, 242, 242);
const COLORREF RedBorder = RGB(254, 202, 202);

// Голубые оттенки: выделенная строка таблицы и информационные кнопки.
const COLORREF BlueSoft = RGB(239, 246, 255);
const COLORREF BlueBorder = RGB(191, 219, 254);
const COLORREF BlueHover = RGB(219, 234, 254);

// Дополнительные цвета для диаграмм и значков.
const COLORREF Violet = RGB(124, 58, 237);
const COLORREF Teal = RGB(13, 148, 136);
const COLORREF Rose = RGB(225, 29, 72);
const COLORREF Indigo = RGB(79, 70, 229);

// Цвета строк таблиц и заголовков.
const COLORREF RowHover = RGB(248, 250, 252);
const COLORREF RowSelected = RGB(239, 246, 255);
const COLORREF TableHeader = RGB(248, 250, 252);
const COLORREF InputDisabled = RGB(241, 245, 249);

}  // namespace Theme

// Перечисление IconId задаёт номера контурных значков интерфейса.
// Сами значки рисуются функцией Ui::drawIcon.
enum IconId {
    ICON_NONE = 0,
    ICON_DASHBOARD,     // значок главной страницы
    ICON_BOX,           // коробка — номенклатура
    ICON_LIST,          // список — журнал операций
    ICON_REPORT,        // лист — отчёты
    ICON_PLUS,          // плюс — добавить
    ICON_SEARCH,        // лупа — поиск
    ICON_HELP,          // знак вопроса — справка
    ICON_DOWNLOAD,      // стрелка вниз — импорт
    ICON_UPLOAD,        // стрелка вверх — экспорт
    ICON_CLIPBOARD,     // планшет — инвентаризация
    ICON_PRINT,         // принтер — печать
    ICON_FOLDER,        // папка — открыть папку
    ICON_REFRESH,       // стрелка по кругу — обновить
    ICON_TRASH,         // корзина — удалить
    ICON_EDIT,          // карандаш — изменить
    ICON_CHECK,         // галочка — готово
    ICON_WARNING,       // треугольник — предупреждение
    ICON_CHEVRON_DOWN,  // стрелка вниз — раскрывающийся список
    ICON_CLOSE,         // крестик — закрыть
    ICON_INFO           // буква i — информация
};

// Перечисление ButtonStyle задаёт стиль оформления кнопки.
enum ButtonStyle {
    BTN_PRIMARY = 0,    // синяя основная кнопка
    BTN_SECONDARY,      // белая кнопка с рамкой
    BTN_SOFT_BLUE,      // бледно-голубая
    BTN_SOFT_GREEN,     // бледно-зелёная
    BTN_SOFT_AMBER,     // бледно-жёлтая
    BTN_SOFT_RED,       // бледно-красная
    BTN_GHOST,          // без фона, только текст
    BTN_DANGER          // красная кнопка для опасных действий
};

// Структура UiButton описывает одну кнопку на экране:
// номер (идентификатор), положение, подпись, стиль, значок и состояние.
struct UiButton {
    int id;                  // идентификатор кнопки для обработки нажатия
    Gdiplus::RectF rect;     // прямоугольник кнопки в координатах окна
    std::wstring text;       // подпись на кнопке
    ButtonStyle style;       // стиль оформления
    int icon;                // значок из перечисления IconId или ICON_NONE
    bool enabled;            // доступна ли кнопка для нажатия
    bool visible;            // показывается ли кнопка на текущем экране
};

#endif
