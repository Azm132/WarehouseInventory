// Console checks for the warehouse business logic (not part of the GUI build).
#include "../src/Item.h"
#include "../src/Report.h"
#include "../src/Utils.h"
#include "../src/Warehouse.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int failures = 0;

// Функция check — проверяет одно условие в тесте.
// Если условие ложно, увеличивает счётчик ошибок failures и печатает сообщение "FAIL: ...".
// Если условие истинно, ничего не делает.
void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cout << "FAIL: " << message << "\n";
    }
}

// Функция makeItem — быстро создаёт тестовый товар с нужными полями.
// Заполняет артикул, название, остаток, минимум и цену; категория и единица всегда одинаковые.
// Возвращает готовую структуру Item для проверок.
Item makeItem(const std::string& code, const std::string& name, int qty, int minStock, double price) {
    Item item;
    item.code = code;
    item.name = name;
    item.category = "Тестовая категория";
    item.unit = "шт";
    item.quantity = qty;
    item.minStock = minStock;
    item.price = price;
    return item;
}

// Функция testParsers — проверяет разбор чисел и форматирование.
// Целый парсер должен принимать пробелы и отклонять минус, буквы и пустую строку.
// Дробный парсер принимает запятую, точку и пробел-разделитель тысяч, но отклоняет минус и две запятые.
// Также проверяются formatMoney() и normalizeItemCode().
void testParsers() {
    int number = 0;
    double money = 0.0;
    check(parseNonNegativeInt(" 42 ", number) && number == 42, "integer parser accepts spaces");
    check(!parseNonNegativeInt("-1", number), "integer parser rejects negative");
    check(!parseNonNegativeInt("12a", number), "integer parser rejects letters");
    check(!parseNonNegativeInt("", number), "integer parser rejects empty");
    check(parseNonNegativeDouble("128,50", money) && std::fabs(money - 128.5) < 0.001,
          "double parser accepts comma");
    check(parseNonNegativeDouble("128.50", money) && std::fabs(money - 128.5) < 0.001,
          "double parser accepts dot");
    check(!parseNonNegativeDouble("-5", money), "double parser rejects negative");
    check(!parseNonNegativeDouble("1,2,3", money), "double parser rejects two separators");
    check(parseNonNegativeDouble("11 490,00", money) && std::fabs(money - 11490.0) < 0.001,
          "double parser accepts thousands separator space");
    check(formatMoney(1234567.5) == "1 234 567,50 \xE2\x82\xBD", "money formatting");
    check(normalizeItemCode(" el-1001 ") == "EL-1001", "code normalization");
}

