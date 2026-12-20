#ifndef ITEM_H
#define ITEM_H

#include <string>

// One warehouse position (nomenclature card).
struct Item {
    std::string code;       // unique article code
    std::string name;       // display name
    std::string category;   // group used for filtering and charts
    std::string unit;       // piece, kilogram, litre, pack, metre, set
    int quantity;           // current accounting stock
    int minStock;           // minimum allowed stock
    double price;           // price per unit, roubles
};

// One entry of the immutable operations journal.
struct Operation {
    int id;
    std::string dateTime;   // DD.MM.YYYY HH:MM
    std::string type;       // Addition, Receipt, Issue, Inventory, Edit, Removal
    std::string itemCode;
    std::string itemName;
    int delta;              // signed change of quantity
    int beforeQty;
    int afterQty;
    std::string note;
};

// Upper-case Latin part of an article code and remove outer spaces.
std::string normalizeItemCode(const std::string& code);

// Check all fields of the item and write a user-friendly message on failure.
bool validateItem(const Item& item, std::string* error);

#endif
