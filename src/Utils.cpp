#include "Utils.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>

std::string trim(const std::string& value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && (value[begin] == ' ' || value[begin] == '\t' ||
                           value[begin] == '\r' || value[begin] == '\n')) {
        ++begin;
    }
    while (end > begin && (value[end - 1] == ' ' || value[end - 1] == '\t' ||
                           value[end - 1] == '\r' || value[end - 1] == '\n')) {
        --end;
    }
    return value.substr(begin, end - begin);
}

std::string toUpperAscii(std::string value) {
    for (std::size_t i = 0; i < value.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(value[i]);
        if (ch >= 'a' && ch <= 'z') {
            value[i] = static_cast<char>(ch - 'a' + 'A');
        }
    }
    return value;
}

std::string toLowerAscii(std::string value) {
    for (std::size_t i = 0; i < value.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(value[i]);
        if (ch >= 'A' && ch <= 'Z') {
            value[i] = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return value;
}

std::string formatInt(int value) {
    bool negative = value < 0;
    long long number = negative ? -static_cast<long long>(value) : value;
    std::string digits;
    do {
        digits.insert(digits.begin(), static_cast<char>('0' + number % 10));
        number /= 10;
    } while (number > 0);
    for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
        digits.insert(static_cast<std::size_t>(pos), 1, ' ');
    }
    return negative ? "-" + digits : digits;
}

std::string formatNumber(double value, int precision) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out << std::setprecision(precision) << value;
    std::string text = out.str();
    bool negative = !text.empty() && text[0] == '-';
    if (negative) {
        text.erase(0, 1);
    }
    std::size_t dot = text.find('.');
    std::string whole = dot == std::string::npos ? text : text.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : text.substr(dot);
    for (int pos = static_cast<int>(whole.size()) - 3; pos > 0; pos -= 3) {
        whole.insert(static_cast<std::size_t>(pos), 1, ' ');
    }
    std::string result = whole + fraction;
    if (result.find('.') != std::string::npos) {
        result[result.find('.')] = ',';
    }
    return negative ? "-" + result : result;
}

std::string formatMoney(double value) {
    return formatNumber(value, 2) + " \xE2\x82\xBD";
}

// Plain decimal number without group separators (dot decimal point).
std::string formatPlainNumber(double value, int precision) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out << std::setprecision(precision) << value;
    return out.str();
}

namespace {

std::string formatTime(std::time_t moment) {
    std::tm* local = std::localtime(&moment);
    if (local == nullptr) {
        return "01.01.2026 00:00";
    }
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%d.%m.%Y %H:%M", local);
    return std::string(buffer);
}

}  // namespace

std::string currentDateTime() {
    return formatTime(std::time(nullptr));
}

std::string dateTimeDaysAgo(int daysAgo, int hour, int minute) {
    std::time_t moment = std::time(nullptr) - static_cast<std::time_t>(daysAgo) * 86400;
    std::tm* local = std::localtime(&moment);
    if (local == nullptr) {
        return currentDateTime();
    }
    local->tm_hour = hour;
    local->tm_min = minute;
    local->tm_sec = 0;
    std::time_t adjusted = std::mktime(local);
    return formatTime(adjusted);
}

bool parseNonNegativeInt(const std::string& text, int& result) {
    std::string cleaned = trim(text);
    if (cleaned.empty() || cleaned.size() > 9) {
        return false;
    }
    long long value = 0;
    for (std::size_t i = 0; i < cleaned.size(); ++i) {
        if (cleaned[i] < '0' || cleaned[i] > '9') {
            return false;
        }
        value = value * 10 + (cleaned[i] - '0');
    }
    if (value > 1000000000LL) {
        return false;
    }
    result = static_cast<int>(value);
    return true;
}

bool parseSignedInt(const std::string& text, int& result) {
    std::string cleaned = trim(text);
    if (cleaned.empty()) {
        return false;
    }
    bool negative = false;
    std::size_t start = 0;
    if (cleaned[0] == '-' || cleaned[0] == '+') {
        negative = cleaned[0] == '-';
        start = 1;
    }
    if (start >= cleaned.size()) {
        return false;
    }
    long long value = 0;
    for (std::size_t i = start; i < cleaned.size(); ++i) {
        if (cleaned[i] < '0' || cleaned[i] > '9') {
            return false;
        }
        value = value * 10 + (cleaned[i] - '0');
        if (value > 1000000000LL) {
            return false;
        }
    }
    result = static_cast<int>(negative ? -value : value);
    return true;
}

bool parseNonNegativeDouble(const std::string& text, double& result) {
    std::string cleaned = trim(text);
    if (cleaned.empty()) {
        return false;
    }
    std::string normalized;
    int separators = 0;
    int digits = 0;
    for (std::size_t i = 0; i < cleaned.size(); ++i) {
        char ch = cleaned[i];
        if (ch >= '0' && ch <= '9') {
            normalized += ch;
            ++digits;
        } else if (ch == ',' || ch == '.') {
            ++separators;
            if (separators > 1) {
                return false;
            }
            normalized += '.';
        } else if (ch == ' ') {
            // Spaces are accepted as thousands separators: "11 490,00".
            continue;
        } else {
            return false;
        }
    }
    if (digits == 0 || normalized == ".") {
        return false;
    }
    std::istringstream in(normalized);
    double value = 0.0;
    in >> value;
    if (!in || !in.eof() || !std::isfinite(value) || value < 0.0 || value > 1000000000.0) {
        return false;
    }
    result = value;
    return true;
}

std::string csvEscape(const std::string& field) {
    bool needQuotes = false;
    for (std::size_t i = 0; i < field.size(); ++i) {
        char ch = field[i];
        if (ch == ';' || ch == '"' || ch == '\n' || ch == '\r') {
            needQuotes = true;
            break;
        }
    }
    if (!needQuotes) {
        return field;
    }
    std::string result = "\"";
    for (std::size_t i = 0; i < field.size(); ++i) {
        if (field[i] == '"') {
            result += "\"\"";
        } else if (field[i] != '\n' && field[i] != '\r') {
            result += field[i];
        }
    }
    result += "\"";
    return result;
}

bool parseCsvLine(const std::string& line, std::string* fields, int maxFields, int& fieldCount) {
    fieldCount = 0;
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i <= line.size(); ++i) {
        if (i == line.size()) {
            if (inQuotes) {
                return false;
            }
            if (fieldCount >= maxFields) {
                return false;
            }
            fields[fieldCount++] = current;
            break;
        }
        char ch = line[i];
        if (inQuotes) {
            if (ch == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else if (ch != '\r' && ch != '\n') {
                current += ch;
            }
        } else if (ch == '"' && current.empty()) {
            inQuotes = true;
        } else if (ch == ';') {
            if (fieldCount >= maxFields) {
                return false;
            }
            fields[fieldCount++] = current;
            current.clear();
        } else if (ch != '\r' && ch != '\n') {
            current += ch;
        }
    }
    return true;
}
