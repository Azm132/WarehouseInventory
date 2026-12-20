#ifndef UI_THEME_H
#define UI_THEME_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

namespace Theme {

// Light, calm palette: deep navy sidebar, white cards, blue accent.
const COLORREF Bg = RGB(244, 246, 251);
const COLORREF Sidebar = RGB(17, 24, 39);
const COLORREF SidebarHover = RGB(30, 41, 59);
const COLORREF SidebarActive = RGB(37, 99, 235);
const COLORREF SidebarText = RGB(203, 213, 225);
const COLORREF SidebarMuted = RGB(148, 163, 184);

const COLORREF Accent = RGB(37, 99, 235);
const COLORREF AccentHover = RGB(29, 78, 216);
const COLORREF AccentPressed = RGB(30, 64, 175);
const COLORREF Card = RGB(255, 255, 255);
const COLORREF Border = RGB(226, 232, 240);
const COLORREF BorderStrong = RGB(203, 213, 225);

const COLORREF Text = RGB(15, 23, 42);
const COLORREF TextSoft = RGB(51, 65, 85);
const COLORREF Muted = RGB(100, 116, 139);
const COLORREF LightMuted = RGB(148, 163, 184);
const COLORREF White = RGB(255, 255, 255);

const COLORREF Green = RGB(16, 185, 129);
const COLORREF GreenDark = RGB(5, 150, 105);
const COLORREF GreenSoft = RGB(236, 253, 245);
const COLORREF GreenBorder = RGB(167, 243, 208);

const COLORREF Amber = RGB(245, 158, 11);
const COLORREF AmberDark = RGB(180, 83, 9);
const COLORREF AmberSoft = RGB(255, 251, 235);
const COLORREF AmberFill = RGB(255, 247, 237);
const COLORREF AmberBorder = RGB(253, 230, 138);
const COLORREF AmberButtonBorder = RGB(254, 215, 170);
const COLORREF AmberButtonText = RGB(194, 65, 12);

const COLORREF Red = RGB(239, 68, 68);
const COLORREF RedDark = RGB(185, 28, 28);
const COLORREF RedSoft = RGB(254, 242, 242);
const COLORREF RedBorder = RGB(254, 202, 202);

const COLORREF BlueSoft = RGB(239, 246, 255);
const COLORREF BlueBorder = RGB(191, 219, 254);
const COLORREF BlueHover = RGB(219, 234, 254);

const COLORREF Violet = RGB(124, 58, 237);
const COLORREF Teal = RGB(13, 148, 136);
const COLORREF Rose = RGB(225, 29, 72);
const COLORREF Indigo = RGB(79, 70, 229);

const COLORREF RowHover = RGB(248, 250, 252);
const COLORREF RowSelected = RGB(239, 246, 255);
const COLORREF TableHeader = RGB(248, 250, 252);
const COLORREF InputDisabled = RGB(241, 245, 249);

}  // namespace Theme

enum IconId {
    ICON_NONE = 0,
    ICON_DASHBOARD,
    ICON_BOX,
    ICON_LIST,
    ICON_REPORT,
    ICON_PLUS,
    ICON_SEARCH,
    ICON_HELP,
    ICON_DOWNLOAD,
    ICON_UPLOAD,
    ICON_CLIPBOARD,
    ICON_PRINT,
    ICON_FOLDER,
    ICON_REFRESH,
    ICON_TRASH,
    ICON_EDIT,
    ICON_CHECK,
    ICON_WARNING,
    ICON_CHEVRON_DOWN,
    ICON_CLOSE,
    ICON_INFO
};

enum ButtonStyle {
    BTN_PRIMARY = 0,
    BTN_SECONDARY,
    BTN_SOFT_BLUE,
    BTN_SOFT_GREEN,
    BTN_SOFT_AMBER,
    BTN_SOFT_RED,
    BTN_GHOST,
    BTN_DANGER
};

struct UiButton {
    int id;
    Gdiplus::RectF rect;
    std::wstring text;
    ButtonStyle style;
    int icon;
    bool enabled;
    bool visible;
};

#endif
