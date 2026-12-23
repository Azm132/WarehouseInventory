#include "UiDraw.h"

#include "Utils.h"

#include <algorithm>
#include <cmath>

using namespace Gdiplus;

namespace Ui {

namespace {

// Функция addRoundRect — строит контур прямоугольника со скруглёнными углами
// из четырёх дуг. Радиус ограничивается половиной меньшей стороны,
// чтобы углы не накладывались друг на друга.
void addRoundRect(GraphicsPath& path, const RectF& r, float radius) {
    float limit = std::min(r.Width, r.Height) / 2.0f;
    float rad = std::max(0.0f, std::min(radius, limit));
    if (rad <= 0.01f) {
        path.AddRectangle(r);
        return;
    }
    float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270.0f, 90.0f);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

// Функция drawCenteredGlyph — рисует один текстовый символ (например, «?»)
// по центру заданной области. Используется для значка справки.
void drawCenteredGlyph(Graphics& g, const wchar_t* glyph, const RectF& rect, float size,
                       const Color& c, INT style) {
    FontFamily family(L"Segoe UI");
    Font font(&family, size, style, UnitPixel);
    StringFormat format;
    format.SetAlignment(StringAlignmentCenter);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    SolidBrush brush(c);
    g.DrawString(glyph, 1, &font, rect, &format, &brush);
}

}  // namespace

// Функция widen — преобразует строку std::string (UTF-8) в std::wstring (UTF-16).
// Нужна для передачи русского текста в функции Win32 и GDI+.
std::wstring widen(const std::string& text) {
    if (text.empty()) {
        return L"";
    }
    int count = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    if (count <= 0) {
        return L"";
    }
    std::wstring result(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &result[0], count);
    return result;
}

// Функция narrow — преобразует строку std::wstring (UTF-16) обратно в std::string (UTF-8).
// Используется при чтении текста из полей ввода Windows.
std::string narrow(const std::wstring& text) {
    if (text.empty()) {
        return "";
    }
    int count = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()),
                                    nullptr, 0, nullptr, nullptr);
    if (count <= 0) {
        return "";
    }
    std::string result(static_cast<std::size_t>(count), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &result[0], count,
                        nullptr, nullptr);
    return result;
}

// Функция lowerWide — переводит широкую строку в нижний регистр средствами Windows.
// Применяется для поиска без учёта регистра, в том числе для русских букв.
std::wstring lowerWide(std::wstring text) {
    if (!text.empty()) {
        CharLowerBuffW(&text[0], static_cast<DWORD>(text.size()));
    }
    return text;
}

// Функция intText — форматирует целое число с пробелами между разрядами
// и сразу переводит результат в широкую строку для вывода на экран.
std::wstring intText(int value) {
    return widen(formatInt(value));
}

// Функция moneyText — форматирует сумму в рублях и переводит её
// в широкую строку для вывода на экран.
std::wstring moneyText(double value) {
    return widen(formatMoney(value));
}

// Функция color — превращает цвет Windows (COLORREF) в цвет GDI+ с заданной прозрачностью.
// Нужна, чтобы задавать цвета в коде в привычном виде RGB(r, g, b).
Color color(COLORREF rgb, BYTE alpha) {
    return Color(alpha, GetRValue(rgb), GetGValue(rgb), GetBValue(rgb));
}

// Функция fillRound — заливает прямоугольник со скруглёнными углами заданным цветом.
void fillRound(Graphics& g, const RectF& rect, float radius, const Color& c) {
    GraphicsPath path;
    addRoundRect(path, rect, radius);
    SolidBrush brush(c);
    g.FillPath(&brush, &path);
}

// Функция strokeRound — рисует рамку прямоугольника со скруглёнными углами
// заданным цветом и толщиной линии.
void strokeRound(Graphics& g, const RectF& rect, float radius, const Color& c, float width) {
    GraphicsPath path;
    addRoundRect(path, rect, radius);
    Pen pen(c, width);
    g.DrawPath(&pen, &path);
}

