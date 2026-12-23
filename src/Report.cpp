#include "Report.h"

#include "Utils.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

const int kLineWidth = 116;

// Функция utf8Chars — считает количество символов в строке в кодировке UTF-8.
// Русские буквы занимают два байта, поэтому длина в байтах не равна длине в символах.
// Функция считает только ведущие байты символов (все байты, кроме 10xxxxxx).
int utf8Chars(const std::string& text) {
    int count = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if ((ch & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

// Функция utf8Prefix — возвращает начало строки из maxChars символов UTF-8.
// Нужна при обрезке длинных наименований, чтобы не разрезать русскую букву пополам.
std::string utf8Prefix(const std::string& text, int maxChars) {
    if (maxChars <= 0) {
        return "";
    }
    int count = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if ((ch & 0xC0) != 0x80) {
            if (count == maxChars) {
                return text.substr(0, i);
            }
            ++count;
        }
    }
    return text;
}

// Функция fitWidth — вписывает строку в заданную ширину, считая в символах.
// Если строка длиннее, она обрезается, а в конец добавляется многоточие.
std::string fitWidth(const std::string& text, int width) {
    if (width <= 0) {
        return "";
    }
    if (utf8Chars(text) <= width) {
        return text;
    }
    if (width == 1) {
        return "…";
    }
    return utf8Prefix(text, width - 1) + "…";
}

// Функция padRight — выравнивает строку по левому краю: добавляет пробелы справа
// до заданной ширины. Нужна для ровных столбцов в текстовых отчётах.
std::string padRight(const std::string& text, int width) {
    std::string fitted = fitWidth(text, width);
    int missing = width - utf8Chars(fitted);
    for (int i = 0; i < missing; ++i) {
        fitted += ' ';
    }
    return fitted;
}

// Функция padLeft — выравнивает строку по правому краю: добавляет пробелы слева.
// Применяется для чисел, чтобы разряды стояли друг под другом.
std::string padLeft(const std::string& text, int width) {
    std::string fitted = fitWidth(text, width);
    int missing = width - utf8Chars(fitted);
    std::string spaces;
    for (int i = 0; i < missing; ++i) {
        spaces += ' ';
    }
    return spaces + fitted;
}

// Функция center — размещает строку по центру поля заданной ширины,
// добавляя пробелы слева и справа. Используется для заголовков отчёта.
std::string center(const std::string& text, int width) {
    std::string fitted = fitWidth(text, width);
    int missing = width - utf8Chars(fitted);
    if (missing <= 0) {
        return fitted;
    }
    int left = missing / 2;
    std::string result;
    for (int i = 0; i < left; ++i) result += ' ';
    result += fitted;
    for (int i = left + utf8Chars(fitted); i < width; ++i) result += ' ';
    return result;
}

// Функция itemStatus — определяет статус позиции для отчёта:
// «Нет в наличии» при нулевом остатке, «Ниже минимума» или «В норме».
std::string itemStatus(const Item& item) {
    if (item.quantity == 0) {
        return "Нет в наличии";
    }
    if (item.quantity < item.minStock) {
        return "Ниже минимума";
    }
    return "В норме";
}

// Функция signedInt — форматирует целое число со знаком:
// к положительному числу добавляет «+», отрицательное выводится со знаком минус.
std::string signedInt(int value) {
    if (value > 0) {
        return "+" + formatInt(value);
    }
    return formatInt(value);
}

// Функция reportHeader — формирует шапку текстового отчёта:
// рамку из символов «=», название отчёта, подзаголовок, дату формирования,
// название программы и сведения об авторе.
std::string reportHeader(const std::string& title, const std::string& subtitle,
                         const std::string& generatedAt) {
    std::string line(kLineWidth, '=');
    std::ostringstream out;
    out << line << "\r\n";
    out << center(title, kLineWidth) << "\r\n";
    out << center(subtitle, kLineWidth) << "\r\n";
    out << line << "\r\n";
    out << "Дата формирования: " << generatedAt << "\r\n";
    out << "Программа: «Складской учёт. Инвентаризация склада»\r\n";
    out << "Автор: Салахов Азамат Ленарович, группа 861-ТОП243\r\n\r\n";
    return out.str();
}

// Функция reportFooter — формирует подвал отчёта:
// место для подписи материально ответственного лица и даты.
std::string reportFooter() {
    std::ostringstream out;
    out << "\r\n";
    out << "Материально ответственное лицо: ____________________ / ____________________ /\r\n";
    out << "                                         (подпись)                 (расшифровка)\r\n";
    out << "Дата: «____» ________________ 20___ г.\r\n";
    return out.str();
}

// Функция stockHeaderLine — составляет строку заголовков столбцов отчёта об остатках
// с нужными ширинами колонок.
std::string stockHeaderLine() {
    std::ostringstream out;
    out << padLeft("№", 3) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 34) << "  " << padRight("Ед.", 4) << "  "
        << padLeft("Остаток", 9) << "  " << padLeft("Минимум", 7) << "  "
        << padLeft("Цена", 11) << "  " << padLeft("Сумма", 13) << "  "
        << padLeft("Статус", 13) << "\r\n";
    return out.str();
}

// Функция buildStockText — собирает текстовый отчёт об остатках на складе.
// По каждой позиции выводит номер, артикул, наименование, единицу, остаток, минимум,
// цену, сумму и статус. В конце выводит итоги: количество позиций, общий остаток,
// стоимость запасов и число позиций, требующих пополнения.
std::string buildStockText(const Warehouse& warehouse, const std::string& generatedAt) {
    std::ostringstream out;
    out << reportHeader("ОТЧЁТ ОБ ОСТАТКАХ НА СКЛАДЕ",
                        "Ведомость наличия и стоимости товарно-материальных ценностей", generatedAt);
    out << stockHeaderLine();
    out << std::string(kLineWidth, '-') << "\r\n";
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        double sum = static_cast<double>(item.quantity) * item.price;
        out << padLeft(formatInt(i + 1), 3) << "  " << padRight(item.code, 10) << "  "
            << padRight(item.name, 34) << "  " << padRight(item.unit, 4) << "  "
            << padLeft(formatInt(item.quantity), 9) << "  " << padLeft(formatInt(item.minStock), 7) << "  "
            << padLeft(formatNumber(item.price, 2), 11) << "  " << padLeft(formatNumber(sum, 2), 13) << "  "
            << padLeft(itemStatus(item), 13) << "\r\n";
    }
    if (warehouse.itemCount() == 0) {
        out << "\r\nПозиции номенклатуры отсутствуют.\r\n";
    }
    out << std::string(kLineWidth, '-') << "\r\n";
    out << "ИТОГО: позиций — " << formatInt(warehouse.itemCount())
        << "; общий остаток — " << formatInt(warehouse.totalQuantity())
        << " ед.; стоимость запасов — " << formatMoney(warehouse.totalValue()) << ".\r\n";
    out << "Требуют пополнения: " << formatInt(warehouse.lowStockCount()) << " поз.\r\n";
    out << reportFooter();
    return out.str();
}

