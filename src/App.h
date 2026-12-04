#pragma once
#include "Database.h"
#include "UI.h"
#include "Settings.h"
#include <string>
#include <vector>
#include <array>
#include <map>
#include <set>
#include <utility>
#include <mutex>
#include <atomic>
#include <chrono>

class App {
public:
    enum class LayoutPreset {
        SideBySide, SideBySideReversed, Stacked, StackedReversed,
        WideObjects, NarrowObjects, TableFocus, ObjectsFocus
    };

    App() {
        leftWidth_ = Settings::Get().leftPanelWidth;
        int p = Settings::Get().layoutPreset;
        currentLayoutPreset_ = (p >= 0 && p <= (int)LayoutPreset::ObjectsFocus) ? (LayoutPreset)p : LayoutPreset::SideBySide;
    }
    ~App();

    void Render();
    void OnFileDropped(const std::string& path);

private:
    struct PendingEdit {
        long long rowid;
        std::string column;
        std::string newValue;
        bool setNull;
    };

    struct SearchMatch {
        std::string table;
        std::string column;
        std::string sample;
        long long matchCount = 0;
    };

    Database db_;

    std::string statusMessage_;
    bool statusIsError_ = false;
    std::string lastSeenStatusMessage_;
    std::vector<ObjectInfo> objects_;
    char objectFilter_[256] = "";
    std::string currentTable_;
    std::vector<ColumnInfo> currentColumns_;
    bool currentIsView_ = false;
    bool currentHasRowid_ = false;

    int limitIndex_ = 4;
    int offset_ = 0;
    std::string sortColumn_;
    bool sortAsc_ = true;
    QueryResult currentPage_;
    long long currentTableRowCount_ = -1;
    long long currentFilteredCount_ = -1;

    std::vector<std::array<char, 128>> columnFilterBuf_;
    std::vector<std::string> lastSeenColumnFilters_;
    std::vector<std::string> committedColumnFilters_;
    std::chrono::steady_clock::time_point lastKeystroke_{};
    bool loading_ = false;

    std::atomic<long long> requestSeq_{0};
    std::atomic<int> inFlightLoads_{0};
    std::mutex loadMutex_;
    bool resultReady_ = false;
    long long resultId_ = -1;
    QueryResult pendingPage_;
    long long pendingFilteredCount_ = -1;

    std::map<std::string, PendingEdit> pendingEdits_;
    std::set<long long> pendingDeletes_;
    bool hasPendingNewRow_ = false;
    char editBuf_[1024] = "";
    std::string editingKey_;
    bool editFocusPending_ = false;

    float leftWidth_ = 300.0f;
    bool showSettings_ = false;
    LayoutPreset currentLayoutPreset_ = LayoutPreset::SideBySide;

    char globalSearchBuf_[256] = "";
    std::string lastSeenGlobalSearch_;
    std::string committedGlobalSearch_;
    std::chrono::steady_clock::time_point lastGlobalSearchKeystroke_{};
    std::vector<SearchMatch> globalSearchResults_;

    struct DialogEntry { std::string name; bool isDir; };
    bool showOpenDialog_ = false;
    std::string dialogDir_;
    std::vector<DialogEntry> dialogEntries_;
    std::string dialogSelected_;
    char dialogPathBuf_[1024] = "";
    std::string dialogError_;
    void RefreshDialogEntries();
    void DrawOpenFileDialog();

    void OpenFileDialog();
    void OpenDatabase(const std::string& path);
    void RememberRecentFile(const std::string& path);
    void RefreshObjects();
    void SelectTable(const std::string& name);
    void ApplyPendingEdits();
    void RevertPendingEdits();
    void AddRow();
    bool showImportRowDialog_ = false;
    bool pasteRowFocusPending_ = false;
    char pasteRowBuf_[1024] = "";
    void ImportPastedRow(const std::string& text);
    void DrawImportRowDialog();
    void ClearColumnFilters();

    void ReloadCurrentPage();
    void PollLoadResult();
    void TickFilterDebounce();

    void TickGlobalSearchDebounce();
    void RunGlobalSearch(const std::string& term);
    void DrawGlobalSearchBar();
    void JumpToSearchMatch(const SearchMatch& match);

    std::pair<std::string, std::vector<std::string>> BuildFilterWhereAndParams() const;
    bool AnyFilterActive() const;
    std::string ActiveFilterSummary() const;

    void DrawTopBar();
    void DrawLeftPanel();
    void DrawCenterPanel();
    void DrawDataTable();
    void DrawSettingsPopup();
    void DrawEmptyState(const std::string& message, UI::IconKind icon = UI::IconKind::None, bool dropZone = false);

    std::atomic<bool> updateApplying_{false};
    bool updateTriggered_ = false;
    std::mutex updateErrorMutex_;
    std::string updateErrorPending_;
    bool updateErrorReady_ = false;
    void DrawUpdateBadge();
    void StartUpdateApply();
};
