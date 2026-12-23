#include "Warehouse.h"

#include "Utils.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {

// Функция setError — записывает текст ошибки в строку, переданную по указателю.
// Если указатель равен nullptr, ничего не делает: это позволяет вызывать методы
// склада и с текстом ошибки, и без него.
void setError(std::string* error, const std::string& text) {
    if (error != nullptr) {
        *error = text;
    }
}

// Функция stripBom — удаляет из начала строки метку UTF-8 BOM (байты EF BB BF).
// Некоторые редакторы записывают BOM в начало CSV-файла, и без удаления
// первый столбец читался бы с лишними символами.
std::string stripBom(const std::string& line) {
    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) {
        return line.substr(3);
    }
    return line;
}

// Функция writeFileAtomically — безопасно записывает данные в файл через временный файл.
// Сначала содержимое пишется в файл с расширением .tmp. Если запись прошла успешно,
// старый файл удаляется, а временный переименовывается в основной. При сбое
// временный файл удаляется, а прежние данные остаются нетронутыми.
bool writeFileAtomically(const std::string& path, const std::string& content, std::string* error) {
    std::string tempPath = path + ".tmp";
    std::ofstream out(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) {
        setError(error, "Не удалось открыть файл для записи: " + path);
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.flush();
    bool ok = static_cast<bool>(out);
    out.close();
    if (!ok) {
        setError(error, "Не удалось записать данные в файл: " + path);
        std::remove(tempPath.c_str());
        return false;
    }
    std::remove(path.c_str());
    if (std::rename(tempPath.c_str(), path.c_str()) != 0) {
        setError(error, "Не удалось заменить файл данных: " + path);
        std::remove(tempPath.c_str());
        return false;
    }
    return true;
}

// Функция defaultNote — возвращает комментарий пользователя без лишних пробелов.
// Если пользователь комментарий не ввёл, подставляется запасной текст (fallback),
// чтобы запись журнала не оставалась с пустым комментарием.
std::string defaultNote(const std::string& note, const std::string& fallback) {
    std::string cleaned = trim(note);
    return cleaned.empty() ? fallback : cleaned;
}

}  // namespace

// Конструктор по умолчанию — создаёт пустой склад.
// Массивы ещё не выделены (указатели nullptr), счётчики равны нулю,
// номер следующей операции — 1.
Warehouse::Warehouse()
    : items_(nullptr),
      itemCount_(0),
      itemCapacity_(0),
      operations_(nullptr),
      operationCount_(0),
      operationCapacity_(0),
      nextOperationId_(1) {}

// Конструктор копирования — создаёт копию склада.
// Память под массивы выделяется заново, чтобы два объекта не ссылались на один буфер:
// иначе при удалении одного объекта второй остался бы с «висячим» указателем.
Warehouse::Warehouse(const Warehouse& other)
    : items_(nullptr),
      itemCount_(0),
      itemCapacity_(0),
      operations_(nullptr),
      operationCount_(0),
      operationCapacity_(0),
      nextOperationId_(1) {
    *this = other;
}

// Оператор присваивания — копирует номенклатуру, журнал и счётчик операций из другого склада.
// Проверяет самоприсваивание (this == &other), освобождает старые массивы
// и выделяет новые точно по размеру копии.
Warehouse& Warehouse::operator=(const Warehouse& other) {
    if (this == &other) {
        return *this;
    }
    clear();
    if (other.itemCount_ > 0) {
        items_ = new Item[other.itemCount_];
        itemCapacity_ = other.itemCount_;
        for (int i = 0; i < other.itemCount_; ++i) {
            items_[i] = other.items_[i];
        }
        itemCount_ = other.itemCount_;
    }
    if (other.operationCount_ > 0) {
        operations_ = new Operation[other.operationCount_];
        operationCapacity_ = other.operationCount_;
        for (int i = 0; i < other.operationCount_; ++i) {
            operations_[i] = other.operations_[i];
        }
        operationCount_ = other.operationCount_;
    }
    nextOperationId_ = other.nextOperationId_;
    return *this;
}

