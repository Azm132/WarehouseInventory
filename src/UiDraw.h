#ifndef UI_DRAW_H
#define UI_DRAW_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

#include "UiTheme.h"

namespace Ui {

std::wstring widen(const std::string& text);
std::string narrow(const std::wstring& text);
std::wstring lowerWide(std::wstring text);
std::wstring intText(int value);
std::wstring moneyText(double value);

Gdiplus::Color color(COLORREF rgb, BYTE alpha = 255);
void fillRound(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius, const Gdiplus::Color& c);
void strokeRound(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius,
                 const Gdiplus::Color& c, float width = 1.0f);
void drawCardShadow(Gdiplus::Graphics& g, const Gdiplus::RectF& rect, float radius);

void drawText(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& rect,
              float size, const Gdiplus::Color& c, INT style = Gdiplus::FontStyleRegular,
              Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear,
              Gdiplus::StringAlignment lineAlign = Gdiplus::StringAlignmentCenter,
              bool trim = false);
void drawWrapped(Gdiplus::Graphics& g, const std::wstring& text, const Gdiplus::RectF& rect,
                 float size, const Gdiplus::Color& c, float lineHeight,
                 INT style = Gdiplus::FontStyleRegular,
                 Gdiplus::StringAlignment align = Gdiplus::StringAlignmentNear);
void drawIcon(Gdiplus::Graphics& g, int icon, const Gdiplus::RectF& rect,
              const Gdiplus::Color& c, float stroke = 2.0f);
void drawButton(Gdiplus::Graphics& g, const UiButton& button, bool hovered, bool pressed);
bool contains(const Gdiplus::RectF& rect, float x, float y);

}  // namespace Ui

#endif
