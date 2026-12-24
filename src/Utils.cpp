#include "Utils.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>

// Функция trim — убирает пробелы, табуляцию и переводы строк в начале и в конце строки.
// Возвращает новую строку; исходная строка не изменяется.
// Используется везде, где пользователь вводит текст или данные читаются из файла.
std::string trim(const std::string& value) {
    // begin — индекс первого «полезного» символа, изначально это начало строки.
    std::size_t begin = 0;
    // end — индекс за последним символом, изначально это длина строки.
    std::size_t end = value.size();
    // Идём от начала и пропускаем пробелы, табуляцию и переводы строк.
    while (begin < end && (value[begin] == ' ' || value[begin] == '\t' ||
                           value[begin] == '\r' || value[begin] == '\n')) {
        ++begin;
    }
    // Идём от конца и тоже пропускаем пробелы и переводы строк.
    while (end > begin && (value[end - 1] == ' ' || value[end - 1] == '\t' ||
                           value[end - 1] == '\r' || value[end - 1] == '\n')) {
        --end;
    }
    // Возвращаем кусок строки от begin до end (длина — разность индексов).
    return value.substr(begin, end - begin);
}

// Функция toUpperAscii — переводит латинские буквы строки в верхний регистр.
// Русские буквы не трогает: для артикулов, заголовков CSV и команд это безопасно.
std::string toUpperAscii(std::string value) {
    // Идём по каждому символу строки.
    for (std::size_t i = 0; i < value.size(); ++i) {
        // Код символа как беззнаковое число 0..255.
        unsigned char ch = static_cast<unsigned char>(value[i]);
        // Если это строчная латинская буква 'a'..'z' — заменяем её на заглавную.
        if (ch >= 'a' && ch <= 'z') {
            value[i] = static_cast<char>(ch - 'a' + 'A');
        }
    }
    // Возвращаем изменённую копию строки.
    return value;
}

// Функция toLowerAscii — переводит латинские буквы строки в нижний регистр.
// Нужна для сравнения заголовков столбцов CSV без учёта регистра.
std::string toLowerAscii(std::string value) {
    // Идём по каждому символу строки.
    for (std::size_t i = 0; i < value.size(); ++i) {
        // Код символа как беззнаковое число 0..255.
        unsigned char ch = static_cast<unsigned char>(value[i]);
        // Если это заглавная латинская буква 'A'..'Z' — заменяем её на строчную.
        if (ch >= 'A' && ch <= 'Z') {
            value[i] = static_cast<char>(ch - 'A' + 'a');
        }
    }
    // Возвращаем изменённую копию строки.
    return value;
}

// Функция formatInt — превращает целое число в строку с пробелами между разрядами.
// Например, 1234567 превращается в «1 234 567». Работает и с отрицательными числами.
// Своя реализация нужна, чтобы не зависеть от локали и работать без лишних библиотек.
std::string formatInt(int value) {
    // Запоминаем знак: отрицательное число обрабатываем как положительное, а минус добавим в конце.
    bool negative = value < 0;
    // long long нужен, чтобы корректно взять модуль от самого маленького int (иначе переполнение).
    long long number = negative ? -static_cast<long long>(value) : value;
    // Здесь собираем цифры числа.
    std::string digits;
    // Цикл do-while выполнится хотя бы один раз — для числа 0 получится строка «0».
    do {
        // Выделяем последнюю цифру (% 10) и вставляем её в начало строки.
        digits.insert(digits.begin(), static_cast<char>('0' + number % 10));
        // Отбрасываем последнюю цифру.
        number /= 10;
    } while (number > 0);
    // Вставляем пробел каждые три цифры, начиная с позиции (длина - 3) и двигаясь влево.
    for (int pos = static_cast<int>(digits.size()) - 3; pos > 0; pos -= 3) {
        digits.insert(static_cast<std::size_t>(pos), 1, ' ');
    }
    // Добавляем минус, если число было отрицательным.
    return negative ? "-" + digits : digits;
}

