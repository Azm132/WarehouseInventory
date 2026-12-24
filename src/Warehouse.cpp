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
    // Проверяем, что указатель не пустой, и только тогда записываем текст.
    if (error != nullptr) {
        *error = text;
    }
}

// Функция stripBom — удаляет из начала строки метку UTF-8 BOM (байты EF BB BF).
// Некоторые редакторы записывают BOM в начало CSV-файла, и без удаления
// первый столбец читался бы с лишними символами.
std::string stripBom(const std::string& line) {
    // Проверяем, что строка начинается ровно с трёх байтов EF BB BF.
    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF) {
        // Возвращаем строку без первых трёх байтов.
        return line.substr(3);
    }
    // BOM нет — возвращаем строку как есть.
    return line;
}

// Функция writeFileAtomically — безопасно записывает данные в файл через временный файл.
// Сначала содержимое пишется в файл с расширением .tmp. Если запись прошла успешно,
// старый файл удаляется, а временный переименовывается в основной. При сбое
// временный файл удаляется, а прежние данные остаются нетронутыми.
bool writeFileAtomically(const std::string& path, const std::string& content, std::string* error) {
    // Временный файл называется так же, но с расширением .tmp.
    std::string tempPath = path + ".tmp";
    // Открываем временный файл на запись в двоичном режиме, старое содержимое обрезаем.
    std::ofstream out(tempPath.c_str(), std::ios::binary | std::ios::trunc);
    // Если файл не открылся — записываем ошибку и выходим.
    if (!out) {
        setError(error, "Не удалось открыть файл для записи: " + path);
        return false;
    }
    // Записываем все данные разом.
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    // Сбрасываем буфер, чтобы данные попали на диск.
    out.flush();
    // Запоминаем, прошла ли запись без ошибок.
    bool ok = static_cast<bool>(out);
    out.close();
    // Если запись не удалась — удаляем временный файл, старые данные не тронуты.
    if (!ok) {
        setError(error, "Не удалось записать данные в файл: " + path);
        std::remove(tempPath.c_str());
        return false;
    }
    // Удаляем старый файл данных...
    std::remove(path.c_str());
    // ...и переименовываем временный файл в основной. Если rename не удался — ошибка.
    if (std::rename(tempPath.c_str(), path.c_str()) != 0) {
        setError(error, "Не удалось заменить файл данных: " + path);
        std::remove(tempPath.c_str());
        return false;
    }
    // Всё прошло успешно.
    return true;
}

// Функция defaultNote — возвращает комментарий пользователя без лишних пробелов.
// Если пользователь комментарий не ввёл, подставляется запасной текст (fallback),
// чтобы запись журнала не оставалась с пустым комментарием.
std::string defaultNote(const std::string& note, const std::string& fallback) {
    // Убираем пробелы по краям комментария.
    std::string cleaned = trim(note);
    // Если строка пустая — возвращаем fallback, иначе — очищенный комментарий.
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
    // Сначала делаем объект пустым (см. список инициализации), затем копируем поля через оператор =.
    *this = other;
}

// Оператор присваивания — копирует номенклатуру, журнал и счётчик операций из другого склада.
// Проверяет самоприсваивание (this == &other), освобождает старые массивы
// и выделяет новые точно по размеру копии.
Warehouse& Warehouse::operator=(const Warehouse& other) {
    // Присваивание объекта самому себе (a = a) — ничего делать не нужно.
    if (this == &other) {
        return *this;
    }
    // Освобождаем свои массивы и обнуляем счётчики.
    clear();
    // Если в другом складе есть позиции — выделяем массив ровно по их числу.
    if (other.itemCount_ > 0) {
        items_ = new Item[other.itemCount_];
        itemCapacity_ = other.itemCount_;
        // Копируем каждую позицию по очереди.
        for (int i = 0; i < other.itemCount_; ++i) {
            items_[i] = other.items_[i];
        }
        itemCount_ = other.itemCount_;
    }
    // То же самое для журнала операций.
    if (other.operationCount_ > 0) {
        operations_ = new Operation[other.operationCount_];
        operationCapacity_ = other.operationCount_;
        for (int i = 0; i < other.operationCount_; ++i) {
            operations_[i] = other.operations_[i];
        }
        operationCount_ = other.operationCount_;
    }
    // Переносим номер следующей операции.
    nextOperationId_ = other.nextOperationId_;
    // Возвращаем ссылку на себя, чтобы можно было писать a = b = c.
    return *this;
}