// Функция drawCardShadow — рисует лёгкую тень под карточкой двумя полупрозрачными
// прямоугольниками со скруглёнными углами. Придаёт карточкам объём.
void drawCardShadow(Graphics& g, const RectF& rect, float radius) {
    fillRound(g, RectF(rect.X, rect.Y + 4.0f, rect.Width, rect.Height), radius, color(RGB(15, 23, 42), 10));
    fillRound(g, RectF(rect.X + 2.0f, rect.Y + 2.0f, rect.Width - 4.0f, rect.Height), radius,
              color(RGB(15, 23, 42), 8));
}

// Функция drawText — выводит одну строку текста в заданной области шрифтом Segoe UI.
// Можно задать размер, цвет, начертание, выравнивание и обрезку длинного текста
// многоточием (параметр trim).
void drawText(Graphics& g, const std::wstring& text, const RectF& rect, float size, const Color& c,
              INT style, StringAlignment align, StringAlignment lineAlign, bool trim) {
    if (text.empty()) {
        return;
    }
    FontFamily family(L"Segoe UI");
    Font font(&family, size, style, UnitPixel);
    StringFormat format;
    format.SetAlignment(align);
    format.SetLineAlignment(lineAlign);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    if (trim) {
        format.SetTrimming(StringTrimmingEllipsisCharacter);
    }
    SolidBrush brush(c);
    g.DrawString(text.c_str(), static_cast<INT>(text.size()), &font, rect, &format, &brush);
}

// Функция drawWrapped — выводит текст с переносом по словам в заданную область.
// Для каждой строки двоичным поиском подбирается наибольшая часть текста,
// которая помещается по ширине, затем перенос делается по ближайшему пробелу.
// Используется для описаний и пояснений в интерфейсе.
void drawWrapped(Graphics& g, const std::wstring& text, const RectF& rect, float size, const Color& c,
                 float lineHeight, INT style, StringAlignment align) {
    if (text.empty()) {
        return;
    }
    FontFamily family(L"Segoe UI");
    Font font(&family, size, style, UnitPixel);
    StringFormat format;
    format.SetAlignment(align);
    format.SetLineAlignment(StringAlignmentNear);
    format.SetTrimming(StringTrimmingEllipsisWord);
    SolidBrush brush(c);

    std::wstring rest = text;
    float y = rect.Y;
    while (!rest.empty() && y < rect.Y + rect.Height) {
        // Двоичным поиском ищем самую длинную часть строки, которая помещается по ширине.
        std::size_t cut = rest.size();
        RectF measured;
        g.MeasureString(rest.c_str(), static_cast<INT>(rest.size()), &font, PointF(0.0f, 0.0f), &format, &measured);
        if (measured.Width > rect.Width) {
            std::size_t low = 1;
            std::size_t high = rest.size();
            std::size_t best = 1;
            while (low <= high) {
                std::size_t mid = (low + high) / 2;
                RectF part;
                g.MeasureString(rest.c_str(), static_cast<INT>(mid), &font, PointF(0.0f, 0.0f), &format, &part);
                if (part.Width <= rect.Width) {
                    best = mid;
                    low = mid + 1;
                } else {
                    if (mid == 0) {
                        break;
                    }
                    high = mid - 1;
                }
            }
            cut = best;
            bool inWord = cut < rest.size() && rest[cut] != L' ' && rest[cut] != L'\n';
            if (inWord) {
                std::size_t space = rest.rfind(L' ', cut);
                if (space != std::wstring::npos && space > 0) {
                    cut = space;
                }
            }
        }
        std::wstring lineText = rest.substr(0, cut);
        while (!lineText.empty() && lineText.back() == L' ') {
            lineText.pop_back();
        }
        drawText(g, lineText, RectF(rect.X, y, rect.Width, lineHeight), size, c, style, align,
                 StringAlignmentCenter, false);
        rest = rest.substr(cut);
        while (!rest.empty() && (rest.front() == L' ' || rest.front() == L'\n' || rest.front() == L'\r')) {
            rest.erase(rest.begin());
        }
        y += lineHeight;
    }
}

