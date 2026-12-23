#ifndef REPORT_H
#define REPORT_H

#include "Warehouse.h"

#include <string>

// Виды отчётов, которые умеет формировать программа.
enum ReportKind {
    REPORT_STOCK = 0,       // ведомость остатков на складе
    REPORT_LOW_STOCK = 1,   // список позиций с дефицитом
    REPORT_OPERATIONS = 2   // журнал движения товаров
};

// Функции возвращают название отчёта для пользователя (reportDisplayName)
// и короткий латинский префикс для имени файла (reportFilePrefix).
std::string reportDisplayName(ReportKind kind);
std::string reportFilePrefix(ReportKind kind);

// Функции собирают отчёт в виде текста для печати (buildReportText)
// или в виде CSV-файла для открытия в Excel (buildReportCsv).
std::string buildReportText(ReportKind kind, const Warehouse& warehouse, const std::string& generatedAt);
std::string buildReportCsv(ReportKind kind, const Warehouse& warehouse);

// Функция сохраняет отчёт в указанную папку и возвращает путь к созданному файлу.
// При ошибке возвращает false и записывает текст ошибки в error.
bool saveReportFile(ReportKind kind, bool asCsv, const Warehouse& warehouse,
                    const std::string& generatedAt, const std::string& folder,
                    std::string& savedPath, std::string& error);

#endif