// Функция testWarehouseOperations — проверяет основные операции склада без файлов и GUI.
// Создаёт склад, добавляет товар, проверяет дубликат и неверные поля.
// Затем проверяет приход, расход и отказ при нехватке, инвентаризацию с минусом и плюсом,
// редактирование (остаток не меняется), копирование склада и удаление товара с записью в журнал.
void testWarehouseOperations() {
    Warehouse warehouse;
    std::string error;
    check(warehouse.itemCount() == 0 && warehouse.operationCount() == 0, "new warehouse is empty");

    Item cable = makeItem("el-1001", "Кабель; тестовый \"образец\"", 10, 5, 100.0);
    check(warehouse.addItem(cable, &error), "add valid item");
    check(warehouse.itemCount() == 1, "item count after add");
    check(warehouse.findItem("EL-1001") != nullptr, "item found by normalized code");
    check(!warehouse.addItem(cable, &error), "duplicate code is rejected");
    check(!warehouse.addItem(makeItem("", "Без артикула", 1, 1, 1.0), &error),
          "empty code is rejected");
    check(!warehouse.addItem(makeItem("X-1", "Плохая цена", 1, 1, -1.0), &error),
          "negative price is rejected");
    check(warehouse.operationCount() == 1, "add writes journal entry");

    check(warehouse.receive("EL-1001", 5, "Поставка", &error), "receive increases stock");
    check(warehouse.findItem("EL-1001")->quantity == 15, "stock after receive");
    check(!warehouse.receive("EL-1001", 0, "", &error), "zero receive is rejected");
    check(warehouse.issue("EL-1001", 7, "Выдача", &error), "issue decreases stock");
    check(warehouse.findItem("EL-1001")->quantity == 8, "stock after issue");
    check(!warehouse.issue("EL-1001", 100, "", &error), "issue above stock is rejected");
    check(warehouse.findItem("EL-1001")->quantity == 8, "stock unchanged after failed issue");

    check(warehouse.inventory("EL-1001", 6, "Пересчёт", &error), "inventory sets actual stock");
    check(warehouse.findItem("EL-1001")->quantity == 6, "stock after inventory");
    check(warehouse.operations()[warehouse.operationCount() - 1].delta == -2,
          "inventory logs negative delta");
    check(warehouse.inventory("EL-1001", 9, "", &error), "inventory surplus");
    check(warehouse.operations()[warehouse.operationCount() - 1].delta == 3,
          "inventory logs positive delta");

    Item updated = makeItem("EL-1001", "Кабель обновлённый", 999, 4, 120.5);
    check(warehouse.updateItem("EL-1001", updated, &error), "update item");
    check(warehouse.findItem("EL-1001")->quantity == 9, "update keeps quantity unchanged");
    check(warehouse.findItem("EL-1001")->name == "Кабель обновлённый", "update changes name");
    check(warehouse.findItem("EL-1001")->minStock == 4, "update changes minimum stock");

    Warehouse copy(warehouse);
    check(copy.itemCount() == warehouse.itemCount(), "copy constructor copies items");
    check(copy.operationCount() == warehouse.operationCount(), "copy constructor copies journal");
    check(copy.removeItem("EL-1001", &error), "remove item");
    check(copy.itemCount() == 0, "item removed from copy");
    check(warehouse.itemCount() == 1, "original is independent from copy");
    check(copy.operationCount() == warehouse.operationCount() + 1, "removal writes journal entry");
    check(copy.operations()[copy.operationCount() - 1].delta == -9, "removal logs negative delta");
}

// Функция testPersistence — проверяет сохранение и загрузку склада через CSV.
// Создаёт товары с разделителем ';' и кавычками в названиях, сохраняет склад,
// загружает его в новый объект и сверяет поля, число операций и комментарий.
// Затем пишет повреждённый файл: хорошая строка должна загрузиться, плохие — пропуститься,
// а error — получить предупреждение. В конце удаляет временные файлы.
void testPersistence() {
    const std::string itemsPath = "tests/tmp_items.csv";
    const std::string opsPath = "tests/tmp_operations.csv";
    std::remove(itemsPath.c_str());
    std::remove(opsPath.c_str());

    Warehouse source;
    std::string error;
    check(source.addItem(makeItem("A-1", "Товар; с разделителем", 12, 3, 99.9), &error), "add A-1");
    check(source.addItem(makeItem("B-2", "Товар \"в кавычках\"", 0, 2, 15.25), &error), "add B-2");
    check(source.addItem(makeItem("C-7", "Дорогой товар", 4, 2, 11490.5), &error), "add C-7");
    check(source.receive("A-1", 3, "Партия; смена \"1\"", &error), "receive with special chars");
    check(source.save(itemsPath, opsPath, &error), "save warehouse: " + error);

    Warehouse loaded;
    check(loaded.load(itemsPath, opsPath, &error), "load warehouse: " + error);
    check(error.empty(), "load has no warnings");
    check(loaded.itemCount() == 3, "loaded item count");
    const Item* costly = loaded.findItem("C-7");
    check(costly != nullptr && std::fabs(costly->price - 11490.5) < 0.001,
          "loaded price with thousands separator");
    check(loaded.operationCount() == source.operationCount(), "loaded operation count");
    const Item* first = loaded.findItem("A-1");
    check(first != nullptr && first->name == "Товар; с разделителем" && first->quantity == 15,
          "loaded item fields with semicolon");
    const Item* second = loaded.findItem("B-2");
    check(second != nullptr && second->name == "Товар \"в кавычках\"" && second->quantity == 0,
          "loaded item fields with quotes");
    check(loaded.lowStockCount() == 1, "low stock includes zero quantity");
    check(loaded.operations()[loaded.operationCount() - 1].note == "Партия; смена \"1\"",
          "loaded note with special chars");

    // Corrupted file: valid rows must load, broken rows must be skipped with a warning.
    std::ofstream broken(itemsPath.c_str(), std::ios::binary | std::ios::trunc);
    broken << "code;name;category;unit;quantity;minStock;price\r\n";
    broken << "C-3;Корректный товар;Категория;шт;5;2;10,50\r\n";
    broken << "D-4;Плохое количество;Категория;шт;abc;2;10,50\r\n";
    broken << "E-5;Слишком мало полей;Категория\r\n";
    broken.close();
    Warehouse partial;
    check(partial.load(itemsPath, opsPath, &error), "load corrupted file returns true");
    check(partial.itemCount() == 1, "valid row loaded from corrupted file");
    check(!error.empty(), "corrupted file produces warning");

    std::remove(itemsPath.c_str());
    std::remove(opsPath.c_str());
}