// Деструктор — освобождает память динамических массивов через delete[].
// Вызывается автоматически при уничтожении объекта склада.
Warehouse::~Warehouse() {
    // clear() удаляет оба массива и обнуляет счётчики.
    clear();
}

// Метод clear — полностью очищает склад: освобождает массивы, обнуляет счётчики
// и сбрасывает номер следующей операции. Вызывается перед загрузкой данных.
void Warehouse::clear() {
    // Освобождаем массив позиций и сбрасываем указатель и счётчики.
    delete[] items_;
    items_ = nullptr;
    itemCount_ = 0;
    itemCapacity_ = 0;
    // Освобождаем массив журнала и сбрасываем указатель и счётчики.
    delete[] operations_;
    operations_ = nullptr;
    operationCount_ = 0;
    operationCapacity_ = 0;
    // Нумерация операций начинается заново с 1.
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
    // Приводим искомый артикул к тому же виду, в каком он хранится в массиве.
    std::string normalized = normalizeItemCode(code);
    // Перебираем позиции от начала до конца.
    for (int i = 0; i < itemCount_; ++i) {
        // Нашли совпадение — возвращаем индекс.
        if (items_[i].code == normalized) {
            return i;
        }
    }
    // Не нашли — возвращаем -1.
    return -1;
}

// Метод findItem — возвращает указатель на карточку товара по артикулу
// или nullptr, если такой позиции нет.
const Item* Warehouse::findItem(const std::string& code) const {
    // Сначала ищем индекс позиции.
    int index = findItemIndex(code);
    // Если индекс не отрицательный — возвращаем адрес элемента, иначе nullptr.
    return index >= 0 ? &items_[index] : nullptr;
}

// Метод ensureItemCapacity — проверяет, что массив позиций вместит needed элементов.
// Если места не хватает, выделяется новый массив в два раза больше, данные копируются,
// старый массив освобождается через delete[]. Размер ограничен константой kMaxItems.
void Warehouse::ensureItemCapacity(int needed) {
    // Места уже достаточно — ничего не делаем.
    if (needed <= itemCapacity_) {
        return;
    }
    // Новая ёмкость: для пустого массива 16, иначе удваиваем старую.
    int newCapacity = itemCapacity_ == 0 ? 16 : itemCapacity_ * 2;
    // Удваиваем, пока ёмкость не станет достаточной для needed элементов.
    while (newCapacity < needed) {
        newCapacity *= 2;
    }
    // Свыше предела kMaxItems не растём.
    if (newCapacity > kMaxItems) {
        newCapacity = kMaxItems;
    }
    // Выделяем новый массив и копируем в него все существующие позиции.
    Item* next = new Item[newCapacity];
    for (int i = 0; i < itemCount_; ++i) {
        next[i] = items_[i];
    }
    // Старый массив освобождаем, указатель и ёмкость обновляем.
    delete[] items_;
    items_ = next;
    itemCapacity_ = newCapacity;
}

// Метод ensureOperationCapacity — то же самое для массива журнала операций.
// Начальная ёмкость — 32 записи, затем удваивается до kMaxOperations.
void Warehouse::ensureOperationCapacity(int needed) {
    // Места уже достаточно — выходим.
    if (needed <= operationCapacity_) {
        return;
    }
    // Новая ёмкость: для пустого массива 32, иначе удваиваем старую.
    int newCapacity = operationCapacity_ == 0 ? 32 : operationCapacity_ * 2;
    // Удваиваем, пока не хватит места.
    while (newCapacity < needed) {
        newCapacity *= 2;
    }
    // Не выходим за предел kMaxOperations.
    if (newCapacity > kMaxOperations) {
        newCapacity = kMaxOperations;
    }
    // Выделяем новый массив, копируем записи, удаляем старый.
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
    // Журнал заполнен до предела — сдвигаем все записи на одну влево,
    // чтобы самая старая (нулевая) пропала, и уменьшаем счётчик.
    if (operationCount_ >= kMaxOperations) {
        for (int i = 1; i < operationCount_; ++i) {
            operations_[i - 1] = operations_[i];
        }
        --operationCount_;
    }
    // Готовим место под новую запись.
    ensureOperationCapacity(operationCount_ + 1);
    // Заполняем структуру новой операции.
    Operation op;
    op.id = nextOperationId_++;  // выдаём очередной номер и сразу увеличиваем счётчик
    op.dateTime = dateTime;
    op.type = type;
    op.itemCode = code;
    op.itemName = name;
    op.delta = delta;
    op.beforeQty = beforeQty;
    op.afterQty = afterQty;
    op.note = note;
    // Кладём запись в конец массива и увеличиваем счётчик.
    operations_[operationCount_++] = op;
}