// Функция drawIcon — рисует один из значков интерфейса (контурные иконки)
// линиями и фигурами GDI+. Значок задаётся номером из перечисления IconId,
// координаты пересчитываются из сетки 24×24 в размер области.
void drawIcon(Graphics& g, int icon, const RectF& r, const Color& c, float stroke) {
    if (icon == ICON_NONE || r.Width <= 0.0f) {
        return;
    }
    const float x = r.X;
    const float y = r.Y;
    const float w = r.Width;
    const float h = r.Height;
    const float sw = stroke * (w / 24.0f);
    auto px = [&](float value) { return x + value * w / 24.0f; };
    auto py = [&](float value) { return y + value * h / 24.0f; };

    Pen pen(c, sw);
    pen.SetLineJoin(LineJoinRound);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    SolidBrush brush(c);

    switch (icon) {
        case ICON_DASHBOARD: {
            float s = 2.2f * w / 24.0f;
            strokeRound(g, RectF(px(3), py(3), px(10.5f) - px(3), py(10.5f) - py(3)), s, c, sw);
            strokeRound(g, RectF(px(13.5f), py(3), px(21) - px(13.5f), py(10.5f) - py(3)), s, c, sw);
            strokeRound(g, RectF(px(3), py(13.5f), px(10.5f) - px(3), py(21) - py(13.5f)), s, c, sw);
            strokeRound(g, RectF(px(13.5f), py(13.5f), px(21) - px(13.5f), py(21) - py(13.5f)), s, c, sw);
            break;
        }
        case ICON_BOX: {
            PointF pts[] = {{px(12), py(2.5f)}, {px(21), py(7)}, {px(21), py(17)}, {px(12), py(21.5f)},
                            {px(3), py(17)}, {px(3), py(7)}};
            g.DrawPolygon(&pen, pts, 6);
            g.DrawLine(&pen, px(3), py(7), px(12), py(11.5f));
            g.DrawLine(&pen, px(21), py(7), px(12), py(11.5f));
            g.DrawLine(&pen, px(12), py(11.5f), px(12), py(21.5f));
            break;
        }
        case ICON_LIST: {
            for (int i = 0; i < 3; ++i) {
                float yy = 6.0f + i * 6.0f;
                g.FillEllipse(&brush, px(3), py(yy - 1.0f), 2.2f * w / 24.0f, 2.2f * h / 24.0f);
                g.DrawLine(&pen, px(8), py(yy), px(21), py(yy));
            }
            break;
        }
        case ICON_REPORT: {
            PointF page[] = {{px(6), py(2.5f)}, {px(14.5f), py(2.5f)}, {px(20), py(8)},
                             {px(20), py(21.5f)}, {px(6), py(21.5f)}};
            g.DrawPolygon(&pen, page, 5);
            PointF fold[] = {{px(14.5f), py(2.5f)}, {px(14.5f), py(8)}, {px(20), py(8)}};
            g.DrawLines(&pen, fold, 3);
            g.DrawLine(&pen, px(9.5f), py(16.5f), px(9.5f), py(12.5f));
            g.DrawLine(&pen, px(13), py(16.5f), px(13), py(10.5f));
            g.DrawLine(&pen, px(16.5f), py(16.5f), px(16.5f), py(14));
            break;
        }
        case ICON_PLUS: {
            g.DrawLine(&pen, px(12), py(5), px(12), py(19));
            g.DrawLine(&pen, px(5), py(12), px(19), py(12));
            break;
        }
        case ICON_SEARCH: {
            g.DrawEllipse(&pen, px(3.5f), py(3.5f), px(15.5f) - px(3.5f), py(15.5f) - py(3.5f));
            g.DrawLine(&pen, px(14.2f), py(14.2f), px(20.5f), py(20.5f));
            break;
        }
        case ICON_HELP: {
            g.DrawEllipse(&pen, px(2.5f), py(2.5f), px(21.5f) - px(2.5f), py(21.5f) - py(2.5f));
            drawCenteredGlyph(g, L"?", RectF(px(2.5f), py(2.0f), w * 19.0f / 24.0f, h * 19.5f / 24.0f),
                              h * 0.62f, c, FontStyleBold);
            break;
        }
        case ICON_DOWNLOAD: {
            g.DrawLine(&pen, px(12), py(3.5f), px(12), py(16));
            PointF head[] = {{px(7), py(11)}, {px(12), py(16)}, {px(17), py(11)}};
            g.DrawLines(&pen, head, 3);
            PointF tray[] = {{px(4), py(16.5f)}, {px(4), py(20.5f)}, {px(20), py(20.5f)}, {px(20), py(16.5f)}};
            g.DrawLines(&pen, tray, 4);
            break;
        }
        case ICON_UPLOAD: {
            g.DrawLine(&pen, px(12), py(16), px(12), py(3.5f));
            PointF head[] = {{px(7), py(8.5f)}, {px(12), py(3.5f)}, {px(17), py(8.5f)}};
            g.DrawLines(&pen, head, 3);
            PointF tray[] = {{px(4), py(16.5f)}, {px(4), py(20.5f)}, {px(20), py(20.5f)}, {px(20), py(16.5f)}};
            g.DrawLines(&pen, tray, 4);
            break;
        }
        case ICON_CLIPBOARD: {
            strokeRound(g, RectF(px(4.5f), py(4.5f), w * 15.0f / 24.0f, h * 16.5f / 24.0f), 2.0f, c, sw);
            strokeRound(g, RectF(px(8.5f), py(2.5f), w * 7.0f / 24.0f, h * 4.0f / 24.0f), 1.2f, c, sw);
            PointF check[] = {{px(8.5f), py(13.5f)}, {px(11), py(16)}, {px(16), py(10.5f)}};
            g.DrawLines(&pen, check, 3);
            break;
        }
        case ICON_PRINT: {
            strokeRound(g, RectF(px(6.5f), py(9), w * 11.0f / 24.0f, h * 8.0f / 24.0f), 1.4f, c, sw);
            g.DrawRectangle(&pen, px(8), py(3), w * 8.0f / 24.0f, h * 6.0f / 24.0f);
            g.DrawRectangle(&pen, px(8), py(15), w * 8.0f / 24.0f, h * 6.0f / 24.0f);
            g.FillEllipse(&brush, px(16.2f), py(11.2f), 1.5f * w / 24.0f, 1.5f * h / 24.0f);
            break;
        }
        case ICON_FOLDER: {
            PointF pts[] = {{px(3), py(6.5f)}, {px(9), py(6.5f)}, {px(11), py(9)}, {px(21), py(9)},
                            {px(21), py(19.5f)}, {px(3), py(19.5f)}};
            g.DrawPolygon(&pen, pts, 6);
            break;
        }
        case ICON_REFRESH: {
            g.DrawArc(&pen, px(4), py(4), w * 16.0f / 24.0f, h * 16.0f / 24.0f, -45.0f, 290.0f);
            PointF head[] = {{px(13.5f), py(3.2f)}, {px(18.2f), py(5.2f)}, {px(16.8f), py(10.0f)}};
            g.DrawLines(&pen, head, 3);
            break;
        }
        case ICON_TRASH: {
            g.DrawLine(&pen, px(4), py(6.5f), px(20), py(6.5f));
            PointF body[] = {{px(6.5f), py(6.5f)}, {px(7.5f), py(20.5f)}, {px(16.5f), py(20.5f)},
                             {px(17.5f), py(6.5f)}};
            g.DrawLines(&pen, body, 4);
            PointF lid[] = {{px(9), py(6.5f)}, {px(9), py(3.5f)}, {px(15), py(3.5f)}, {px(15), py(6.5f)}};
            g.DrawLines(&pen, lid, 4);
            g.DrawLine(&pen, px(10.2f), py(10.5f), px(10.6f), py(17));
            g.DrawLine(&pen, px(13.8f), py(10.5f), px(13.4f), py(17));
            break;
        }
        case ICON_EDIT: {
            PointF pts[] = {{px(4), py(20)}, {px(5.2f), py(15)}, {px(16), py(4.2f)}, {px(19.8f), py(8)},
                            {px(9), py(18.8f)}};
            g.DrawPolygon(&pen, pts, 5);
            g.DrawLine(&pen, px(13.8f), py(6.4f), px(17.6f), py(10.2f));
            break;
        }
        case ICON_CHECK: {
            PointF pts[] = {{px(4), py(12.5f)}, {px(10), py(18.5f)}, {px(20), py(5.5f)}};
            g.DrawLines(&pen, pts, 3);
            break;
        }
        case ICON_WARNING: {
            PointF pts[] = {{px(12), py(3)}, {px(22), py(20.5f)}, {px(2), py(20.5f)}};
            g.DrawPolygon(&pen, pts, 3);
            g.DrawLine(&pen, px(12), py(9), px(12), py(14.5f));
            g.FillEllipse(&brush, px(11.1f), py(16.5f), 1.8f * w / 24.0f, 1.8f * h / 24.0f);
            break;
        }
        case ICON_CHEVRON_DOWN: {
            PointF pts[] = {{px(6), py(9)}, {px(12), py(15)}, {px(18), py(9)}};
            g.DrawLines(&pen, pts, 3);
            break;
        }
        case ICON_CLOSE: {
            g.DrawLine(&pen, px(6), py(6), px(18), py(18));
            g.DrawLine(&pen, px(18), py(6), px(6), py(18));
            break;
        }
        case ICON_INFO: {
            g.DrawEllipse(&pen, px(2.5f), py(2.5f), px(21.5f) - px(2.5f), py(21.5f) - py(2.5f));
            g.FillEllipse(&brush, px(11.1f), py(6.5f), 1.8f * w / 24.0f, 1.8f * h / 24.0f);
            g.DrawLine(&pen, px(12), py(10.5f), px(12), py(17));
            break;
        }
        default:
            break;
    }
}