// Функция formatNumber — форматирует дробное число с заданным количеством знаков после запятой:
// пробелы между разрядами целой части и запятая как десятичный разделитель (11 490,00).
// Используется для показа цен, сумм и количеств в интерфейсе и отчётах.
std::string formatNumber(double value, int precision) {
    // Поток для печати числа в строку.
    std::ostringstream out;
    // Фиксированная запись: без экспоненты, ровно precision знаков после точки.
    out.setf(std::ios::fixed);
    out << std::setprecision(precision) << value;
    // Получаем строку, например «-11490.00».
    std::string text = out.str();
    // Проверяем, есть ли знак минус в начале.
    bool negative = !text.empty() && text[0] == '-';
    // Если минус есть — убираем его из строки, вернём в самом конце.
    if (negative) {
        text.erase(0, 1);
    }
    // Ищем точку — она отделяет целую часть от дробной.
    std::size_t dot = text.find('.');
    // Целая часть — всё до точки (или вся строка, если точки нет).
    std::string whole = dot == std::string::npos ? text : text.substr(0, dot);
    // Дробная часть — всё начиная с точки (или пустая строка).
    std::string fraction = dot == std::string::npos ? "" : text.substr(dot);
    // Добавляем пробелы между разрядами целой части: по одному каждые три цифры.
    for (int pos = static_cast<int>(whole.size()) - 3; pos > 0; pos -= 3) {
        whole.insert(static_cast<std::size_t>(pos), 1, ' ');
    }
    // Склеиваем целую и дробную части.
    std::string result = whole + fraction;
    // Меняем точку на запятую — так принято в русской записи чисел.
    if (result.find('.') != std::string::npos) {
        result[result.find('.')] = ',';
    }
    // Возвращаем минус, если он был, и готовую строку.
    return negative ? "-" + result : result;
}

// Функция formatMoney — форматирует сумму в рублях: число с двумя знаками
// после запятой и знаком рубля (₽) в конце.
std::string formatMoney(double value) {
    // formatNumber даёт «11 490,00», к нему дописываем знак рубля в UTF-8 (E2 82 BD).
    return formatNumber(value, 2) + " \xE2\x82\xBD";
}

// Функция formatPlainNumber — записывает дробное число без пробелов-разделителей
// и с точкой в качестве разделителя (например, 128.50).
// Такой формат используется в CSV-файлах данных, чтобы число легко читалось обратно.
std::string formatPlainNumber(double value, int precision) {
    // Поток для печати числа в строку.
    std::ostringstream out;
    // Фиксированная запись с заданным числом знаков после точки.
    out.setf(std::ios::fixed);
    out << std::setprecision(precision) << value;
    // Возвращаем строку как есть — без пробелов и с точкой.
    return out.str();
}

namespace {

// Функция formatTime — переводит время в строку формата «ДД.ММ.ГГГГ ЧЧ:ММ».
// Если преобразование не удалось, возвращает безопасное значение по умолчанию.
std::string formatTime(std::time_t moment) {
    // localtime раскладывает время на компоненты (год, месяц, день, часы, минуты) по местному времени.
    std::tm* local = std::localtime(&moment);
    // Если получить компоненты не удалось — возвращаем строку по умолчанию, чтобы не упасть.
    if (local == nullptr) {
        return "01.01.2026 00:00";
    }
    // Буфер под готовую строку даты и времени.
    char buffer[32];
    // strftime подставляет числа в шаблон «день.месяц.год часы:минуты».
    std::strftime(buffer, sizeof(buffer), "%d.%m.%Y %H:%M", local);
    // Превращаем C-строку в std::string.
    return std::string(buffer);
}

}  // namespace

// Функция currentDateTime — возвращает текущие дату и время в виде строки
// «ДД.ММ.ГГГГ ЧЧ:ММ» для записей журнала операций.
std::string currentDateTime() {
    // std::time(nullptr) берёт текущее системное время, formatTime превращает его в строку.
    return formatTime(std::time(nullptr));
}

// Функция dateTimeDaysAgo — возвращает дату и время, которые были несколько дней назад,
// с указанным часом и минутой. Нужна для расстановки дат в демонстрационных данных.
std::string dateTimeDaysAgo(int daysAgo, int hour, int minute) {
    // Отнимаем от текущего момента нужное число секунд (в сутках 86400 секунд).
    std::time_t moment = std::time(nullptr) - static_cast<std::time_t>(daysAgo) * 86400;
    // Раскладываем полученный момент на компоненты даты и времени.
    std::tm* local = std::localtime(&moment);
    // Если не получилось — возвращаем текущие дату и время.
    if (local == nullptr) {
        return currentDateTime();
    }
    // Подменяем часы, минуты и секунды на заданные пользователем.
    local->tm_hour = hour;
    local->tm_min = minute;
    local->tm_sec = 0;
    // mktime пересчитывает компоненты обратно в момент времени и учитывает переходы на летнее время.
    std::time_t adjusted = std::mktime(local);
    // Превращаем момент в строку «ДД.ММ.ГГГГ ЧЧ:ММ».
    return formatTime(adjusted);
}

