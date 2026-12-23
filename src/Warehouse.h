#ifndef WAREHOUSE_H
#define WAREHOUSE_H

#include "Item.h"

#include <string>

// Класс Warehouse хранит номенклатуру склада и журнал операций.
// Динамические массивы выделяются и освобождаются вручную (new[] / delete[]),
// контейнеры STL не используются — так требует задание на курсовую работу.
class Warehouse {
public:
    static const int kMaxItems = 5000;        // предел количества позиций номенклатуры
    static const int kMaxOperations = 20000;  // предел количества записей журнала
    static const int kMaxQuantity = 100000000; // предел остатка товара в единицах

    // Конструктор по умолчанию создаёт пустой склад.
    Warehouse();
    // Конструктор копирования создаёт полную копию склада с собственными массивами.
    Warehouse(const Warehouse& other);
    // Оператор присваивания копирует данные из другого склада.
    Warehouse& operator=(const Warehouse& other);
    // Деструктор освобождает память массивов.
    ~Warehouse();

    // Функции для чтения размеров и указателей на массивы.
    int itemCount() const;
    const Item* items() const;
    const Item* findItem(const std::string& code) const;
    int operationCount() const;
    const Operation* operations() const;

    // Операции с карточками товаров: добавление, изменение, удаление.
    bool addItem(const Item& item, std::string* error);
    bool updateItem(const std::string& code, const Item& updated, std::string* error);
    bool removeItem(const std::string& code, std::string* error);

    // Складские операции: приход, расход и инвентаризация (пересчёт остатка).
    bool receive(const std::string& code, int quantity, const std::string& note, std::string* error);
    bool issue(const std::string& code, int quantity, const std::string& note, std::string* error);
    bool inventory(const std::string& code, int actualQuantity, const std::string& note, std::string* error);

    // Сохранение и загрузка данных в CSV-файлы.
    bool save(const std::string& itemsPath, const std::string& operationsPath, std::string* error) const;
    bool load(const std::string& itemsPath, const std::string& operationsPath, std::string* error);

    // Заполнение склада демонстрационными данными и полная очистка.
    void seedDemoData();
    void clear();

    // Итоговые показатели для главной страницы и отчётов.
    double totalValue() const;
    int totalQuantity() const;
    int lowStockCount() const;

private:
    Item* items_;               // массив позиций номенклатуры
    int itemCount_;             // сколько позиций сейчас в массиве
    int itemCapacity_;          // сколько позиций вмещает выделенный массив
    Operation* operations_;     // массив записей журнала операций
    int operationCount_;        // сколько записей сейчас в журнале
    int operationCapacity_;     // сколько записей вмещает выделенный массив
    int nextOperationId_;       // номер, который получит следующая операция

    // Увеличение ёмкости массивов, если места не хватает.
    void ensureItemCapacity(int needed);
    void ensureOperationCapacity(int needed);
    // Добавление записи в журнал (с текущим временем и с заданным временем).
    void appendOperation(const std::string& type, const std::string& code, const std::string& name,
                         int delta, int beforeQty, int afterQty, const std::string& note);
    void appendOperationAt(const std::string& dateTime, const std::string& type, const std::string& code,
                           const std::string& name, int delta, int beforeQty, int afterQty,
                           const std::string& note);
    // Поиск индекса позиции по артикулу; возвращает -1, если товара нет.
    int findItemIndex(const std::string& code) const;
};

#endif