// Функция testDemoAndReports — проверяет демо-данные и построение отчётов.
// Загружает демо-склад и сверяет число товаров (14), операций (25) и дефицитных позиций (4),
// а также остатки EL-1001, EL-1003 и SZ-5001. Потом строит три текстовых отчёта и CSV,
// ищет в них ключевые строки и сохраняет отчёт об остатках в reports/.
void testDemoAndReports() {
    Warehouse demo;
    demo.seedDemoData();
    check(demo.itemCount() == 14, "demo has 14 items");
    check(demo.operationCount() == 25, "demo has 25 operations");
    check(demo.lowStockCount() == 4, "demo has 4 low-stock items");
    check(demo.findItem("EL-1001")->quantity == 420, "demo final stock EL-1001");
    check(demo.findItem("EL-1003")->quantity == 240, "demo final stock EL-1003");
    check(demo.findItem("SZ-5001")->quantity == 18, "demo final stock SZ-5001");
    check(demo.totalValue() > 0.0, "demo total value is positive");

    std::string generatedAt = "20.12.2026 18:00";
    std::string stock = buildReportText(REPORT_STOCK, demo, generatedAt);
    std::string low = buildReportText(REPORT_LOW_STOCK, demo, generatedAt);
    std::string ops = buildReportText(REPORT_OPERATIONS, demo, generatedAt);
    check(stock.find("ОТЧЁТ ОБ ОСТАТКАХ") != std::string::npos, "stock report title");
    check(stock.find("EL-1001") != std::string::npos, "stock report contains item");
    check(low.find("Щит распределительный") != std::string::npos, "low stock report contains low item");
    check(low.find("EL-1001") == std::string::npos, "low stock report excludes normal item");
    check(ops.find("Инвентаризация") != std::string::npos, "operations report contains inventory");
    check(buildReportCsv(REPORT_STOCK, demo).find("Артикул;Наименование") != std::string::npos,
          "stock CSV header");

    std::string savedPath;
    std::string error;
    check(saveReportFile(REPORT_STOCK, false, demo, generatedAt, "reports", savedPath, error),
          "save stock report: " + error);
    check(savedPath == "reports/stock_report.txt", "saved report path");
    std::remove(savedPath.c_str());
}

}  // namespace

// Функция main — главная функция консольных тестов логики.
// По очереди запускает четыре набора проверок. Если failures == 0,
// печатает "ALL TESTS PASSED" и возвращает 0. Иначе печатает число ошибок
// и возвращает 1 — это сигнал сбоя для сборки.
int main() {
    testParsers();
    testWarehouseOperations();
    testPersistence();
    testDemoAndReports();
    if (failures == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << failures << " TEST(S) FAILED\n";
    return 1;
}