// Функция parseNonNegativeInt — строго разбирает неотрицательное целое число из строки.
// Допускаются только цифры (пробелы по краям отбрасываются), длина до 9 знаков,
// значение до 1 000 000 000. Буквы, знаки и пустая строка считаются ошибкой.
// При успехе записывает число в result и возвращает true.
bool parseNonNegativeInt(const std::string& text, int& result) {
    // Убираем пробелы по краям.
    std::string cleaned = trim(text);
    // Пустая строка или слишком длинная запись — это ошибка.
    if (cleaned.empty() || cleaned.size() > 9) {
        return false;
    }
    // Здесь накапливаем значение; long long защищает от переполнения при умножении.
    long long value = 0;
    // Проверяем каждую цифру и одновременно считаем число.
    for (std::size_t i = 0; i < cleaned.size(); ++i) {
        // Любой символ, кроме цифры '0'..'9', — ошибка (минус и плюс не принимаем).
        if (cleaned[i] < '0' || cleaned[i] > '9') {
            return false;
        }
        // Сдвигаем ранее набранное значение на разряд и добавляем новую цифру.
        value = value * 10 + (cleaned[i] - '0');
    }
    // Значение больше 1 000 000 000 не принимаем.
    if (value > 1000000000LL) {
        return false;
    }
    // Записываем результат через ссылку и сообщаем об успехе.
    result = static_cast<int>(value);
    return true;
}

// Функция parseSignedInt — разбирает целое число со знаком (может начинаться с «-» или «+»).
// Используется при чтении журнала операций из CSV, где изменение остатка бывает отрицательным.
bool parseSignedInt(const std::string& text, int& result) {
    // Убираем пробелы по краям.
    std::string cleaned = trim(text);
    // Пустая строка — ошибка.
    if (cleaned.empty()) {
        return false;
    }
    // Флаг отрицательного числа и индекс, с которого начинаются цифры.
    bool negative = false;
    std::size_t start = 0;
    // Если первый символ — знак, запоминаем его и сдвигаем начало цифр на один символ вправо.
    if (cleaned[0] == '-' || cleaned[0] == '+') {
        negative = cleaned[0] == '-';
        start = 1;
    }
    // Строка только из знака (например, «-») — ошибка.
    if (start >= cleaned.size()) {
        return false;
    }
    // Здесь накапливаем модуль числа.
    long long value = 0;
    // Проверяем цифры и считаем значение.
    for (std::size_t i = start; i < cleaned.size(); ++i) {
        // Не цифра — ошибка.
        if (cleaned[i] < '0' || cleaned[i] > '9') {
            return false;
        }
        // Добавляем очередную цифру справа.
        value = value * 10 + (cleaned[i] - '0');
        // Защита от переполнения: больше миллиарда не принимаем.
        if (value > 1000000000LL) {
            return false;
        }
    }
    // Возвращаем число с нужным знаком и сообщаем об успехе.
    result = static_cast<int>(negative ? -value : value);
    return true;
}

