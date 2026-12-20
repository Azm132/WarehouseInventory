#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <windows.h>
#include <gdiplus.h>

#include <string>

#include "Item.h"
#include "Report.h"
#include "UiTheme.h"
#include "Warehouse.h"

// Main application window: custom-drawn dashboard, tables, reports and navigation.
class MainWindow {
public:
    MainWindow(HINSTANCE instance, bool showHelpOnStart);
    ~MainWindow();

    bool create();
    int run();

private:
    enum Page {
        PAGE_DASHBOARD = 0,
        PAGE_ITEMS = 1,
        PAGE_OPERATIONS = 2,
        PAGE_REPORTS = 3
    };

    static const int kMaxCategories = 32;
    static const int kMaxButtons = 48;

    HINSTANCE instance_;
    HWND hwnd_;
    HWND searchEdit_;
    HFONT editFont_;
    HBRUSH whiteBrush_;
    bool showHelpOnStart_;
    std::wstring baseDir_;
    std::wstring loadWarning_;

    Warehouse warehouse_;
    Page page_;
    std::string selectedCode_;
    int itemScroll_;
    int opScroll_;
    int categoryFilter_;
    int opTypeFilter_;
    std::string categories_[kMaxCategories];
    int categoryCount_;
    int filtered_[Warehouse::kMaxItems];
    int filteredCount_;
    int opFiltered_[Warehouse::kMaxOperations];
    int opFilteredCount_;

    UiButton buttons_[kMaxButtons];
    int buttonCount_;
    int hoverButton_;
    int pressedButton_;
    int hoverRow_;
    int hoverRowTable_;
    bool trackingMouse_;
    int scrollDrag_;
    float scrollDragOffset_;
    Gdiplus::RectF searchRect_;
    Gdiplus::RectF itemScrollTrack_;
    Gdiplus::RectF itemScrollThumb_;
    Gdiplus::RectF opScrollTrack_;
    Gdiplus::RectF opScrollThumb_;
    int itemVisibleRows_;
    int opVisibleRows_;

    std::wstring toastText_;
    COLORREF toastColor_;
    ULONGLONG toastUntil_;
    std::wstring lastReportName_;
    std::wstring lastReportPath_;
    int clientWidth_;
    int clientHeight_;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam);

    void loadData();
    bool saveData(bool showError);
    void reloadData();
    void refreshCategories();
    void rebuildFilter();
    void rebuildOpFilter();
    void setPage(Page page);
    void layoutButtons(int w, int h);
    void positionSearchEdit();
    void onCreate();
    void handleHotkey(WPARAM key);
    std::wstring searchQuery() const;
    void focusSearch();
    void paintButtons(Gdiplus::Graphics& g, int minId, int maxId) const;

    const Item* selectedItem() const;
    int selectedRow() const;
    void ensureSelectionVisible();
    void moveSelection(int delta);
    void selectRow(int row);
    int itemRowAt(int x, int y, int w, int h) const;
    int opRowAt(int x, int y, int w, int h) const;
    int hitButton(int x, int y) const;
    const UiButton* findButton(int id) const;
    void handleButton(int id);
    void showCategoryMenu();
    void showOperationFilterMenu();
    void openAddDialog();
    void openEditDialog();
    void openReceiveDialog();
    void openIssueDialog();
    void openInventoryDialog();
    void deleteSelectedItem();
    void openReport(ReportKind kind, int action);
    void openReportsFolder();
    void showToast(const std::wstring& text, COLORREF accent);
    std::wstring fullPathFor(const std::wstring& relative) const;
    void updateScrollFromMouse(int y);

    void paint(Gdiplus::Graphics& g, int w, int h);
    void paintSidebar(Gdiplus::Graphics& g, int w, int h);
    void paintHeader(Gdiplus::Graphics& g, int w, int h);
    void paintDashboard(Gdiplus::Graphics& g, int w, int h);
    void paintItems(Gdiplus::Graphics& g, int w, int h);
    void paintOperations(Gdiplus::Graphics& g, int w, int h);
    void paintReports(Gdiplus::Graphics& g, int w, int h);
    void paintStatusBar(Gdiplus::Graphics& g, int w, int h);
    void paintToast(Gdiplus::Graphics& g, int w, int h);
};

#endif