// Деструктор — освобождает память динамических массивов через delete[].
// Вызывается автоматически при уничтожении объекта склада.
Warehouse::~Warehouse() {
    clear();
}

// Метод clear — полностью очищает склад: освобождает массивы, обнуляет счётчики
// и сбрасывает номер следующей операции. Вызывается перед загрузкой данных.
void Warehouse::clear() {
    delete[] items_;
    items_ = nullptr;
    itemCount_ = 0;
    itemCapacity_ = 0;
    delete[] operations_;
    operations_ = nullptr;
    operationCount_ = 0;
    operationCapacity_ = 0;
    nextOperationId_ = 1;
}

// Метод itemCount — возвращает текущее количество позиций номенклатуры.
int Warehouse::itemCount() const {
    return itemCount_;
}

// Метод items — возвращает указатель на массив позиций номенклатуры для чтения.
// Интерфейс и отчёты перебирают массив по индексам от 0 до itemCount() - 1.
const Item* Warehouse::items() const {
    return items_;
}

// Метод operationCount — возвращает количество записей в журнале операций.
int Warehouse::operationCount() const {
    return operationCount_;
}

// Метод operations — возвращает указатель на массив записей журнала для чтения.
const Operation* Warehouse::operations() const {
    return operations_;
}

// Метод findItemIndex — ищет позицию по артикулу (без учёта регистра и пробелов).
// Возвращает индекс элемента в массиве или -1, если товар не найден.
// Поиск последовательный: позиций немного (до 5000), массив хранится компактно.
int Warehouse::findItemIndex(const std::string& code) const {
    std::string normalized = normalizeItemCode(code);
    for (int i = 0; i < itemCount_; ++i) {
        if (items_[i].code == normalized) {
            return i;
        }
    }
    return -1;
}

// Метод findItem — возвращает указатель на карточку товара по артикулу
// или nullptr, если такой позиции нет.
const Item* Warehouse::findItem(const std::string& code) const {
    int index = findItemIndex(code);
    return index >= 0 ? &items_[index] : nullptr;
}

// Метод ensureItemCapacity — проверяет, что массив позиций вместит needed элементов.
// Если места не хватает, выделяется новый массив в два раза больше, данные копируются,
// старый массив освобождается через delete[]. Размер ограничен константой kMaxItems.
void Warehouse::ensureItemCapacity(int needed) {
    if (needed <= itemCapacity_) {
        return;
    }
    int newCapacity = itemCapacity_ == 0 ? 16 : itemCapacity_ * 2;
    while (newCapacity < needed) {
        newCapacity *= 2;
    }
    if (newCapacity > kMaxItems) {
        newCapacity = kMaxItems;
    }
    Item* next = new Item[newCapacity];
    for (int i = 0; i < itemCount_; ++i) {
        next[i] = items_[i];
    }
    delete[] items_;
    items_ = next;
    itemCapacity_ = newCapacity;
}

// Метод ensureOperationCapacity — то же самое для массива журнала операций.
// Начальная ёмкость — 32 записи, затем удваивается до kMaxOperations.
void Warehouse::ensureOperationCapacity(int needed) {
    if (needed <= operationCapacity_) {
        return;
    }
    int newCapacity = operationCapacity_ == 0 ? 32 : operationCapacity_ * 2;
    while (newCapacity < needed) {
        newCapacity *= 2;
    }
    if (newCapacity > kMaxOperations) {
        newCapacity = kMaxOperations;
    }
    Operation* next = new Operation[newCapacity];
    for (int i = 0; i < operationCount_; ++i) {
        next[i] = operations_[i];
    }
    delete[] operations_;
    operations_ = next;
    operationCapacity_ = newCapacity;
}