// Метод appendOperation — добавляет запись в журнал с текущими датой и временем.
// Просто вызывает appendOperationAt и подставляет текущий момент времени.
void Warehouse::appendOperation(const std::string& type, const std::string& code,
                                const std::string& name, int delta, int beforeQty, int afterQty,
                                const std::string& note) {
    // currentDateTime() возвращает текущие дату и время в формате ДД.ММ.ГГГГ ЧЧ:ММ.
    appendOperationAt(currentDateTime(), type, code, name, delta, beforeQty, afterQty, note);
}

// Метод addItem — добавляет новую позицию номенклатуры.
// Порядок работы: проверка предела количества позиций, очистка полей от лишних пробелов,
// проверка корректности через validateItem, проверка уникальности артикула.
// Затем позиция добавляется в массив, а в журнал пишется операция «Добавление».
bool Warehouse::addItem(const Item& item, std::string* error) {
    // Очищаем строку ошибки на случай, если её передали с прежним текстом.
    if (error != nullptr) error->clear();
    // Проверяем, что не достигнут предел количества позиций.
    if (itemCount_ >= kMaxItems) {
        setError(error, "Достигнут предел количества позиций номенклатуры.");
        return false;
    }
    // Делаем рабочую копию карточки, чтобы не менять исходные данные вызывающего кода.
    Item stored = item;
    // Нормализуем артикул и убираем лишние пробелы в текстовых полях.
    stored.code = normalizeItemCode(stored.code);
    stored.name = trim(stored.name);
    stored.category = trim(stored.category);
    stored.unit = trim(stored.unit);
    // Проверяем карточку на корректность; текст ошибки сохраняем в validationError.
    std::string validationError;
    if (!validateItem(stored, &validationError)) {
        setError(error, validationError);
        return false;
    }
    // Проверяем, что товара с таким артикулом ещё нет (артикул должен быть уникальным).
    if (findItemIndex(stored.code) >= 0) {
        setError(error, "Товар с артикулом " + stored.code + " уже есть в номенклатуре.");
        return false;
    }
    // Гарантируем место в массиве и добавляем карточку в конец.
    ensureItemCapacity(itemCount_ + 1);
    items_[itemCount_++] = stored;
    // Пишем в журнал операцию «Добавление»: остаток вырос с 0 до quantity.
    appendOperation("Добавление", stored.code, stored.name, stored.quantity, 0, stored.quantity,
                    "Первичный ввод позиции");
    // Операция выполнена успешно.
    return true;
}

// Метод updateItem — изменяет карточку существующей позиции.
// Артикул и остаток остаются прежними (остаток меняют только операции),
// остальные поля очищаются от пробелов и проверяются. Если хотя бы одно поле
// изменилось, в журнал добавляется запись «Редактирование».
bool Warehouse::updateItem(const std::string& code, const Item& updated, std::string* error) {
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Ищем позицию по артикулу.
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    // Готовим новую карточку: артикул и остаток берём из старой карточки, они не меняются.
    Item stored = updated;
    stored.code = items_[index].code;
    stored.quantity = items_[index].quantity;
    // Убираем лишние пробелы в текстовых полях.
    stored.name = trim(stored.name);
    stored.category = trim(stored.category);
    stored.unit = trim(stored.unit);
    // Проверяем поля карточки.
    std::string validationError;
    if (!validateItem(stored, &validationError)) {
        setError(error, validationError);
        return false;
    }
    // Сравниваем новую карточку со старой: изменилось ли хотя бы одно поле.
    // Цену сравниваем с маленьким допуском 0.0001, потому что дробные числа в памяти неточны.
    bool changed = stored.name != items_[index].name || stored.category != items_[index].category ||
                   stored.unit != items_[index].unit || stored.minStock != items_[index].minStock ||
                   std::fabs(stored.price - items_[index].price) > 0.0001;
    // Записываем новую карточку поверх старой.
    items_[index] = stored;
    // Если что-то изменилось — фиксируем это в журнале (остаток при этом не меняется).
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
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Ищем позицию по артикулу.
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    // Копируем карточку удаляемой позиции: после сдвига она исчезнет из массива.
    Item removed = items_[index];
    // Пишем в журнал операцию «Удаление»: остаток уменьшается до нуля.
    appendOperation("Удаление", removed.code, removed.name, -removed.quantity, removed.quantity, 0,
                    "Позиция исключена из номенклатуры");
    // Сдвигаем все элементы после удаляемого на одну позицию влево.
    for (int i = index + 1; i < itemCount_; ++i) {
        items_[i - 1] = items_[i];
    }
    // Уменьшаем количество позиций.
    --itemCount_;
    return true;
}

