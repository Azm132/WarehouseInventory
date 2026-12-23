#include "Item.h"

#include "Utils.h"

#include <cmath>

namespace {

// Функция hasControlChars — проверяет строку на служебные символы (код меньше 32).
// Такие символы (табуляция, перевод строки и др.) ломают CSV-файлы и таблицы,
// поэтому в текстовых полях карточки товара они запрещены.
bool hasControlChars(const std::string& value) {
    for (std::size_t i = 0; i < value.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(value[i]);
        if (ch < 32) {
            return true;
        }
    }
    return false;
}

}  // namespace

// Функция normalizeItemCode — приводит артикул к единому виду:
// обрезает пробелы по краям и переводит латинские буквы в верхний регистр.
// Благодаря этому « el-1001 » и «EL-1001» считаются одним и тем же артикулом.
std::string normalizeItemCode(const std::string& code) {
    return toUpperAscii(trim(code));
}

// Функция validateItem — проверяет корректность всех полей карточки товара.
// Сначала проверяется артикул (не пустой, до 24 символов, допустимые знаки),
// затем наименование, категория и единица измерения (не пустые, ограничение длины,
// отсутствие служебных символов), потом остаток, минимум и цена (диапазоны значений).
// Если поле заполнено неверно — возвращает false и записывает текст ошибки в error,
// чтобы интерфейс показал понятное сообщение пользователю.
bool validateItem(const Item& item, std::string* error) {
    std::string code = normalizeItemCode(item.code);
    if (code.empty()) {
        if (error != nullptr) *error = "Укажите артикул товара.";
        return false;
    }
    if (code.size() > 24) {
        if (error != nullptr) *error = "Артикул не должен быть длиннее 24 символов.";
        return false;
    }
    for (std::size_t i = 0; i < code.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(code[i]);
        bool allowed = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                       ch == '-' || ch == '_' || ch == '/' || ch == '.' || ch >= 128;
        if (!allowed) {
            if (error != nullptr) {
                *error = "Артикул может содержать буквы, цифры, дефис, подчёркивание, точку и косую черту.";
            }
            return false;
        }
    }
    std::string name = trim(item.name);
    if (name.empty()) {
        if (error != nullptr) *error = "Укажите наименование товара.";
        return false;
    }
    if (name.size() > 160) {
        if (error != nullptr) *error = "Наименование не должно быть длиннее 160 символов.";
        return false;
    }
    std::string category = trim(item.category);
    if (category.empty()) {
        if (error != nullptr) *error = "Укажите категорию товара.";
        return false;
    }
    if (category.size() > 80) {
        if (error != nullptr) *error = "Название категории не должно быть длиннее 80 символов.";
        return false;
    }
    std::string unit = trim(item.unit);
    if (unit.empty()) {
        if (error != nullptr) *error = "Укажите единицу измерения.";
        return false;
    }
    if (unit.size() > 24) {
        if (error != nullptr) *error = "Единица измерения не должна быть длиннее 24 символов.";
        return false;
    }
    if (hasControlChars(item.name) || hasControlChars(item.category) || hasControlChars(item.unit)) {
        if (error != nullptr) *error = "Текст не должен содержать служебные символы и переводы строк.";
        return false;
    }
    if (item.quantity < 0 || item.quantity > 100000000) {
        if (error != nullptr) *error = "Остаток должен быть целым числом от 0 до 100 000 000.";
        return false;
    }
    if (item.minStock < 0 || item.minStock > 100000000) {
        if (error != nullptr) *error = "Минимальный остаток должен быть целым числом от 0 до 100 000 000.";
        return false;
    }
    if (!std::isfinite(item.price) || item.price < 0.0 || item.price > 1000000000.0) {
        if (error != nullptr) *error = "Цена должна быть числом от 0 до 1 000 000 000.";
        return false;
    }
    if (error != nullptr) *error = "";
    return true;
}
