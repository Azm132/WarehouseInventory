# Инвентаризация склада

Курсовая работа по дисциплине «Основы программирования».
Тема: «Инвентаризация склада». Группа 861-ТОП243.
Исполнитель: Салахов Азамат Ленарович. Руководитель: Зеленко Ольга Вячеславовна.

## Сборка

Требуется g++ (MSYS2/MinGW) и windres.

```bash
bash build.sh
```

Результат: `WarehouseInventory.exe` в корне проекта. Альтернатива: `build.bat`.

## Запуск

Двойной щелчок по `WarehouseInventory.exe`. Данные хранятся в папке `data/`
(`warehouse.csv`, `operations.csv`), отчёты — в `reports/`.

## Тесты

```bash
g++ -std=c++17 -Wall -Wextra -I src -I tests tests/logic_tests.cpp \
    src/Utils.cpp src/Item.cpp src/Warehouse.cpp src/Report.cpp -o logic_tests
./logic_tests
```

## Структура

- `src/` — исходный код (C++17).
- `tests/` — модульные тесты бизнес-логики.
- `data/` — данные (создаются автоматически).
- `reports/` — сформированные отчёты.
- `assets/` — иконка и манифест.