// Метод receive — оформляет приход товара на склад (увеличение остатка).
// Проверяет: количество положительное и не больше предела, товар есть в номенклатуре,
// итоговый остаток не превысит допустимый максимум.
// При успехе обновляет остаток и записывает в журнал операцию «Приход».
bool Warehouse::receive(const std::string& code, int quantity, const std::string& note,
                        std::string* error) {
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Количество должно быть больше нуля.
    if (quantity <= 0) {
        setError(error, "Количество для прихода должно быть больше нуля.");
        return false;
    }
    // Нельзя принять больше допустимого предела.
    if (quantity > kMaxQuantity) {
        setError(error, "Количество превышает допустимый предел.");
        return false;
    }
    // Ищем товар в номенклатуре.
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    // Проверяем, что новый остаток не переполнит допустимый максимум.
    // (Сравнение через вычитание защищает от переполнения int при сложении.)
    if (items_[index].quantity > kMaxQuantity - quantity) {
        setError(error, "Итоговый остаток превысит допустимый предел.");
        return false;
    }
    // Запоминаем остаток до операции и считаем новый.
    int before = items_[index].quantity;
    int after = before + quantity;
    items_[index].quantity = after;
    // Пишем операцию «Приход»: изменение положительное, комментарий — из формы или запасной.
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
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Количество должно быть больше нуля.
    if (quantity <= 0) {
        setError(error, "Количество для расхода должно быть больше нуля.");
        return false;
    }
    // Ищем товар в номенклатуре.
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    // На складе должно хватать товара. Если нет — пишем, сколько доступно.
    if (quantity > items_[index].quantity) {
        setError(error, "Недостаточно товара на складе. Доступно: " +
                            formatInt(items_[index].quantity) + " " + items_[index].unit + ".");
        return false;
    }
    // Запоминаем остаток до операции и считаем новый (уменьшаем).
    int before = items_[index].quantity;
    int after = before - quantity;
    items_[index].quantity = after;
    // Пишем операцию «Расход»: изменение отрицательное.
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
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Фактический остаток — целое число от 0 до 100 000 000.
    if (actualQuantity < 0 || actualQuantity > kMaxQuantity) {
        setError(error, "Фактический остаток должен быть целым числом от 0 до 100 000 000.");
        return false;
    }
    // Ищем товар в номенклатуре.
    int index = findItemIndex(code);
    if (index < 0) {
        setError(error, "Товар не найден в номенклатуре.");
        return false;
    }
    // Было — прежний учётный остаток; разница — фактическое минус учётное.
    int before = items_[index].quantity;
    int delta = actualQuantity - before;
    // Ставим новый остаток.
    items_[index].quantity = actualQuantity;
    // Пишем операцию «Инвентаризация» с разницей (delta может быть отрицательной).
    appendOperation("Инвентаризация", items_[index].code, items_[index].name, delta, before,
                    actualQuantity, defaultNote(note, "Пересчёт фактического остатка"));
    return true;
}

// Метод totalValue — считает общую стоимость запасов: сумму (остаток × цена) по всем позициям.
// Используется на главной странице и в отчётах.
double Warehouse::totalValue() const {
    // Сюда накапливаем стоимость.
    double total = 0.0;
    // Проходим по всем позициям и прибавляем remainder * price.
    for (int i = 0; i < itemCount_; ++i) {
        total += static_cast<double>(items_[i].quantity) * items_[i].price;
    }
    return total;
}