// Метод appendOperationAt — добавляет запись в журнал с указанной датой и временем.
// Используется там, где время известно (загрузка из файла, демонстрационные данные).
// Если журнал заполнен до предела, самая старая запись удаляется сдвигом массива.
void Warehouse::appendOperationAt(const std::string& dateTime, const std::string& type,
                                  const std::string& code, const std::string& name, int delta,
                                  int beforeQty, int afterQty, const std::string& note) {
    if (operationCount_ >= kMaxOperations) {
        for (int i = 1; i < operationCount_; ++i) {
            operations_[i - 1] = operations_[i];
        }
        --operationCount_;
    }
    ensureOperationCapacity(operationCount_ + 1);
    Operation op;
    op.id = nextOperationId_++;
    op.dateTime = dateTime;
    op.type = type;
    op.itemCode = code;
    op.itemName = name;
    op.delta = delta;
    op.beforeQty = beforeQty;
    op.afterQty = afterQty;
    op.note = note;
    operations_[operationCount_++] = op;
}

// Метод appendOperation — добавляет запись в журнал с текущими датой и временем.
// Просто вызывает appendOperationAt и подставляет текущий момент времени.
void Warehouse::appendOperation(const std::string& type, const std::string& code,
                                const std::string& name, int delta, int beforeQty, int afterQty,
                                const std::string& note) {
    appendOperationAt(currentDateTime(), type, code, name, delta, beforeQty, afterQty, note);
}

// Метод addItem — добавляет новую позицию номенклатуры.
// Порядок работы: проверка предела количества позиций, очистка полей от лишних пробелов,
// проверка корректности через validateItem, проверка уникальности артикула.
// Затем позиция добавляется в массив, а в журнал пишется операция «Добавление».
bool Warehouse::addItem(const Item& item, std::string* error) {
    if (error != nullptr) error->clear();
    if (itemCount_ >= kMaxItems) {
        setError(error, "Достигнут предел количества позиций номенклатуры.");
        return false;
    }
    Item stored = item;
    stored.code = normalizeItemCode(stored.code);
    stored.name = trim(stored.name);
    stored.category = trim(stored.category);
    stored.unit = trim(stored.unit);
    std::string validationError;
    if (!validateItem(stored, &validationError)) {
        setError(error, validationError);
        return false;
    }
    if (findItemIndex(stored.code) >= 0) {
        setError(error, "Товар с артикулом " + stored.code + " уже есть в номенклатуре.");
        return false;
    }
    ensureItemCapacity(itemCount_ + 1);
    items_[itemCount_++] = stored;
    appendOperation("Добавление", stored.code, stored.name, stored.quantity, 0, stored.quantity,
                    "Первичный ввод позиции");
    return true;
}

// Метод updateItem — изменяет карточку существующей позиции.
// Артикул и остаток остаются прежними (остаток меняют только операции),
// остальные поля очищаются от пробелов и проверяются. Если хотя бы одно поле
// изменилось, в журнал добавляется запись «Редактирование».
bool Warehouse::updateItem(const std::string& code, const Item& updated, std::string* error) {
    if (error != nullptr) error->clear();
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    Item stored = updated;
    stored.code = items_[index].code;
    stored.quantity = items_[index].quantity;
    stored.name = trim(stored.name);
    stored.category = trim(stored.category);
    stored.unit = trim(stored.unit);
    std::string validationError;
    if (!validateItem(stored, &validationError)) {
        setError(error, validationError);
        return false;
    }
    bool changed = stored.name != items_[index].name || stored.category != items_[index].category ||
                   stored.unit != items_[index].unit || stored.minStock != items_[index].minStock ||
                   std::fabs(stored.price - items_[index].price) > 0.0001;
    items_[index] = stored;
    if (changed) {
        appendOperation("Редактирование", stored.code, stored.name, 0, stored.quantity, stored.quantity,
                        "Изменение карточки позиции");
    }
    return true;
}