// Функция buildLowStockText — собирает текстовый отчёт о дефиците запасов.
// В отчёт попадают только позиции с остатком ниже минимума или с нулевым остатком.
// Для каждой считается дефицит и стоимость его закупки, в конце выводятся итоги.
std::string buildLowStockText(const Warehouse& warehouse, const std::string& generatedAt) {
    std::ostringstream out;
    out << reportHeader("ОТЧЁТ О ДЕФИЦИТЕ ЗАПАСОВ",
                        "Позиции, остаток которых ниже установленного минимума", generatedAt);
    out << padLeft("№", 3) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 32) << "  " << padRight("Категория", 20) << "  "
        << padRight("Ед.", 4) << "  " << padLeft("Остаток", 7) << "  " << padLeft("Минимум", 7) << "  "
        << padLeft("Дефицит", 7) << "  " << padLeft("Цена", 11) << "  " << padLeft("Сумма", 13) << "\r\n";
    out << std::string(kLineWidth, '-') << "\r\n";
    int number = 0;
    int totalDeficit = 0;
    double totalCost = 0.0;
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        if (item.quantity >= item.minStock && item.quantity != 0) {
            continue;
        }
        ++number;
        int deficit = item.minStock > item.quantity ? item.minStock - item.quantity : 0;
        double cost = static_cast<double>(deficit) * item.price;
        totalDeficit += deficit;
        totalCost += cost;
        out << padLeft(formatInt(number), 3) << "  " << padRight(item.code, 10) << "  "
            << padRight(item.name, 32) << "  " << padRight(item.category, 20) << "  "
            << padRight(item.unit, 4) << "  " << padLeft(formatInt(item.quantity), 7) << "  "
            << padLeft(formatInt(item.minStock), 7) << "  " << padLeft(formatInt(deficit), 7) << "  "
            << padLeft(formatNumber(item.price, 2), 11) << "  " << padLeft(formatNumber(cost, 2), 13)
            << "\r\n";
    }
    if (number == 0) {
        out << "\r\nПозиций, требующих пополнения, нет. Все запасы в пределах нормы.\r\n";
    }
    out << std::string(kLineWidth, '-') << "\r\n";
    out << "ИТОГО К ПОПОЛНЕНИЮ: позиций — " << formatInt(number)
        << "; общий дефицит — " << formatInt(totalDeficit)
        << " ед.; ориентировочная стоимость закупки — " << formatMoney(totalCost) << ".\r\n";
    out << reportFooter();
    return out.str();
}

