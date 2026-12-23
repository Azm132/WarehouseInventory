#ifndef UTILS_H
#define UTILS_H

#include <string>

// Функция trim — удаляет пробелы, табуляцию и переводы строк в начале и в конце строки.
std::string trim(const std::string& value);

// Функции смены регистра работают только с латинскими буквами (ASCII).
// Они нужны для артикулов и заголовков CSV-файлов.
std::string toUpperAscii(std::string value);
std::string toLowerAscii(std::string value);

// Функции форматирования чисел, денежных сумм и дат для показа пользователю.
std::string formatInt(int value);
std::string formatNumber(double value, int precision);
std::string formatMoney(double value);

// Функция formatPlainNumber записывает число без пробелов-разделителей и с точкой:
// такой формат хранится в CSV-файлах данных.
std::string formatPlainNumber(double value, int precision);
// Функция currentDateTime возвращает текущие дату и время в формате ДД.ММ.ГГГГ ЧЧ:ММ.
std::string currentDateTime();
// Функция dateTimeDaysAgo возвращает дату и время нескольких дней назад
// с заданными часом и минутой (для демонстрационных данных).
std::string dateTimeDaysAgo(int daysAgo, int hour, int minute);

// Строгие функции разбора чисел из строки ввода.
// Они отклоняют пустую строку, буквы и слишком большие значения (переполнение).
bool parseNonNegativeInt(const std::string& text, int& result);
bool parseSignedInt(const std::string& text, int& result);
bool parseNonNegativeDouble(const std::string& text, double& result);

// Функции для работы с CSV-файлами, где разделитель полей — точка с запятой.
// csvEscape экранирует одно поле, parseCsvLine разбирает строку на поля.
std::string csvEscape(const std::string& field);
bool parseCsvLine(const std::string& line, std::string* fields, int maxFields, int& fieldCount);

#endif
