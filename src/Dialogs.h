#ifndef DIALOGS_H
#define DIALOGS_H

#include <windows.h>

#include <string>

#include "Item.h"
#include "Warehouse.h"

// Функция showSplashScreen показывает заставку при запуске программы:
// название, назначение и сведения об авторе.
// Возвращает true, если пользователь нажал F1 и попросил открыть справку.
bool showSplashScreen(HINSTANCE instance);

// Функция showItemDialog открывает окно добавления или редактирования позиции.
// В режиме editMode=true поля заполняются из карточки initial.
// Возвращает true, если пользователь подтвердил ввод; результат записывается в result.
bool showItemDialog(HINSTANCE instance, HWND owner, Warehouse& warehouse, bool editMode,
                    const Item& initial, Item& result);

// Функция showQuantityDialog открывает окно прихода или расхода товара (isIssue=true — расход).
// Пользователь вводит количество и комментарий, они возвращаются через quantity и note.
// Возвращает true при подтверждении.
bool showQuantityDialog(HINSTANCE instance, HWND owner, const Item& item, bool isIssue,
                        int& quantity, std::string& note);

// Функция showInventoryDialog открывает окно инвентаризации:
// пользователь вводит фактический остаток и комментарий.
// Введённые значения возвращаются через actualQuantity и note, функция возвращает true при подтверждении.
bool showInventoryDialog(HINSTANCE instance, HWND owner, const Item& item, int& actualQuantity,
                         std::string& note);

// Функция showHelpDialog открывает окно справки с одной из страниц:
// 0 — обзор, 1 — номенклатура, 2 — журнал операций, 3 — отчёты.
void showHelpDialog(HINSTANCE instance, HWND owner, int page);

#endif