// Функция buildOperationsText — собирает текстовый отчёт о движении товаров.
// Выводит все записи журнала операций и в конце считает количество приходов,
// расходов и инвентаризаций, а также общее изменение остатков.
std::string buildOperationsText(const Warehouse& warehouse, const std::string& generatedAt) {
    std::ostringstream out;
    out << reportHeader("ОТЧЁТ О ДВИЖЕНИИ ТОВАРОВ",
                        "Журнал складских операций за всё время учёта", generatedAt);
    out << padLeft("№", 4) << "  " << padRight("Дата и время", 16) << "  "
        << padRight("Операция", 14) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 26) << "  " << padLeft("Было", 6) << "  " << padLeft("Изм.", 7) << "  "
        << padLeft("Стало", 6) << "  " << padRight("Комментарий", 34) << "\r\n";
    out << std::string(kLineWidth, '-') << "\r\n";
    int receipts = 0;
    int issues = 0;
    int inventories = 0;
    int netDelta = 0;
    for (int i = 0; i < warehouse.operationCount(); ++i) {
        const Operation& op = warehouse.operations()[i];
        out << padLeft(formatInt(op.id), 4) << "  " << padRight(op.dateTime, 16) << "  "
            << padRight(op.type, 14) << "  " << padRight(op.itemCode, 10) << "  "
            << padRight(op.itemName, 26) << "  " << padLeft(formatInt(op.beforeQty), 6) << "  "
            << padLeft(signedInt(op.delta), 7) << "  " << padLeft(formatInt(op.afterQty), 6) << "  "
            << padRight(op.note, 34) << "\r\n";
        if (op.type == "Приход") {
            ++receipts;
            netDelta += op.delta;
        } else if (op.type == "Расход") {
            ++issues;
            netDelta += op.delta;
        } else if (op.type == "Инвентаризация") {
            ++inventories;
            netDelta += op.delta;
        }
    }
    if (warehouse.operationCount() == 0) {
        out << "\r\nОперации ещё не выполнялись.\r\n";
    }
    out << std::string(kLineWidth, '-') << "\r\n";
    out << "ИТОГО: операций — " << formatInt(warehouse.operationCount())
        << "; приходов — " << formatInt(receipts) << "; расходов — " << formatInt(issues)
        << "; инвентаризаций — " << formatInt(inventories)
        << "; изменение остатков — " << signedInt(netDelta) << " ед.\r\n";
    out << reportFooter();
    return out.str();
}

// Функция buildStockCsv — формирует CSV-файл отчёта об остатках для открытия в Excel.
// Поля разделяются точкой с запятой, в начале файла записывается BOM для кодировки UTF-8.
std::string buildStockCsv(const Warehouse& warehouse) {
    std::ostringstream out;
    out << "\xEF\xBB\xBF";
    out << "Артикул;Наименование;Категория;Единица;Остаток;Минимум;Цена;Стоимость;Статус\r\n";
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        double sum = static_cast<double>(item.quantity) * item.price;
        out << csvEscape(item.code) << ';' << csvEscape(item.name) << ';' << csvEscape(item.category)
            << ';' << csvEscape(item.unit) << ';' << item.quantity << ';' << item.minStock << ';'
            << formatNumber(item.price, 2) << ';' << formatNumber(sum, 2) << ';' << itemStatus(item)
            << "\r\n";
    }
    return out.str();
}