// Метод removeItem — удаляет позицию из номенклатуры по артикулу.
// Перед удалением в журнал пишется операция «Удаление» с текущим остатком,
// затем элементы массива сдвигаются влево, чтобы в массиве не осталось пропуска.
bool Warehouse::removeItem(const std::string& code, std::string* error) {
    if (error != nullptr) error->clear();
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    Item removed = items_[index];
    appendOperation("Удаление", removed.code, removed.name, -removed.quantity, removed.quantity, 0,
                    "Позиция исключена из номенклатуры");
    for (int i = index + 1; i < itemCount_; ++i) {
        items_[i - 1] = items_[i];
    }
    --itemCount_;
    return true;
}

// Метод receive — оформляет приход товара на склад (увеличение остатка).
// Проверяет: количество положительное и не больше предела, товар есть в номенклатуре,
// итоговый остаток не превысит допустимый максимум.
// При успехе обновляет остаток и записывает в журнал операцию «Приход».
bool Warehouse::receive(const std::string& code, int quantity, const std::string& note,
                        std::string* error) {
    if (error != nullptr) error->clear();
    if (quantity <= 0) {
        setError(error, "Количество для прихода должно быть больше нуля.");
        return false;
    }
    if (quantity > kMaxQuantity) {
        setError(error, "Количество превышает допустимый предел.");
        return false;
    }
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    if (items_[index].quantity > kMaxQuantity - quantity) {
        setError(error, "Итоговый остаток превысит допустимый предел.");
        return false;
    }
    int before = items_[index].quantity;
    int after = before + quantity;
    items_[index].quantity = after;
    appendOperation("Приход", items_[index].code, items_[index].name, quantity, before, after,
                    defaultNote(note, "Поступление на склад"));
    return true;
}

// Метод issue — оформляет расход товара со склада (уменьшение остатка).
// Проверяет, что количество положительное, товар существует и на складе
// достаточно единиц для списания. Если не хватает — сообщает, сколько доступно.
// При успехе уменьшает остаток и записывает в журнал операцию «Расход».
bool Warehouse::issue(const std::string& code, int quantity, const std::string& note,
                      std::string* error) {
    if (error != nullptr) error->clear();
    if (quantity <= 0) {
        setError(error, "Количество для расхода должно быть больше нуля.");
        return false;
    }
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    if (quantity > items_[index].quantity) {
        setError(error, "Недостаточно товара на складе. Доступно: " +
                            formatInt(items_[index].quantity) + " " + items_[index].unit + ".");
        return false;
    }
    int before = items_[index].quantity;
    int after = before - quantity;
    items_[index].quantity = after;
    appendOperation("Расход", items_[index].code, items_[index].name, -quantity, before, after,
                    defaultNote(note, "Списание со склада"));
    return true;
}

// Метод inventory — проводит инвентаризацию: пересчёт фактического остатка.
// Пользователь вводит реальное количество, программа вычисляет разницу
// с учётным остатком, записывает новое количество и добавляет в журнал
// запись «Инвентаризация» (недостача — со знаком минус, излишек — со знаком плюс).
bool Warehouse::inventory(const std::string& code, int actualQuantity, const std::string& note,
                          std::string* error) {
    if (error != nullptr) error->clear();
    if (actualQuantity < 0 || actualQuantity > kMaxQuantity) {
        setError(error, "Фактический остаток должен быть целым числом от 0 до 100 000 000.");
        return false;
    }
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    int before = items_[index].quantity;
    int delta = actualQuantity - before;
    items_[index].quantity = actualQuantity;
    appendOperation("Инвентаризация", items_[index].code, items_[index].name, delta, before,
                    actualQuantity, defaultNote(note, "Пересчёт фактического остатка"));
    return true;
}

// Метод totalValue — считает общую стоимость запасов: сумму (остаток × цена) по всем позициям.
// Используется на главной странице и в отчётах.
double Warehouse::totalValue() const {
    double total = 0.0;
    for (int i = 0; i < itemCount_; ++i) {
        total += static_cast<double>(items_[i].quantity) * items_[i].price;
    }
    return total;
}

