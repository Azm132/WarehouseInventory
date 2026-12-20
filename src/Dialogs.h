#ifndef DIALOGS_H
#define DIALOGS_H

#include <windows.h>

#include <string>

#include "Item.h"
#include "Warehouse.h"

// Startup splash screen with the program purpose and author information.
// Returns true when the user pressed F1 to open the help window.
bool showSplashScreen(HINSTANCE instance);

// Add or edit a warehouse position. Returns true when the user confirms.
bool showItemDialog(HINSTANCE instance, HWND owner, Warehouse& warehouse, bool editMode,
                    const Item& initial, Item& result);

// Receive or issue a quantity. Returns true when the user confirms.
bool showQuantityDialog(HINSTANCE instance, HWND owner, const Item& item, bool isIssue,
                        int& quantity, std::string& note);

// Inventory count: enter the actual quantity and a comment.
bool showInventoryDialog(HINSTANCE instance, HWND owner, const Item& item, int& actualQuantity,
                         std::string& note);

// Context help window. Page: 0 overview, 1 nomenclature, 2 journal, 3 reports.
void showHelpDialog(HINSTANCE instance, HWND owner, int page);

#endif