// Функция buildLowStockCsv — формирует CSV-файл отчёта о дефиците запасов.
std::string buildLowStockCsv(const Warehouse& warehouse) {
    std::ostringstream out;
    out << "\xEF\xBB\xBF";
    out << "Артикул;Наименование;Категория;Единица;Остаток;Минимум;Дефицит;Цена;Стоимость закупки\r\n";
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        if (item.quantity >= item.minStock && item.quantity != 0) {
            continue;
        }
        int deficit = item.minStock > item.quantity ? item.minStock - item.quantity : 0;
        double cost = static_cast<double>(deficit) * item.price;
        out << csvEscape(item.code) << ';' << csvEscape(item.name) << ';' << csvEscape(item.category)
            << ';' << csvEscape(item.unit) << ';' << item.quantity << ';' << item.minStock << ';'
            << deficit << ';' << formatNumber(item.price, 2) << ';' << formatNumber(cost, 2) << "\r\n";
    }
    return out.str();
}

// Функция buildOperationsCsv — формирует CSV-файл отчёта о движении товаров.
std::string buildOperationsCsv(const Warehouse& warehouse) {
    std::ostringstream out;
    out << "\xEF\xBB\xBF";
    out << "Номер;Дата и время;Операция;Артикул;Наименование;Было;Изменение;Стало;Комментарий\r\n";
    for (int i = 0; i < warehouse.operationCount(); ++i) {
        const Operation& op = warehouse.operations()[i];
        out << op.id << ';' << csvEscape(op.dateTime) << ';' << csvEscape(op.type) << ';'
            << csvEscape(op.itemCode) << ';' << csvEscape(op.itemName) << ';' << op.beforeQty << ';'
            << op.delta << ';' << op.afterQty << ';' << csvEscape(op.note) << "\r\n";
    }
    return out.str();
}

}  // namespace

// Функция reportDisplayName — возвращает понятное пользователю название отчёта
// по его виду.
std::string reportDisplayName(ReportKind kind) {
    if (kind == REPORT_STOCK) return "Ведомость остатков";
    if (kind == REPORT_LOW_STOCK) return "Дефицит запасов";
    return "Журнал операций";
}

// Функция reportFilePrefix — возвращает латинский префикс имени файла отчёта:
// stock_report, low_stock_report или operations_report.
std::string reportFilePrefix(ReportKind kind) {
    if (kind == REPORT_STOCK) return "stock_report";
    if (kind == REPORT_LOW_STOCK) return "low_stock_report";
    return "operations_report";
}

// Функция buildReportText — выбирает по виду отчёта нужную функцию сборки
// текстового отчёта и возвращает готовый текст.
std::string buildReportText(ReportKind kind, const Warehouse& warehouse, const std::string& generatedAt) {
    if (kind == REPORT_STOCK) return buildStockText(warehouse, generatedAt);
    if (kind == REPORT_LOW_STOCK) return buildLowStockText(warehouse, generatedAt);
    return buildOperationsText(warehouse, generatedAt);
}

// Функция buildReportCsv — выбирает по виду отчёта нужную функцию сборки
// CSV-отчёта и возвращает готовый текст.
std::string buildReportCsv(ReportKind kind, const Warehouse& warehouse) {
    if (kind == REPORT_STOCK) return buildStockCsv(warehouse);
    if (kind == REPORT_LOW_STOCK) return buildLowStockCsv(warehouse);
    return buildOperationsCsv(warehouse);
}

// Функция saveReportFile — сохраняет отчёт в папку и возвращает путь к созданному файлу.
// Имя файла состоит из префикса отчёта и расширения .txt или .csv.
// Сначала содержимое пишется во временный файл .tmp, затем старый файл удаляется,
// а временный переименовывается. При ошибке возвращает false и текст ошибки в error.
bool saveReportFile(ReportKind kind, bool asCsv, const Warehouse& warehouse,
                    const std::string& generatedAt, const std::string& folder,
                    std::string& savedPath, std::string& error) {
    error.clear();
    std::string fileName = reportFilePrefix(kind) + (asCsv ? ".csv" : ".txt");
    std::string path = folder + "/" + fileName;
    std::string content = asCsv ? buildReportCsv(kind, warehouse)
                                : buildReportText(kind, warehouse, generatedAt);
    std::string tempPath = path + ".tmp";
    std::ofstream out(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "Не удалось открыть папку отчётов для записи.";
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.flush();
    bool ok = static_cast<bool>(out);
    out.close();
    if (!ok) {
        error = "Не удалось записать файл отчёта.";
        std::remove(tempPath.c_str());
        return false;
    }
    std::remove(path.c_str());
    if (std::rename(tempPath.c_str(), path.c_str()) != 0) {
        error = "Не удалось сохранить файл отчёта.";
        std::remove(tempPath.c_str());
        return false;
    }
    savedPath = path;
    return true;
}
