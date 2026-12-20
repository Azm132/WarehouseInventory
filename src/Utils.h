#ifndef UTILS_H
#define UTILS_H

#include <string>

// Remove leading and trailing spaces, tabs and line breaks.
std::string trim(const std::string& value);

// ASCII-only case conversion (used for article codes and file headers).
std::string toUpperAscii(std::string value);
std::string toLowerAscii(std::string value);

// Formatting helpers for numbers, money and dates.
std::string formatInt(int value);
std::string formatNumber(double value, int precision);
std::string formatMoney(double value);

// Plain decimal number without group separators; used in CSV data files.
std::string formatPlainNumber(double value, int precision);
std::string currentDateTime();
std::string dateTimeDaysAgo(int daysAgo, int hour, int minute);

// Strict input parsers. They reject empty strings, letters and overflow.
bool parseNonNegativeInt(const std::string& text, int& result);
bool parseSignedInt(const std::string& text, int& result);
bool parseNonNegativeDouble(const std::string& text, double& result);

// CSV helpers (semicolon is used as the field separator).
std::string csvEscape(const std::string& field);
bool parseCsvLine(const std::string& line, std::string* fields, int maxFields, int& fieldCount);

#endif
