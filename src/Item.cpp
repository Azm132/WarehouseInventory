#include "Item.h"

#include "Utils.h"

#include <cmath>

namespace {

// Функция hasControlChars — проверяет строку на служебные символы (код меньше 32).
// Такие символы (табуляция, перевод строки и др.) ломают CSV-файлы и таблицы,
// поэтому в текстовых полях карточки товара они запрещены.
bool hasControlChars(const std::string& value) {
    // Перебираем все байты строки по порядку.
    for (std::size_t i = 0; i < value.size(); ++i) {
        // Приводим байт к unsigned char, чтобы коды символов сравнивались как 0..255.
        unsigned char ch = static_cast<unsigned char>(value[i]);
        // Код меньше 32 — это управляющий символ (табуляция, перевод строки и т. п.).
        if (ch < 32) {
            // Нашли служебный символ — сразу сообщаем об этом.
            return true;
        }
    }
    // Все символы обычные — строка допустима.
    return false;
}

}  // namespace

// Функция normalizeItemCode — приводит артикул к единому виду:
// обрезает пробелы по краям и переводит латинские буквы в верхний регистр.
// Благодаря этому « el-1001 » и «EL-1001» считаются одним и тем же артикулом.
std::string normalizeItemCode(const std::string& code) {
    // Сначала trim убирает пробелы по краям, затем toUpperAscii поднимает латинские буквы.
    return toUpperAscii(trim(code));
}

// Функция validateItem — проверяет корректность всех полей карточки товара.
// Сначала проверяется артикул (не пустой, до 24 символов, допустимые знаки),
// затем наименование, категория и единица измерения (не пустые, ограничение длины,
// отсутствие служебных символов), потом остаток, минимум и цена (диапазоны значений).
// Если поле заполнено неверно — возвращает false и записывает текст ошибки в error,
// чтобы интерфейс показал понятное сообщение пользователю.
bool validateItem(const Item& item, std::string* error) {
    // Получаем нормализованный артикул (без пробелов, в верхнем регистре).
    std::string code = normalizeItemCode(item.code);
    // Артикул не может быть пустым.
    if (code.empty()) {
        // Если указатель на строку ошибки передан — записываем туда текст.
        if (error != nullptr) *error = "Укажите артикул товара.";
        return false;
    }
    // Ограничение длины артикула — не больше 24 символов.
    if (code.size() > 24) {
        if (error != nullptr) *error = "Артикул не должен быть длиннее 24 символов.";
        return false;
    }
    // Проверяем каждый символ артикула: допустимы только разрешённые знаки.
    for (std::size_t i = 0; i < code.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(code[i]);
        // Можно: латинские заглавные буквы, цифры, дефис, подчёркивание, косая черта, точка,
        // а также байты с кодом >= 128 (русские буквы в UTF-8).
        bool allowed = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                       ch == '-' || ch == '_' || ch == '/' || ch == '.' || ch >= 128;
        // Если символ не входит в список — сообщаем, какие знаки разрешены.
        if (!allowed) {
            if (error != nullptr) {
                *error = "Артикул может содержать буквы, цифры, дефис, подчёркивание, точку и косую черту.";
            }
            return false;
        }
    }
    // Наименование: обрезаем пробелы и проверяем, что строка не пустая.
    std::string name = trim(item.name);
    if (name.empty()) {
        if (error != nullptr) *error = "Укажите наименование товара.";
        return false;
    }
    // Длина наименования — не больше 160 символов.
    if (name.size() > 160) {
        if (error != nullptr) *error = "Наименование не должно быть длиннее 160 символов.";
        return false;
    }
    // Категория: обрезаем пробелы и проверяем, что строка не пустая.
    std::string category = trim(item.category);
    if (category.empty()) {
        if (error != nullptr) *error = "Укажите категорию товара.";
        return false;
    }
    // Длина категории — не больше 80 символов.
    if (category.size() > 80) {
        if (error != nullptr) *error = "Название категории не должно быть длиннее 80 символов.";
        return false;
    }
    // Единица измерения: обрезаем пробелы и проверяем, что строка не пустая.
    std::string unit = trim(item.unit);
    if (unit.empty()) {
        if (error != nullptr) *error = "Укажите единицу измерения.";
        return false;
    }
    // Длина единицы измерения — не больше 24 символов.
    if (unit.size() > 24) {
        if (error != nullptr) *error = "Единица измерения не должна быть длиннее 24 символов.";
        return false;
    }
    // Запрещаем управляющие символы в текстовых полях (они ломают CSV и таблицы).
    if (hasControlChars(item.name) || hasControlChars(item.category) || hasControlChars(item.unit)) {
        if (error != nullptr) *error = "Текст не должен содержать служебные символы и переводы строк.";
        return false;
    }
    // Остаток — целое число от 0 до 100 000 000.
    if (item.quantity < 0 || item.quantity > 100000000) {
        if (error != nullptr) *error = "Остаток должен быть целым числом от 0 до 100 000 000.";
        return false;
    }
    // Минимальный остаток — целое число от 0 до 100 000 000.
    if (item.minStock < 0 || item.minStock > 100000000) {
        if (error != nullptr) *error = "Минимальный остаток должен быть целым числом от 0 до 100 000 000.";
        return false;
    }
    // Цена: isfinite отсекает бесконечность и NaN, затем проверяем диапазон 0..1 000 000 000.
    if (!std::isfinite(item.price) || item.price < 0.0 || item.price > 1000000000.0) {
        if (error != nullptr) *error = "Цена должна быть числом от 0 до 1 000 000 000.";
        return false;
    }
    // Все проверки пройдены — очищаем строку ошибки и возвращаем true.
    if (error != nullptr) *error = "";
    return true;
}
