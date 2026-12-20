#ifndef REPORT_H
#define REPORT_H

#include "Warehouse.h"

#include <string>

enum ReportKind {
    REPORT_STOCK = 0,
    REPORT_LOW_STOCK = 1,
    REPORT_OPERATIONS = 2
};

// Human-readable report name and short ASCII file prefix.
std::string reportDisplayName(ReportKind kind);
std::string reportFilePrefix(ReportKind kind);

// Build a printable text report or an Excel-friendly CSV document.
std::string buildReportText(ReportKind kind, const Warehouse& warehouse, const std::string& generatedAt);
std::string buildReportCsv(ReportKind kind, const Warehouse& warehouse);

// Save the report into the folder and return the relative path of the created file.
bool saveReportFile(ReportKind kind, bool asCsv, const Warehouse& warehouse,
                    const std::string& generatedAt, const std::string& folder,
                    std::string& savedPath, std::string& error);

#endif