// Метод totalQuantity — считает суммарный остаток по всем позициям в единицах.
// Сумма ограничена значением 1 000 000 000, чтобы не переполнить тип int.
int Warehouse::totalQuantity() const {
    // long long накапливает сумму без риска переполнения int.
    long long total = 0;
    for (int i = 0; i < itemCount_; ++i) {
        total += items_[i].quantity;
    }
    // Если сумма больше миллиарда — возвращаем миллиард, иначе приводим к int.
    return total > 1000000000LL ? 1000000000 : static_cast<int>(total);
}

// Метод lowStockCount — считает количество позиций, требующих пополнения:
// остаток ниже минимального или равен нулю.
int Warehouse::lowStockCount() const {
    int count = 0;
    // Перебираем все позиции и считаем те, у которых остаток ниже минимума или равен нулю.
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
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Собираем текст файла номенклатуры в поток out.
    std::ostringstream itemsOut;
    // BOM для UTF-8.
    itemsOut << "\xEF\xBB\xBF";
    // Заголовок столбцов и перевод строки в формате Windows (\r\n).
    itemsOut << "code;name;category;unit;quantity;minStock;price\r\n";
    // По одной строке на каждую позицию.
    for (int i = 0; i < itemCount_; ++i) {
        const Item& item = items_[i];
        // Текстовые поля экранируем; цена — без пробелов и с точкой, чтобы её легко прочитать обратно.
        itemsOut << csvEscape(item.code) << ';' << csvEscape(item.name) << ';'
                 << csvEscape(item.category) << ';' << csvEscape(item.unit) << ';'
                 << item.quantity << ';' << item.minStock << ';' << formatPlainNumber(item.price, 2)
                 << "\r\n";
    }
    // То же самое для журнала операций.
    std::ostringstream opsOut;
    opsOut << "\xEF\xBB\xBF";
    opsOut << "id;dateTime;type;itemCode;itemName;delta;beforeQty;afterQty;note\r\n";
    for (int i = 0; i < operationCount_; ++i) {
        const Operation& op = operations_[i];
        opsOut << op.id << ';' << csvEscape(op.dateTime) << ';' << csvEscape(op.type) << ';'
               << csvEscape(op.itemCode) << ';' << csvEscape(op.itemName) << ';' << op.delta << ';'
               << op.beforeQty << ';' << op.afterQty << ';' << csvEscape(op.note) << "\r\n";
    }
    // Записываем сначала файл номенклатуры, затем журнал (оба — через временный файл).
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
    // Очищаем строку ошибки.
    if (error != nullptr) error->clear();
    // Открываем файл номенклатуры для чтения в двоичном режиме.
    std::ifstream itemsIn(itemsPath.c_str(), std::ios::binary);
    // Файл не открылся — это ошибка (склад загрузить нельзя).
    if (!itemsIn) {
        setError(error, "Не удалось открыть файл номенклатуры: " + itemsPath);
        return false;
    }
    // Очищаем склад перед загрузкой.
    clear();
    // Счётчик пропущенных (повреждённых) строк.
    int skipped = 0;
    // Флаг: следующая строка — первая в файле (у неё может быть BOM).
    bool firstLine = true;
    std::string line;
    // Читаем файл номенклатуры построчно.
    while (std::getline(itemsIn, line)) {
        // У первой строки убираем BOM.
        if (firstLine) {
            line = stripBom(line);
            firstLine = false;
        }
        // Пустые строки пропускаем.
        if (trim(line).empty()) {
            continue;
        }
        // Разбираем строку на 7 полей. Если полей не 7 — строка повреждена, пропускаем.
        std::string fields[7];
        int fieldCount = 0;
        if (!parseCsvLine(line, fields, 7, fieldCount) || fieldCount != 7) {
            ++skipped;
            continue;
        }
        // Строка заголовков (первое поле «code») — пропускаем без счёта ошибки.
        if (toLowerAscii(trim(fields[0])) == "code") {
            continue;
        }
        // Заполняем карточку товара из полей строки.
        Item item;
        item.code = normalizeItemCode(fields[0]);
        item.name = trim(fields[1]);
        item.category = trim(fields[2]);
        item.unit = trim(fields[3]);
        // Разбираем числовые поля. Если хоть одно не число — строку пропускаем.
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
        // Проверяем карточку, уникальность артикула и предел количества позиций.
        std::string validationError;
        if (!validateItem(item, &validationError) || findItemIndex(item.code) >= 0 ||
            itemCount_ >= kMaxItems) {
            ++skipped;
            continue;
        }
        // Добавляем позицию в массив.
        ensureItemCapacity(itemCount_ + 1);
        items_[itemCount_++] = item;
    }
    // Закрываем файл номенклатуры.
    itemsIn.close();

    // Открываем файл журнала операций. Если его нет — это не ошибка, просто журнал будет пустым.
    std::ifstream opsIn(operationsPath.c_str(), std::ios::binary);
    if (opsIn) {
        firstLine = true;
        // Читаем журнал построчно.
        while (std::getline(opsIn, line)) {
            // У первой строки убираем BOM.
            if (firstLine) {
                line = stripBom(line);
                firstLine = false;
            }
            // Пустые строки пропускаем.
            if (trim(line).empty()) {
                continue;
            }
            // Разбираем строку на 9 полей.
            std::string fields[9];
            int fieldCount = 0;
            if (!parseCsvLine(line, fields, 9, fieldCount) || fieldCount != 9) {
                ++skipped;
                continue;
            }
            // Строка заголовков (первое поле «id») — пропускаем.
            if (toLowerAscii(trim(fields[0])) == "id") {
                continue;
            }
            // Разбираем числовые поля и проверяем, что обязательные текстовые поля не пустые.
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
            // Если журнал уже заполнен до предела — лишнюю строку пропускаем.
            if (operationCount_ >= kMaxOperations) {
                ++skipped;
                continue;
            }
            // Готовим место и заполняем запись журнала.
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
            // Кладём запись в массив.
            operations_[operationCount_++] = op;
            // Следующий номер операции должен быть больше любого загруженного номера.
            if (op.id >= nextOperationId_) {
                nextOperationId_ = op.id + 1;
            }
        }
        // Закрываем файл журнала.
        opsIn.close();
    }
    // Если какие-то строки были пропущены — возвращаем предупреждение через error,
    // но загрузку считаем успешной (return true).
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
    // Начинаем с пустого склада.
    clear();
    // Массив демонстрационных позиций: артикул, наименование, категория, единица,
    // остаток, минимум и цена (порядок полей совпадает со структурой Item).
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
    // Количество элементов в массиве = размер массива в байтах, делённый на размер одного элемента.
    const int demoCount = static_cast<int>(sizeof(demo) / sizeof(demo[0]));
    // Добавляем каждую позицию в склад и пишем в журнал операцию «Добавление».
    for (int i = 0; i < demoCount; ++i) {
        ensureItemCapacity(itemCount_ + 1);
        items_[itemCount_++] = demo[i];
        // Дату берём на 20 - i/2 дней назад, час и минуту вычисляем по номеру позиции,
        // чтобы операции шли в разное время и не повторялись.
        appendOperationAt(dateTimeDaysAgo(20 - i / 2, 9 + (i % 8), (i * 7) % 60), "Добавление",
                          demo[i].code, demo[i].name, demo[i].quantity, 0, demo[i].quantity,
                          "Первичный ввод позиции");
    }

    // Локальная структура для описания демонстрационной операции:
    // артикул товара, тип операции, изменение остатка, комментарий, давность и время.
    struct SeedOperation {
        const char* code;
        const char* type;
        int delta;
        const char* note;
        int daysAgo;
        int hour;
        int minute;
    };
    // Массив демонстрационных операций (приходы, расходы, инвентаризации).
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
    // Количество операций в массиве.
    const int seedCount = static_cast<int>(sizeof(seedOps) / sizeof(seedOps[0]));
    // Выполняем каждую операцию по очереди.
    for (int i = 0; i < seedCount; ++i) {
        // Ищем товар по артикулу; если его нет — операцию пропускаем.
        int index = findItemIndex(seedOps[i].code);
        if (index < 0) {
            continue;
        }
        // Было — текущий остаток; стало — текущий плюс изменение.
        int before = items_[index].quantity;
        int after = before + seedOps[i].delta;
        // Отрицательный остаток не допускаем — прижимаем к нулю.
        if (after < 0) {
            after = 0;
        }
        // Записываем новый остаток.
        items_[index].quantity = after;
        // Пишем операцию в журнал с заданной датой. Изменение берём фактическое (after - before),
        // потому что оно могло отличаться от запланированного, если остаток обрезался нулём.
        appendOperationAt(dateTimeDaysAgo(seedOps[i].daysAgo, seedOps[i].hour, seedOps[i].minute),
                          seedOps[i].type, items_[index].code, items_[index].name,
                          after - before, before, after, seedOps[i].note);
    }
}
