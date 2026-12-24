#include "Report.h"

#include "Utils.h"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace {

// Ширина текстового отчёта в символах. Все строки и рамки отчёта строятся под эту ширину.
const int kLineWidth = 116;

// Функция utf8Chars — считает количество символов в строке в кодировке UTF-8.
// Русские буквы занимают два байта, поэтому длина в байтах не равна длине в символах.
// Функция считает только ведущие байты символов (все байты, кроме 10xxxxxx).
int utf8Chars(const std::string& text) {
    // Счётчик символов.
    int count = 0;
    // Перебираем байты строки.
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        // Байт 10xxxxxx — это продолжение многобайтового символа, его не считаем.
        // Любой другой байт (латиница, цифры, первый байт русской буквы) — начало символа.
        if ((ch & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

// Функция utf8Prefix — возвращает начало строки из maxChars символов UTF-8.
// Нужна при обрезке длинных наименований, чтобы не разрезать русскую букву пополам.
std::string utf8Prefix(const std::string& text, int maxChars) {
    // Нечего брать — возвращаем пустую строку.
    if (maxChars <= 0) {
        return "";
    }
    // Сколько символов уже прошли.
    int count = 0;
    // Идём по байтам строки.
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(text[i]);
        // Проверяем только начало символа (не байт-продолжение).
        if ((ch & 0xC0) != 0x80) {
            // Набрали maxChars символов — обрезаем ровно перед текущим байтом.
            if (count == maxChars) {
                return text.substr(0, i);
            }
            ++count;
        }
    }
    // Строка короче лимита — возвращаем её целиком.
    return text;
}

// Функция fitWidth — вписывает строку в заданную ширину, считая в символах.
// Если строка длиннее, она обрезается, а в конец добавляется многоточие.
std::string fitWidth(const std::string& text, int width) {
    // Нулевая или отрицательная ширина — пустая строка.
    if (width <= 0) {
        return "";
    }
    // Строка уже вписывается — возвращаем как есть.
    if (utf8Chars(text) <= width) {
        return text;
    }
    // Ширина 1 — из обрезки помещается только многоточие.
    if (width == 1) {
        return "…";
    }
    // Иначе берём (width - 1) символов и добавляем многоточие.
    return utf8Prefix(text, width - 1) + "…";
}

// Функция padRight — выравнивает строку по левому краю: добавляет пробелы справа
// до заданной ширины. Нужна для ровных столбцов в текстовых отчётах.
std::string padRight(const std::string& text, int width) {
    // Сначала обрезаем строку, если она длиннее поля.
    std::string fitted = fitWidth(text, width);
    // Сколько пробелов не хватает до нужной ширины.
    int missing = width - utf8Chars(fitted);
    // Дописываем пробелы в конец.
    for (int i = 0; i < missing; ++i) {
        fitted += ' ';
    }
    return fitted;
}

// Функция padLeft — выравнивает строку по правому краю: добавляет пробелы слева.
// Применяется для чисел, чтобы разряды стояли друг под другом.
std::string padLeft(const std::string& text, int width) {
    // Обрезаем строку, если она длиннее поля.
    std::string fitted = fitWidth(text, width);
    // Сколько пробелов не хватает до нужной ширины.
    int missing = width - utf8Chars(fitted);
    // Накапливаем пробелы в отдельной строке.
    std::string spaces;
    for (int i = 0; i < missing; ++i) {
        spaces += ' ';
    }
    // Ставим пробелы слева от текста.
    return spaces + fitted;
}

// Функция center — размещает строку по центру поля заданной ширины,
// добавляя пробелы слева и справа. Используется для заголовков отчёта.
std::string center(const std::string& text, int width) {
    // Обрезаем строку, если она длиннее поля.
    std::string fitted = fitWidth(text, width);
    // Сколько пробелов не хватает до нужной ширины.
    int missing = width - utf8Chars(fitted);
    if (missing <= 0) {
        return fitted;
    }
    // Половину свободного места отдаём слева.
    int left = missing / 2;
    // Собираем результат: пробелы слева, текст, пробелы справа до общей ширины.
    std::string result;
    for (int i = 0; i < left; ++i) result += ' ';
    result += fitted;
    for (int i = left + utf8Chars(fitted); i < width; ++i) result += ' ';
    return result;
}

// Функция itemStatus — определяет статус позиции для отчёта:
// «Нет в наличии» при нулевом остатке, «Ниже минимума» или «В норме».
std::string itemStatus(const Item& item) {
    // Нулевой остаток — товар закончился.
    if (item.quantity == 0) {
        return "Нет в наличии";
    }
    // Остаток меньше минимального — пора пополнять.
    if (item.quantity < item.minStock) {
        return "Ниже минимума";
    }
    // В остальных случаях с товаром всё в порядке.
    return "В норме";
}

// Функция signedInt — форматирует целое число со знаком:
// к положительному числу добавляет «+», отрицательное выводится со знаком минус.
std::string signedInt(int value) {
    // Положительное число показываем с явным плюсом («+5»).
    if (value > 0) {
        return "+" + formatInt(value);
    }
    // Ноль и отрицательные числа выводим как есть (formatInt сам поставит минус).
    return formatInt(value);
}

// Функция reportHeader — формирует шапку текстового отчёта:
// рамку из символов «=», название отчёта, подзаголовок, дату формирования,
// название программы и сведения об авторе.
std::string reportHeader(const std::string& title, const std::string& subtitle,
                         const std::string& generatedAt) {
    // Строка-разделитель из kLineWidth знаков «=».
    std::string line(kLineWidth, '=');
    // Поток, в который собирается текст шапки.
    std::ostringstream out;
    // Верхняя рамка.
    out << line << "\r\n";
    // Название отчёта по центру.
    out << center(title, kLineWidth) << "\r\n";
    // Подзаголовок по центру.
    out << center(subtitle, kLineWidth) << "\r\n";
    // Нижняя рамка шапки.
    out << line << "\r\n";
    // Дата и время формирования отчёта.
    out << "Дата формирования: " << generatedAt << "\r\n";
    // Название программы.
    out << "Программа: «Складской учёт. Инвентаризация склада»\r\n";
    // Автор и группа, затем пустая строка для отступа.
    out << "Автор: Салахов Азамат Ленарович, группа 861-ТОП243\r\n\r\n";
    return out.str();
}

// Функция reportFooter — формирует подвал отчёта:
// место для подписи материально ответственного лица и даты.
std::string reportFooter() {
    std::ostringstream out;
    // Пустая строка-отступ перед подписью.
    out << "\r\n";
    // Строка с полями для подписи и её расшифровки.
    out << "Материально ответственное лицо: ____________________ / ____________________ /\r\n";
    // Подписи под линиями (пробелы выравнивают текст под них).
    out << "                                         (подпись)                 (расшифровка)\r\n";
    // Строка для даты документа.
    out << "Дата: «____» ________________ 20___ г.\r\n";
    return out.str();
}

// Функция stockHeaderLine — составляет строку заголовков столбцов отчёта об остатках
// с нужными ширинами колонок.
std::string stockHeaderLine() {
    std::ostringstream out;
    // Каждый столбец: выравнивание (padLeft/padRight), текст, ширина; между столбцами два пробела.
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
    // Печатаем шапку отчёта с названием и подзаголовком.
    out << reportHeader("ОТЧЁТ ОБ ОСТАТКАХ НА СКЛАДЕ",
                        "Ведомость наличия и стоимости товарно-материальных ценностей", generatedAt);
    // Строка заголовков столбцов.
    out << stockHeaderLine();
    // Горизонтальная линия-разделитель из kLineWidth дефисов.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Перебираем все позиции номенклатуры по индексам.
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        // Ссылка на текущую позицию (быстрее и короче, чем обращаться по индексу каждый раз).
        const Item& item = warehouse.items()[i];
        // Сумма по позиции = остаток умножить на цену.
        double sum = static_cast<double>(item.quantity) * item.price;
        // Печатаем строку таблицы: все поля выровнены по своим ширинам.
        out << padLeft(formatInt(i + 1), 3) << "  " << padRight(item.code, 10) << "  "
            << padRight(item.name, 34) << "  " << padRight(item.unit, 4) << "  "
            << padLeft(formatInt(item.quantity), 9) << "  " << padLeft(formatInt(item.minStock), 7) << "  "
            << padLeft(formatNumber(item.price, 2), 11) << "  " << padLeft(formatNumber(sum, 2), 13) << "  "
            << padLeft(itemStatus(item), 13) << "\r\n";
    }
    // Если номенклатура пустая — пишем об этом в отчёте.
    if (warehouse.itemCount() == 0) {
        out << "\r\nПозиции номенклатуры отсутствуют.\r\n";
    }
    // Закрывающая линия таблицы.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Итоговая строка: число позиций, общий остаток и стоимость запасов.
    out << "ИТОГО: позиций — " << formatInt(warehouse.itemCount())
        << "; общий остаток — " << formatInt(warehouse.totalQuantity())
        << " ед.; стоимость запасов — " << formatMoney(warehouse.totalValue()) << ".\r\n";
    // Сколько позиций требуют пополнения.
    out << "Требуют пополнения: " << formatInt(warehouse.lowStockCount()) << " поз.\r\n";
    // Подвал с местом для подписи и даты.
    out << reportFooter();
    return out.str();
}

// Функция buildLowStockText — собирает текстовый отчёт о дефиците запасов.
// В отчёт попадают только позиции с остатком ниже минимума или с нулевым остатком.
// Для каждой считается дефицит и стоимость его закупки, в конце выводятся итоги.
std::string buildLowStockText(const Warehouse& warehouse, const std::string& generatedAt) {
    std::ostringstream out;
    // Шапка отчёта.
    out << reportHeader("ОТЧЁТ О ДЕФИЦИТЕ ЗАПАСОВ",
                        "Позиции, остаток которых ниже установленного минимума", generatedAt);
    // Строка заголовков столбцов (здесь есть столбец «Категория» и «Дефицит»).
    out << padLeft("№", 3) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 32) << "  " << padRight("Категория", 20) << "  "
        << padRight("Ед.", 4) << "  " << padLeft("Остаток", 7) << "  " << padLeft("Минимум", 7) << "  "
        << padLeft("Дефицит", 7) << "  " << padLeft("Цена", 11) << "  " << padLeft("Сумма", 13) << "\r\n";
    // Линия под заголовком.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Счётчик выведенных позиций, общий дефицит в единицах и общая стоимость закупки.
    int number = 0;
    int totalDeficit = 0;
    double totalCost = 0.0;
    // Перебираем все позиции.
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        // Пропускаем позиции, у которых остаток не ниже минимума и не равен нулю.
        if (item.quantity >= item.minStock && item.quantity != 0) {
            continue;
        }
        // Позиция попала в отчёт — увеличиваем её порядковый номер.
        ++number;
        // Дефицит = минимум минус остаток, но не меньше нуля.
        int deficit = item.minStock > item.quantity ? item.minStock - item.quantity : 0;
        // Ориентировочная стоимость закупки дефицита = дефицит умножить на цену.
        double cost = static_cast<double>(deficit) * item.price;
        // Накапливаем итоги.
        totalDeficit += deficit;
        totalCost += cost;
        // Печатаем строку таблицы.
        out << padLeft(formatInt(number), 3) << "  " << padRight(item.code, 10) << "  "
            << padRight(item.name, 32) << "  " << padRight(item.category, 20) << "  "
            << padRight(item.unit, 4) << "  " << padLeft(formatInt(item.quantity), 7) << "  "
            << padLeft(formatInt(item.minStock), 7) << "  " << padLeft(formatInt(deficit), 7) << "  "
            << padLeft(formatNumber(item.price, 2), 11) << "  " << padLeft(formatNumber(cost, 2), 13)
            << "\r\n";
    }
    // Если дефицитных позиций нет — пишем об этом.
    if (number == 0) {
        out << "\r\nПозиций, требующих пополнения, нет. Все запасы в пределах нормы.\r\n";
    }
    // Линия под таблицей.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Итоги: число позиций, общий дефицит и стоимость закупки.
    out << "ИТОГО К ПОПОЛНЕНИЮ: позиций — " << formatInt(number)
        << "; общий дефицит — " << formatInt(totalDeficit)
        << " ед.; ориентировочная стоимость закупки — " << formatMoney(totalCost) << ".\r\n";
    // Подвал с подписью.
    out << reportFooter();
    return out.str();
}