// Метод totalQuantity — считает суммарный остаток по всем позициям в единицах.
// Сумма ограничена значением 1 000 000 000, чтобы не переполнить тип int.
int Warehouse::totalQuantity() const {
    long long total = 0;
    for (int i = 0; i < itemCount_; ++i) {
        total += items_[i].quantity;
    }
    return total > 1000000000LL ? 1000000000 : static_cast<int>(total);
}

// Метод lowStockCount — считает количество позиций, требующих пополнения:
// остаток ниже минимального или равен нулю.
int Warehouse::lowStockCount() const {
    int count = 0;
    for (int i = 0; i < itemCount_; ++i) {
        if (items_[i].quantity < items_[i].minStock || items_[i].quantity == 0) {
            ++count;
        }
    }
    return count;
}

// Метод save — сохраняет номенклатуру и журнал операций в два CSV-файла.
// В начало каждого файла записывается BOM, чтобы Excel правильно показал русский текст.
// Поля экранируются через csvEscape, цена записывается без пробелов-разделителей.
// Запись идёт через writeFileAtomically, чтобы не потерять данные при сбое.
bool Warehouse::save(const std::string& itemsPath, const std::string& operationsPath,
                     std::string* error) const {
    if (error != nullptr) error->clear();
    std::ostringstream itemsOut;
    itemsOut << "\xEF\xBB\xBF";
    itemsOut << "code;name;category;unit;quantity;minStock;price\r\n";
    for (int i = 0; i < itemCount_; ++i) {
        const Item& item = items_[i];
        itemsOut << csvEscape(item.code) << ';' << csvEscape(item.name) << ';'
                 << csvEscape(item.category) << ';' << csvEscape(item.unit) << ';'
                 << item.quantity << ';' << item.minStock << ';' << formatPlainNumber(item.price, 2)
                 << "\r\n";
    }
    std::ostringstream opsOut;
    opsOut << "\xEF\xBB\xBF";
    opsOut << "id;dateTime;type;itemCode;itemName;delta;beforeQty;afterQty;note\r\n";
    for (int i = 0; i < operationCount_; ++i) {
        const Operation& op = operations_[i];
        opsOut << op.id << ';' << csvEscape(op.dateTime) << ';' << csvEscape(op.type) << ';'
               << csvEscape(op.itemCode) << ';' << csvEscape(op.itemName) << ';' << op.delta << ';'
               << op.beforeQty << ';' << op.afterQty << ';' << csvEscape(op.note) << "\r\n";
    }
    if (!writeFileAtomically(itemsPath, itemsOut.str(), error)) {
        return false;
    }
    if (!writeFileAtomically(operationsPath, opsOut.str(), error)) {
        return false;
    }
    return true;
}

