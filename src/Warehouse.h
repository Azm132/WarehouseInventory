#ifndef WAREHOUSE_H
#define WAREHOUSE_H

#include "Item.h"

#include <string>

// Stores warehouse positions and the operations journal.
// Dynamic arrays are managed manually (new[] / delete[]) without STL containers.
class Warehouse {
public:
    static const int kMaxItems = 5000;
    static const int kMaxOperations = 20000;
    static const int kMaxQuantity = 100000000;

    Warehouse();
    Warehouse(const Warehouse& other);
    Warehouse& operator=(const Warehouse& other);
    ~Warehouse();

    int itemCount() const;
    const Item* items() const;
    const Item* findItem(const std::string& code) const;
    int operationCount() const;
    const Operation* operations() const;

    bool addItem(const Item& item, std::string* error);
    bool updateItem(const std::string& code, const Item& updated, std::string* error);
    bool removeItem(const std::string& code, std::string* error);

    bool receive(const std::string& code, int quantity, const std::string& note, std::string* error);
    bool issue(const std::string& code, int quantity, const std::string& note, std::string* error);
    bool inventory(const std::string& code, int actualQuantity, const std::string& note, std::string* error);

    bool save(const std::string& itemsPath, const std::string& operationsPath, std::string* error) const;
    bool load(const std::string& itemsPath, const std::string& operationsPath, std::string* error);

    void seedDemoData();
    void clear();

    double totalValue() const;
    int totalQuantity() const;
    int lowStockCount() const;

private:
    Item* items_;
    int itemCount_;
    int itemCapacity_;
    Operation* operations_;
    int operationCount_;
    int operationCapacity_;
    int nextOperationId_;

    void ensureItemCapacity(int needed);
    void ensureOperationCapacity(int needed);
    void appendOperation(const std::string& type, const std::string& code, const std::string& name,
                         int delta, int beforeQty, int afterQty, const std::string& note);
    void appendOperationAt(const std::string& dateTime, const std::string& type, const std::string& code,
                           const std::string& name, int delta, int beforeQty, int afterQty,
                           const std::string& note);
    int findItemIndex(const std::string& code) const;
};

#endif