// Функция buildOperationsText — собирает текстовый отчёт о движении товаров.
// Выводит все записи журнала операций и в конце считает количество приходов,
// расходов и инвентаризаций, а также общее изменение остатков.
std::string buildOperationsText(const Warehouse& warehouse, const std::string& generatedAt) {
    std::ostringstream out;
    // Шапка отчёта.
    out << reportHeader("ОТЧЁТ О ДВИЖЕНИИ ТОВАРОВ",
                        "Журнал складских операций за всё время учёта", generatedAt);
    // Строка заголовков столбцов журнала.
    out << padLeft("№", 4) << "  " << padRight("Дата и время", 16) << "  "
        << padRight("Операция", 14) << "  " << padRight("Артикул", 10) << "  "
        << padRight("Наименование", 26) << "  " << padLeft("Было", 6) << "  " << padLeft("Изм.", 7) << "  "
        << padLeft("Стало", 6) << "  " << padRight("Комментарий", 34) << "\r\n";
    // Линия под заголовком.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Счётчики операций по типам и суммарное изменение остатков.
    int receipts = 0;
    int issues = 0;
    int inventories = 0;
    int netDelta = 0;
    // Перебираем все записи журнала.
    for (int i = 0; i < warehouse.operationCount(); ++i) {
        const Operation& op = warehouse.operations()[i];
        // Печатаем строку журнала: номер, дата, тип, артикул, имя, было, изменение, стало, комментарий.
        out << padLeft(formatInt(op.id), 4) << "  " << padRight(op.dateTime, 16) << "  "
            << padRight(op.type, 14) << "  " << padRight(op.itemCode, 10) << "  "
            << padRight(op.itemName, 26) << "  " << padLeft(formatInt(op.beforeQty), 6) << "  "
            << padLeft(signedInt(op.delta), 7) << "  " << padLeft(formatInt(op.afterQty), 6) << "  "
            << padRight(op.note, 34) << "\r\n";
        // Считаем операции по типу и накапливаем изменение остатка.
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
    // Если журнал пуст — пишем об этом.
    if (warehouse.operationCount() == 0) {
        out << "\r\nОперации ещё не выполнялись.\r\n";
    }
    // Линия под таблицей.
    out << std::string(kLineWidth, '-') << "\r\n";
    // Итоговая строка: всего операций, приходов, расходов, инвентаризаций и изменение остатков.
    out << "ИТОГО: операций — " << formatInt(warehouse.operationCount())
        << "; приходов — " << formatInt(receipts) << "; расходов — " << formatInt(issues)
        << "; инвентаризаций — " << formatInt(inventories)
        << "; изменение остатков — " << signedInt(netDelta) << " ед.\r\n";
    // Подвал с подписью.
    out << reportFooter();
    return out.str();
}

// Функция buildStockCsv — формирует CSV-файл отчёта об остатках для открытия в Excel.
// Поля разделяются точкой с запятой, в начале файла записывается BOM для кодировки UTF-8.
std::string buildStockCsv(const Warehouse& warehouse) {
    std::ostringstream out;
    // BOM (EF BB BF) в начале файла — чтобы Excel правильно понял кодировку UTF-8.
    out << "\xEF\xBB\xBF";
    // Строка заголовков столбцов.
    out << "Артикул;Наименование;Категория;Единица;Остаток;Минимум;Цена;Стоимость;Статус\r\n";
    // Перебираем все позиции и печатаем по одной строке CSV.
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        // Стоимость позиции = остаток умножить на цену.
        double sum = static_cast<double>(item.quantity) * item.price;
        // Текстовые поля экранируем через csvEscape, поля разделяем точкой с запятой.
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
    // BOM для корректного открытия в Excel.
    out << "\xEF\xBB\xBF";
    // Заголовки столбцов.
    out << "Артикул;Наименование;Категория;Единица;Остаток;Минимум;Дефицит;Цена;Стоимость закупки\r\n";
    // Перебираем позиции.
    for (int i = 0; i < warehouse.itemCount(); ++i) {
        const Item& item = warehouse.items()[i];
        // Пропускаем позиции, у которых нет дефицита.
        if (item.quantity >= item.minStock && item.quantity != 0) {
            continue;
        }
        // Дефицит и стоимость его закупки.
        int deficit = item.minStock > item.quantity ? item.minStock - item.quantity : 0;
        double cost = static_cast<double>(deficit) * item.price;
        // Печатаем строку CSV.
        out << csvEscape(item.code) << ';' << csvEscape(item.name) << ';' << csvEscape(item.category)
            << ';' << csvEscape(item.unit) << ';' << item.quantity << ';' << item.minStock << ';'
            << deficit << ';' << formatNumber(item.price, 2) << ';' << formatNumber(cost, 2) << "\r\n";
    }
    return out.str();
}

// Функция buildOperationsCsv — формирует CSV-файл отчёта о движении товаров.
std::string buildOperationsCsv(const Warehouse& warehouse) {
    std::ostringstream out;
    // BOM для корректного открытия в Excel.
    out << "\xEF\xBB\xBF";
    // Заголовки столбцов.
    out << "Номер;Дата и время;Операция;Артикул;Наименование;Было;Изменение;Стало;Комментарий\r\n";
    // Перебираем все записи журнала.
    for (int i = 0; i < warehouse.operationCount(); ++i) {
        const Operation& op = warehouse.operations()[i];
        // Печатаем строку CSV: числа как есть, строки — через csvEscape.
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
    // Ведомость остатков.
    if (kind == REPORT_STOCK) return "Ведомость остатков";
    // Отчёт о дефиците.
    if (kind == REPORT_LOW_STOCK) return "Дефицит запасов";
    // Во всех остальных случаях — журнал операций.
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
    // Переключаемся по виду отчёта.
    if (kind == REPORT_STOCK) return buildStockText(warehouse, generatedAt);
    if (kind == REPORT_LOW_STOCK) return buildLowStockText(warehouse, generatedAt);
    return buildOperationsText(warehouse, generatedAt);
}

// Функция buildReportCsv — выбирает по виду отчёта нужную функцию сборки
// CSV-отчёта и возвращает готовый текст.
std::string buildReportCsv(ReportKind kind, const Warehouse& warehouse) {
    // Переключаемся по виду отчёта.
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
    // Очищаем строку ошибки на случай, если её передали с прежним текстом.
    error.clear();
    // Имя файла: префикс отчёта плюс расширение (.csv для Excel или .txt для печати).
    std::string fileName = reportFilePrefix(kind) + (asCsv ? ".csv" : ".txt");
    // Полный путь: папка + «/» + имя файла.
    std::string path = folder + "/" + fileName;
    // Собираем содержимое отчёта в нужном формате.
    std::string content = asCsv ? buildReportCsv(kind, warehouse)
                                : buildReportText(kind, warehouse, generatedAt);
    // Путь временного файла — основной путь с добавленным .tmp.
    std::string tempPath = path + ".tmp";
    // Открываем временный файл на запись в двоичном режиме (существующий обрезаем).
    std::ofstream out(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    // Если открыть не удалось — сообщаем об ошибке.
    if (!out) {
        error = "Не удалось открыть папку отчётов для записи.";
        return false;
    }
    // Пишем всё содержимое отчёта.
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    // Принудительно сбрасываем буфер на диск.
    out.flush();
    // Запоминаем, прошла ли запись без ошибок.
    bool ok = static_cast<bool>(out);
    out.close();
    // Если запись не удалась — удаляем временный файл и сообщаем об ошибке.
    if (!ok) {
        error = "Не удалось записать файл отчёта.";
        std::remove(tempPath.c_str());
        return false;
    }
    // Удаляем старый файл отчёта и переименовываем временный в основной.
    std::remove(path.c_str());
    if (std::rename(tempPath.c_str(), path.c_str()) != 0) {
        error = "Не удалось сохранить файл отчёта.";
        std::remove(tempPath.c_str());
        return false;
    }
    // Возвращаем путь к сохранённому файлу и сообщаем об успехе.
    savedPath = path;
    return true;
}