// Метод load — загружает номенклатуру и журнал операций из двух CSV-файлов.
// Сначала читается файл номенклатуры, затем журнал (отсутствие файла журнала — не ошибка).
// Повреждённые строки пропускаются, их количество возвращается как предупреждение в error.
// После загрузки номер следующей операции берётся больше максимального номера из журнала.
bool Warehouse::load(const std::string& itemsPath, const std::string& operationsPath,
                     std::string* error) {
    if (error != nullptr) error->clear();
    std::ifstream itemsIn(itemsPath.c_str(), std::ios::binary);
    if (!itemsIn) {
        setError(error, "Не удалось открыть файл номенклатуры: " + itemsPath);
        return false;
    }
    clear();
    int skipped = 0;
    bool firstLine = true;
    std::string line;
    while (std::getline(itemsIn, line)) {
        if (firstLine) {
            line = stripBom(line);
            firstLine = false;
        }
        if (trim(line).empty()) {
            continue;
        }
        std::string fields[7];
        int fieldCount = 0;
        if (!parseCsvLine(line, fields, 7, fieldCount) || fieldCount != 7) {
            ++skipped;
            continue;
        }
        if (toLowerAscii(trim(fields[0])) == "code") {
            continue;
        }
        Item item;
        item.code = normalizeItemCode(fields[0]);
        item.name = trim(fields[1]);
        item.category = trim(fields[2]);
        item.unit = trim(fields[3]);
        int quantity = 0;
        int minStock = 0;
        double price = 0.0;
        if (!parseNonNegativeInt(fields[4], quantity) || !parseNonNegativeInt(fields[5], minStock) ||
            !parseNonNegativeDouble(fields[6], price)) {
            ++skipped;
            continue;
        }
        item.quantity = quantity;
        item.minStock = minStock;
        item.price = price;
        std::string validationError;
        if (!validateItem(item, &validationError) || findItemIndex(item.code) >= 0 ||
            itemCount_ >= kMaxItems) {
            ++skipped;
            continue;
        }
        ensureItemCapacity(itemCount_ + 1);
        items_[itemCount_++] = item;
    }
    itemsIn.close();

    std::ifstream opsIn(operationsPath.c_str(), std::ios::binary);
    if (opsIn) {
        firstLine = true;
        while (std::getline(opsIn, line)) {
            if (firstLine) {
                line = stripBom(line);
                firstLine = false;
            }
            if (trim(line).empty()) {
                continue;
            }
            std::string fields[9];
            int fieldCount = 0;
            if (!parseCsvLine(line, fields, 9, fieldCount) || fieldCount != 9) {
                ++skipped;
                continue;
            }
            if (toLowerAscii(trim(fields[0])) == "id") {
                continue;
            }
            int id = 0;
            int delta = 0;
            int beforeQty = 0;
            int afterQty = 0;
            if (!parseSignedInt(fields[0], id) || id <= 0 || !parseSignedInt(fields[5], delta) ||
                !parseNonNegativeInt(fields[6], beforeQty) ||
                !parseNonNegativeInt(fields[7], afterQty) || trim(fields[1]).empty() ||
                trim(fields[2]).empty() || trim(fields[3]).empty() || trim(fields[4]).empty()) {
                ++skipped;
                continue;
            }
            if (operationCount_ >= kMaxOperations) {
                ++skipped;
                continue;
            }
            ensureOperationCapacity(operationCount_ + 1);
            Operation op;
            op.id = id;
            op.dateTime = trim(fields[1]);
            op.type = trim(fields[2]);
            op.itemCode = normalizeItemCode(fields[3]);
            op.itemName = trim(fields[4]);
            op.delta = delta;
            op.beforeQty = beforeQty;
            op.afterQty = afterQty;
            op.note = trim(fields[8]);
            operations_[operationCount_++] = op;
            if (op.id >= nextOperationId_) {
                nextOperationId_ = op.id + 1;
            }
        }
        opsIn.close();
    }
    if (skipped > 0) {
        setError(error, "Часть строк в файле данных повреждена и была пропущена: " +
                            formatInt(skipped) + ". Проверьте журнал операций и остатки.");
    }
    return true;
}

