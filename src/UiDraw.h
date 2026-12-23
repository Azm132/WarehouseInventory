#ifndef UI_DRAW_H
#define UI_DRAW_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

#include "UiTheme.h"

// Пространство Ui содержит вспомогательные функции рисования интерфейса:
// преобразование строк, заливку фигур, вывод текста, значков и кнопок.
namespace Ui {

// Преобразование строк между UTF-8 (std::string) и UTF-16 (std::wstring).
std::wstring widen(const std::string& text);
std::string narrow(const std::wstring& text);
// Перевод широкой строки в нижний регистр (для поиска без учёта регистра).
std::wstring lowerWide(std::wstring text);
// Форматирование целого числа и суммы в рублях в широкую строку для вывода на экран.
std::wstring intText(int value);
std::wstring moneyText(double value);

// Преобразование цвета Windows в цвет GDI+ с заданной прозрачностью.
Gdiplus::Color color(COLORREF rgb, BYTE alpha = 255);
// Заливка прямоугольника со скруглёнными углами.
void fillRound(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius, const Gdiplus::Color& c);
// Рисование рамки прямоугольника со скруглёнными углами заданной толщины.
void strokeRound(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                 const Gdiplus::Color& c, float width = 1.0f);
// Тень под карточкой: два полупрозрачных прямоугольника со скруглёнными углами.
void drawCardShadow(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius);

// Вывод одной строки текста с заданным размером, цветом, начертанием и выравниванием.
// Параметр trim=true обрезает длинный текст многоточием.
void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& rect,
              float size, const Gdiplus::Color& c, INT style = Gdiplus::FontStyleRegular,
              Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear,
              Gdiplus::StringAlignment lineAlign = Gdiplus::StringAlignmentCenter,
              bool trim = false);
// Вывод текста с переносом по словам в заданную область.
void drawWrapped(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& rect,
                 float size, const Gdiplus::Color& c, float lineHeight,
                 INT style = Gdiplus::FontStyleRegular,
                 Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear);
// Рисование контурного значка по его номеру из перечисления IconId.
void drawIcon(Gdiplus::Graphics& g, int icon, const Gdiplus::RectF& rect,
              const Gdiplus::Color& c, float stroke = 2.0f);
// Рисование кнопки: фон, рамка, значок и текст с учётом состояния кнопки.
void drawButton(Gdiplus::Graphics& g, const UiButton& button, bool hovered, bool pressed);
// Проверка, находится ли точка (x, y) внутри прямоугольника.
bool contains(const Gdiplus::RectF& rect, float x, float y);

}  // namespace Ui

#endif