// Функция parseNonNegativeDouble — разбирает неотрицательное дробное число из строки.
// Принимает запятую и точку как разделитель, а также пробелы между разрядами («11 490,00»).
// Отклоняет пустую строку, буквы, несколько разделителей и слишком большие значения.
bool parseNonNegativeDouble(const std::string& text, double& result) {
    // Убираем пробелы по краям.
    std::string cleaned = trim(text);
    // Пустая строка — ошибка.
    if (cleaned.empty()) {
        return false;
    }
    // Cюда собираем число в «машинном» виде: только цифры и одна точка.
    std::string normalized;
    // Счётчики разделителей и цифр, чтобы отсечь мусор вроде «,» или кавычек.
    int separators = 0;
    int digits = 0;
    // Разбираем строку по символам.
    for (std::size_t i = 0; i < cleaned.size(); ++i) {
        char ch = cleaned[i];
        // Цифра — добавляем как есть.
        if (ch >= '0' && ch <= '9') {
            normalized += ch;
            ++digits;
        } else if (ch == ',' || ch == '.') {
            // Запятая или точка — десятичный разделитель. Второй разделитель запрещён.
            ++separators;
            if (separators > 1) {
                return false;
            }
            // Внутри всё равно храним точку.
            normalized += '.';
        } else if (ch == ' ') {
            // Пробел считается разделителем разрядов («11 490,00») и просто пропускается.
            continue;
        } else {
            // Любой другой символ (буква, знак минус и т. п.) — ошибка.
            return false;
        }
    }
    // Нет ни одной цифры или строка — одна точка — ошибка.
    if (digits == 0 || normalized == ".") {
        return false;
    }
    // Читаем подготовленную строку как число с плавающей точкой.
    std::istringstream in(normalized);
    double value = 0.0;
    in >> value;
    // Проверяем: чтение удалось, лишних символов не осталось, число конечно и в диапазоне.
    if (!in || !in.eof() || !std::isfinite(value) || value < 0.0 || value > 1000000000.0) {
        return false;
    }
    // Возвращаем результат через ссылку и сообщаем об успехе.
    result = value;
    return true;
}

// Функция csvEscape — экранирует поле для CSV-файла с разделителем «;».
// Если в поле есть точка с запятой, кавычки или перевод строки, поле берётся в кавычки,
// а внутренние кавычки удваиваются. Иначе возвращает строку без изменений.
std::string csvEscape(const std::string& field) {
    // Флаг: нужно ли брать поле в кавычки.
    bool needQuotes = false;
    // Ищем символы, из-за которых поле придётся заключить в кавычки.
    for (std::size_t i = 0; i < field.size(); ++i) {
        char ch = field[i];
        if (ch == ';' || ch == '"' || ch == '\n' || ch == '\r') {
            needQuotes = true;
            break;
        }
    }
    // Если опасных символов нет — возвращаем поле без изменений.
    if (!needQuotes) {
        return field;
    }
    // Начинаем результат с открывающей кавычки.
    std::string result = "\"";
    // Копируем поле по символам.
    for (std::size_t i = 0; i < field.size(); ++i) {
        if (field[i] == '"') {
            // Внутренняя кавычка записывается дважды — так требуют правила CSV.
            result += "\"\"";
        } else if (field[i] != '\n' && field[i] != '\r') {
            // Переводы строк в CSV-поле убираем, остальные символы копируем.
            result += field[i];
        }
    }
    // Добавляем закрывающую кавычку и возвращаем результат.
    result += "\"";
    return result;
}

// Функция parseCsvLine — разбирает одну строку CSV-файла на поля.
// Учитывает поля в кавычках (внутри них «;» не разделяет поля, а "" означает кавычку),
// записывает поля в массив fields и их количество в fieldCount.
// Возвращает false, если кавычки не закрыты или полей больше maxFields.
bool parseCsvLine(const std::string& line, std::string* fields, int maxFields, int& fieldCount) {
    // Пока полей ноль.
    fieldCount = 0;
    // Текст текущего поля.
    std::string current;
    // Флаг: находимся ли мы внутри кавычек.
    bool inQuotes = false;
    // Идём по строке; i <= line.size() — лишний шаг нужен, чтобы закрыть последнее поле.
    for (std::size_t i = 0; i <= line.size(); ++i) {
        // Дошли до конца строки: проверяем, что кавычки закрыты, и записываем последнее поле.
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
        // Внутри кавычек.
        if (inQuotes) {
            if (ch == '"') {
                // Две кавычки подряд — это одна кавычка внутри поля.
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    // Одиночная кавычка — закрывает поле в кавычках.
                    inQuotes = false;
                }
            } else if (ch != '\r' && ch != '\n') {
                // Обычный символ внутри кавычек — добавляем в поле (переводы строк пропускаем).
                current += ch;
            }
        } else if (ch == '"' && current.empty()) {
            // Кавычка в начале поля открывает поле в кавычках.
            inQuotes = true;
        } else if (ch == ';') {
            // Точка с запятой — конец поля: записываем поле и начинаем новое.
            if (fieldCount >= maxFields) {
                return false;
            }
            fields[fieldCount++] = current;
            current.clear();
        } else if (ch != '\r' && ch != '\n') {
            // Обычный символ вне кавычек добавляем в текущее поле.
            current += ch;
        }
    }
    // Все поля разобраны успешно.
    return true;
}