// Метод seedDemoData — заполняет склад демонстрационными данными при первом запуске.
// Создаёт 14 позиций номенклатуры и 11 операций (приходы, расходы, инвентаризации)
// с датами за последние три недели, чтобы на экранах были осмысленные таблицы и диаграммы.
void Warehouse::seedDemoData() {
    clear();
    Item demo[] = {
        {"EL-1001", "Кабель ВВГнг-LS 3×2,5", "Кабельная продукция", "м", 300, 150, 128.50},
        {"EL-1002", "Автоматический выключатель ВА47-29 16А", "Электротехника", "шт", 110, 40, 189.00},
        {"EL-1003", "Розетка РС16-42 белая", "Электротехника", "шт", 243, 100, 112.00},
        {"EL-1004", "Кабель UTP-6, 305 м", "Кабельная продукция", "упак", 10, 8, 1490.00},
        {"EL-1005", "Щит распределительный ЩРН-24", "Электротехника", "шт", 6, 10, 3650.00},
        {"KR-2001", "Саморез кровельный 4,8×35", "Крепёж", "упак", 28, 20, 245.00},
        {"KR-2002", "Дюбель-гвоздь 6×40", "Крепёж", "упак", 12, 25, 165.00},
        {"KR-2003", "Анкер клиновой 10×100", "Крепёж", "шт", 150, 50, 38.50},
        {"IN-3001", "Перфоратор SDS-Plus 800 Вт", "Инструменты", "шт", 4, 2, 11490.00},
        {"IN-3002", "Шуруповёрт аккумуляторный 18 В", "Инструменты", "шт", 7, 3, 8290.00},
        {"RM-4001", "Перчатки нитриловые, 100 шт.", "Расходные материалы", "упак", 40, 30, 790.00},
        {"RM-4002", "Изолента ПВХ 19 мм × 20 м", "Расходные материалы", "шт", 5, 12, 84.00},
        {"SZ-5001", "Каска защитная белая", "Средства защиты", "шт", 12, 8, 640.00},
        {"SZ-5002", "Очки защитные прозрачные", "Средства защиты", "шт", 22, 15, 315.00},
    };
    const int demoCount = static_cast<int>(sizeof(demo) / sizeof(demo[0]));
    for (int i = 0; i < demoCount; ++i) {
        ensureItemCapacity(itemCount_ + 1);
        items_[itemCount_++] = demo[i];
        appendOperationAt(dateTimeDaysAgo(20 - i / 2, 9 + (i % 8), (i * 7) % 60), "Добавление",
                          demo[i].code, demo[i].name, demo[i].quantity, 0, demo[i].quantity,
                          "Первичный ввод позиции");
    }

    struct SeedOperation {
        const char* code;
        const char* type;
        int delta;
        const char* note;
        int daysAgo;
        int hour;
        int minute;
    };
    const SeedOperation seedOps[] = {
        {"EL-1001", "Приход", 180, "Поставка от ООО «ЭлектроСнаб»", 12, 10, 15},
        {"KR-2001", "Приход", 30, "Поставка крепежа", 11, 11, 40},
        {"EL-1002", "Расход", -24, "Выдача на объект № 4", 10, 14, 5},
        {"EL-1004", "Приход", 4, "Поставка кабельной продукции", 9, 9, 30},
        {"RM-4001", "Расход", -14, "Выдача бригаде монтажников", 8, 16, 20},
        {"KR-2003", "Расход", -20, "Выдача на объект № 2", 7, 9, 50},
        {"SZ-5002", "Приход", 10, "Поставка средств защиты", 6, 12, 10},
        {"EL-1003", "Инвентаризация", -3, "Плановая инвентаризация: недостача 3 шт", 5, 17, 45},
        {"EL-1001", "Расход", -60, "Выдача на объект № 1", 4, 15, 30},
        {"IN-3002", "Инвентаризация", 0, "Контрольный пересчёт: расхождений нет", 2, 10, 5},
        {"SZ-5001", "Приход", 6, "Пополнение запаса касок", 1, 16, 40},
    };
    const int seedCount = static_cast<int>(sizeof(seedOps) / sizeof(seedOps[0]));
    for (int i = 0; i < seedCount; ++i) {
        int index = findItemIndex(seedOps[i].code);
        if (index < 0) {
            continue;
        }
        int before = items_[index].quantity;
        int after = before + seedOps[i].delta;
        if (after < 0) {
            after = 0;
        }
        items_[index].quantity = after;
        appendOperationAt(dateTimeDaysAgo(seedOps[i].daysAgo, seedOps[i].hour, seedOps[i].minute),
                          seedOps[i].type, items_[index].code, items_[index].name,
                          after - before, before, after, seedOps[i].note);
    }
}