// Функция drawButton — рисует кнопку интерфейса: фон, рамку, значок и текст.
// Внешний вид зависит от стиля кнопки (основная, вторичная, цветные, опасная),
// от состояния (обычная, под курсором, нажатая, недоступная).
// Содержимое кнопки (значок и текст) центрируется по ширине.
void drawButton(Graphics& g, const UiButton& button, bool hovered, bool pressed) {
    if (!button.visible || button.rect.Width <= 0.0f || button.rect.Height <= 0.0f) {
        return;
    }
    const RectF& r = button.rect;
    const float radius = 10.0f;
    Color fill = color(Theme::Card);
    Color border = color(Theme::Border);
    Color textColor = color(Theme::Text);

    if (!button.enabled) {
        fill = color(Theme::InputDisabled);
        border = color(Theme::Border);
        textColor = color(Theme::LightMuted);
    } else {
        switch (button.style) {
            case BTN_PRIMARY:
                fill = color(pressed ? Theme::AccentPressed : (hovered ? Theme::AccentHover : Theme::Accent));
                border = fill;
                textColor = color(Theme::White);
                break;
            case BTN_SECONDARY:
                fill = color(pressed ? Theme::Border : (hovered ? Theme::RowHover : Theme::Card));
                border = color(hovered ? Theme::BorderStrong : Theme::Border);
                textColor = color(Theme::Text);
                break;
            case BTN_SOFT_BLUE:
                fill = color(pressed ? Theme::BlueBorder : (hovered ? Theme::BlueHover : Theme::BlueSoft));
                border = color(Theme::BlueBorder);
                textColor = color(Theme::Accent);
                break;
            case BTN_SOFT_GREEN:
                fill = color(pressed ? Theme::GreenBorder : (hovered ? RGB(209, 250, 229) : Theme::GreenSoft));
                border = color(Theme::GreenBorder);
                textColor = color(Theme::GreenDark);
                break;
            case BTN_SOFT_AMBER:
                fill = color(pressed ? Theme::AmberButtonBorder : (hovered ? RGB(255, 237, 213) : Theme::AmberFill));
                border = color(Theme::AmberButtonBorder);
                textColor = color(Theme::AmberButtonText);
                break;
            case BTN_SOFT_RED:
                fill = color(pressed ? Theme::RedBorder : (hovered ? RGB(254, 226, 226) : Theme::RedSoft));
                border = color(Theme::RedBorder);
                textColor = color(Theme::RedDark);
                break;
            case BTN_GHOST:
                fill = color(Theme::Card, 0);
                border = color(Theme::Card, 0);
                textColor = color(Theme::Muted);
                if (pressed) {
                    fill = color(Theme::Border);
                } else if (hovered) {
                    fill = color(Theme::InputDisabled);
                }
                break;
            case BTN_DANGER:
                fill = color(pressed ? RGB(185, 28, 28) : (hovered ? RGB(220, 38, 38) : Theme::Red));
                border = fill;
                textColor = color(Theme::White);
                break;
            default:
                break;
        }
    }

    if (fill.GetA() > 0) {
        fillRound(g, r, radius, fill);
    }
    if (border.GetA() > 0) {
        strokeRound(g, RectF(r.X + 0.5f, r.Y + 0.5f, r.Width - 1.0f, r.Height - 1.0f), radius, border, 1.0f);
    }

    const float fontSize = 13.5f;
    const float iconSize = 16.0f;
    const float gap = 7.0f;

    FontFamily family(L"Segoe UI");
    Font measureFont(&family, fontSize, FontStyleRegular, UnitPixel);
    StringFormat measureFormat;
    measureFormat.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF measured(0.0f, 0.0f, 0.0f, 0.0f);
    if (!button.text.empty()) {
        g.MeasureString(button.text.c_str(), static_cast<INT>(button.text.size()), &measureFont,
                        PointF(0.0f, 0.0f), &measureFormat, &measured);
    }
    float textWidth = button.text.empty() ? 0.0f : measured.Width - 4.0f;
    if (textWidth < 0.0f) textWidth = 0.0f;
    float contentWidth = textWidth;
    if (button.icon != ICON_NONE) {
        contentWidth += (button.text.empty() ? 0.0f : gap) + iconSize;
    }
    float startX = r.X + (r.Width - contentWidth) / 2.0f;
    if (startX < r.X + 8.0f) startX = r.X + 8.0f;

    if (button.icon != ICON_NONE) {
        RectF iconRect(startX, r.Y + (r.Height - iconSize) / 2.0f, iconSize, iconSize);
        drawIcon(g, button.icon, iconRect, textColor, 2.0f);
        startX += iconSize + (button.text.empty() ? 0.0f : gap);
    }
    if (!button.text.empty()) {
        drawText(g, button.text, RectF(startX - 1.0f, r.Y, textWidth + 14.0f, r.Height), fontSize, textColor,
                 FontStyleRegular, StringAlignmentNear, StringAlignmentCenter, false);
    }
}

// Функция contains — проверяет, находится ли точка (x, y) внутри прямоугольника.
// Используется для определения, попал ли курсор на кнопку или строку таблицы.
bool contains(const RectF& rect, float x, float y) {
    return x >= rect.X && y >= rect.Y && x <= rect.X + rect.Width && y <= rect.Y + rect.Height;
}

}  // namespace Ui
