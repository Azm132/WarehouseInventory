#include "Report.h"

#include "Utils.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

const int kLineWidth = 116;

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

std::string padRight(const std::string& text, int width) {
    std::string fitted = fitWidth(text, width);
    int missing = width - utf8Chars(fitted);
    for (int i = 0; i < missing; ++i) {
        fitted += ' ';
    }
    return fitted;
}

std::string padLeft(const std::string& text, int width) {
    std::string fitted = fitWidth(text, width);
    int missing = width - utf8Chars(fitted);
    std::string spaces;
    for (int i = 0; i < missing; ++i) {
        spaces += ' ';
    }
    return spaces + fitted;
}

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

std::string itemStatus(const Item& item) {
    if (item.quantity == 0) {
        return "Нет в наличии";
    }
    if (item.quantity < item.minStock) {
        return "Ниже минимума";
    }
    return "В норме";
}

std::string signedInt(int value) {
    if (value > 0) {
        return "+" + formatInt(value);
    }
    return formatInt(value);
}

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

std::string reportFooter() {
    std::ostringstream out;
    out << "\r\n";
    out << "Материально ответственное лицо: ____________________ / ____________________ /\r\n";
    out << "                                         (подпись)                 (расшифровка)\r\n";
    out << "Дата: «____» ________________ 20___ г.\r\n";
    return out.str();
}

std::string stockHeaderLine() {
    std::ostringstream out;
    out << padLeft("№", 3) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 34) << "  " << padRight("Ед.", 4) << "  "
        << padLeft("Остаток", 9) << "  " << padLeft("Минимум", 7) << "  "
        << padLeft("Цена", 11) << "  " << padLeft("Сумма", 13) << "  "
        << padLeft("Статус", 13) << "\r\n";
    return out.str();
}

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

std::string reportDisplayName(ReportKind kind) {
    if (kind == REPORT_STOCK) return "Ведомость остатков";
    if (kind == REPORT_LOW_STOCK) return "Дефицит запасов";
    return "Журнал операций";
}

std::string reportFilePrefix(ReportKind kind) {
    if (kind == REPORT_STOCK) return "stock_report";
    if (kind == REPORT_LOW_STOCK) return "low_stock_report";
    return "operations_report";
}

std::string buildReportText(ReportKind kind, const Warehouse& warehouse, const std::string& generatedAt) {
    if (kind == REPORT_STOCK) return buildStockText(warehouse, generatedAt);
    if (kind == REPORT_LOW_STOCK) return buildLowStockText(warehouse, generatedAt);
    return buildOperationsText(warehouse, generatedAt);
}

std::string buildReportCsv(ReportKind kind, const Warehouse& warehouse) {
    if (kind == REPORT_STOCK) return buildStockCsv(warehouse);
    if (kind == REPORT_LOW_STOCK) return buildLowStockCsv(warehouse);
    return buildOperationsCsv(warehouse);
}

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
