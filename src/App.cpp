#include "App.h"
#include "UI.h"
#include "Updater.h"
#include "Version.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <thread>
#include <filesystem>

namespace fs = std::filesystem;

namespace {
    const int kLimitOptions[] = { 50, 100, 200, 500, 1000, 5000 };
    const int kLimitCount = sizeof(kLimitOptions) / sizeof(kLimitOptions[0]);
    const double kDebounceMs = 200.0;

    constexpr ImGuiID kTableFadeAnimId = 0x7ab1e001;
    constexpr ImGuiID kSearchResultsFadeAnimId = 0x5ea2c4e5;
    constexpr long long kNewRowId = -1;

    std::vector<std::string> SplitRowText(const std::string& text) {
        std::vector<std::string> parts;
        if (text.empty()) return parts;
        char delim = (text.find('\t') != std::string::npos) ? '\t' : ',';
        std::string cur;
        for (char c : text) {
            if (c == delim) { parts.push_back(cur); cur.clear(); }
            else cur += c;
        }
        parts.push_back(cur);
        for (auto& p : parts) {
            size_t start = p.find_first_not_of(" \t\r\n");
            size_t end = p.find_last_not_of(" \t\r\n");
            p = (start == std::string::npos) ? "" : p.substr(start, end - start + 1);
        }
        return parts;
    }

    std::string formatSize(long long bytes) {
        const char* units[] = { "B", "KB", "MB", "GB" };
        double v = (double)bytes;
        int u = 0;
        while (v >= 1024.0 && u < 3) { v /= 1024.0; u++; }
        char buf[64];
        snprintf(buf, sizeof(buf), (u == 0 ? "%.0f %s" : "%.1f %s"), v, units[u]);
        return buf;
    }

    std::string toLower(const std::string& s) {
        std::string out = s;
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return (char)tolower(c); });
        return out;
    }

    std::string toUpper(const std::string& s) {
        std::string out = s;
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return (char)toupper(c); });
        return out;
    }

    bool hasExt(const std::string& path, std::initializer_list<const char*> exts) {
        std::string lower = toLower(path);
        for (auto e : exts)
            if (lower.size() >= strlen(e) && lower.compare(lower.size() - strlen(e), strlen(e), e) == 0)
                return true;
        return false;
    }

    bool isNumericType(const std::string& type) {
        std::string t = toUpper(type);
        static const char* hints[] = { "INT", "REAL", "FLOA", "DOUB", "NUM", "DEC" };
        for (auto h : hints)
            if (t.find(h) != std::string::npos) return true;
        return false;
    }

    bool ThemeSwatch(const UI::ThemeSpec& t, bool selected, const ImVec2& size) {
        ImGui::InvisibleButton(t.name, size);
        bool pressed = ImGui::IsItemClicked();
        float hoverAmt = UI::AnimateHover(ImGui::GetItemID(), ImGui::IsItemHovered());

        ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(mn, mx, ImGui::GetColorU32(ImGuiCol_FrameBg), UI::kRadius);

        const ImVec4 palette[] = { t.bgDeep, t.bgWindow, t.bgPanel, t.bgInput, t.accent };
        const int chipCount = (int)(sizeof(palette) / sizeof(palette[0]));
        float pad = 8.0f;
        float labelH = ImGui::GetTextLineHeight() + 4.0f;
        float chipH = size.y - labelH - pad * 2.0f;
        float gap = 4.0f;
        float chipW = (size.x - pad * 2.0f - gap * (chipCount - 1)) / chipCount;
        for (int i = 0; i < chipCount; i++) {
            ImVec2 cmn(mn.x + pad + i * (chipW + gap), mn.y + pad);
            dl->AddRectFilled(cmn, ImVec2(cmn.x + chipW, cmn.y + chipH), ImGui::GetColorU32(palette[i]), 3.0f);
        }

        if (hoverAmt > 0.02f)
            dl->AddRectFilled(mn, mx, ImGui::GetColorU32(ImVec4(1, 1, 1, 0.05f * hoverAmt)), UI::kRadius);

        ImVec2 textSize = ImGui::CalcTextSize(t.name);
        ImVec2 textPos(mn.x + (size.x - textSize.x) * 0.5f, mx.y - pad - textSize.y);
        dl->AddText(textPos, ImGui::GetColorU32(ImGuiCol_Text), t.name);

        if (selected)
            dl->AddRect(mn, mx, ImGui::GetColorU32(t.accent), UI::kRadius, 0, 2.0f);
        return pressed;
    }

    std::string escapeLikePattern(const std::string& term) {
        std::string out;
        out.reserve(term.size());
        for (char c : term) {
            if (c == '\\' || c == '%' || c == '_') out += '\\';
            out += c;
        }
        return out;
    }

    void drawHighlightedText(const std::string& text, const std::string& term) {
        if (term.empty()) {
            ImGui::TextUnformatted(text.c_str());
            return;
        }
        std::string lowerText = toLower(text);
        std::string lowerTerm = toLower(term);
        size_t pos = 0;
        bool firstSegment = true;
        while (true) {
            size_t found = lowerText.find(lowerTerm, pos);
            if (found == std::string::npos) {
                std::string rest = text.substr(pos);
                if (!firstSegment) ImGui::SameLine(0, 0);
                ImGui::TextUnformatted(rest.c_str());
                break;
            }
            if (found > pos) {
                if (!firstSegment) ImGui::SameLine(0, 0);
                ImGui::TextUnformatted(text.substr(pos, found - pos).c_str());
                firstSegment = false;
            }
            if (!firstSegment) ImGui::SameLine(0, 0);
            ImGui::PushStyleColor(ImGuiCol_Text, UI::Color::Highlight());
            ImGui::TextUnformatted(text.substr(found, lowerTerm.size()).c_str());
            ImGui::PopStyleColor();
            firstSegment = false;
            pos = found + lowerTerm.size();
        }
    }
}

App::~App() {
    auto start = std::chrono::steady_clock::now();
    while (inFlightLoads_.load() > 0) {
        if (std::chrono::steady_clock::now() - start > std::chrono::seconds(2)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

void App::OpenFileDialog() {
    std::error_code ec;
    fs::path startDir = db_.isOpen() && !db_.path().empty() ? fs::path(db_.path()).parent_path() : fs::current_path(ec);
    if (startDir.empty() || !fs::is_directory(startDir, ec)) startDir = fs::current_path(ec);
    dialogDir_ = startDir.generic_string();
    dialogSelected_.clear();
    dialogPathBuf_[0] = '\0';
    dialogError_.clear();
    RefreshDialogEntries();
    showOpenDialog_ = true;
}

void App::RefreshDialogEntries() {
    dialogEntries_.clear();
    dialogError_.clear();
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(dialogDir_, fs::directory_options::skip_permission_denied, ec)) {
        if (ec) break;
        bool isDir = entry.is_directory(ec);
        if (!isDir && !hasExt(entry.path().filename().string(), { ".db", ".sqlite", ".sqlite3" })) continue;
        dialogEntries_.push_back({ entry.path().filename().string(), isDir });
    }
    if (ec) dialogError_ = ec.message();
    std::sort(dialogEntries_.begin(), dialogEntries_.end(), [](const DialogEntry& a, const DialogEntry& b) {
        if (a.isDir != b.isDir) return a.isDir;
        return toLower(a.name) < toLower(b.name);
    });
}

void App::DrawOpenFileDialog() {
    ImGuiID openAnimId = ImGui::GetID("##OpenDbAnim");
    if (showOpenDialog_) {
        ImGui::OpenPopup("Open Database");
        showOpenDialog_ = false;
        UI::ResetAnim(openAnimId, 0.0f);
    }
    float openT = UI::Animate(openAnimId, 1.0f, UI::kPopupOpenSpeed);

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    center.y += (1.0f - openT) * 18.0f;
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(560, 420), ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, openT);
    if (!ImGui::BeginPopupModal("Open Database", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::PopStyleVar();
        return;
    }

    UI::PanelHeaderTitle("Open Database", UI::IconKind::Database);
    float closeBtnW = ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - closeBtnW - 1.0f - ImGui::GetStyle().WindowPadding.x);
    if (UI::Button("##closeopendb", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Close))
        ImGui::CloseCurrentPopup();
    UI::PanelHeaderDivider();

    fs::path curDir(dialogDir_);
    if (UI::Button("Up", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::ArrowLeft)) {
        fs::path parent = curDir.parent_path();
        if (!parent.empty() && parent != curDir) {
            dialogDir_ = parent.generic_string();
            RefreshDialogEntries();
        }
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    std::strncpy(dialogPathBuf_, dialogDir_.c_str(), sizeof(dialogPathBuf_) - 1);
    dialogPathBuf_[sizeof(dialogPathBuf_) - 1] = '\0';
    if (ImGui::InputText("##dialogpath", dialogPathBuf_, sizeof(dialogPathBuf_), ImGuiInputTextFlags_EnterReturnsTrue)) {
        std::error_code ec;
        fs::path typed(dialogPathBuf_);
        if (fs::is_directory(typed, ec)) {
            dialogDir_ = typed.generic_string();
            RefreshDialogEntries();
        } else if (fs::is_regular_file(typed, ec)) {
            OpenDatabase(typed.generic_string());
            ImGui::CloseCurrentPopup();
        } else {
            dialogError_ = "No such file or directory";
        }
    }
    UI::DrawFocusRingIfActive();

    ImGui::BeginChild("##dialoglist", ImVec2(0, ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing() * 2), true);
    for (auto& entry : dialogEntries_) {
        UI::IconKind icon = entry.isDir ? UI::IconKind::Table : UI::IconKind::Database;
        std::string full = (curDir / entry.name).generic_string();
        bool selected = (!entry.isDir && dialogSelected_ == full);
        if (UI::SelectableAnimated(entry.name.c_str(), selected, ImVec2(0, 0), icon)) {
            if (!entry.isDir) dialogSelected_ = full;
        }
        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            if (entry.isDir) {
                dialogDir_ = full;
                RefreshDialogEntries();
            } else {
                OpenDatabase(full);
                ImGui::CloseCurrentPopup();
            }
        }
    }
    ImGui::EndChild();

    if (!dialogError_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, UI::Color::Error());
        ImGui::TextUnformatted(dialogError_.c_str());
        ImGui::PopStyleColor();
    }

    if (UI::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    ImGui::BeginDisabled(dialogSelected_.empty());
    if (UI::Button("Open", ImVec2(0, 0), UI::ButtonVariant::Primary)) {
        OpenDatabase(dialogSelected_);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndDisabled();

    ImGui::EndPopup();
    ImGui::PopStyleVar();
}

void App::DrawImportRowDialog() {
    ImGuiID openAnimId = ImGui::GetID("##ImportRowAnim");
    if (showImportRowDialog_) {
        ImGui::OpenPopup("Import Row");
        showImportRowDialog_ = false;
        pasteRowBuf_[0] = '\0';
        pasteRowFocusPending_ = true;
        UI::ResetAnim(openAnimId, 0.0f);
    }
    float openT = UI::Animate(openAnimId, 1.0f, UI::kPopupOpenSpeed);

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    center.y += (1.0f - openT) * 18.0f;
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(480, 0), ImGuiCond_Appearing);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, openT);
    if (!ImGui::BeginPopupModal("Import Row", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar)) {
        ImGui::PopStyleVar();
        return;
    }

    UI::PanelHeaderTitle("Import Row", UI::IconKind::UploadDrop);
    float closeBtnW = ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - closeBtnW - ImGui::GetStyle().WindowPadding.x);
    if (UI::Button("##closeimportrow", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Close))
        ImGui::CloseCurrentPopup();
    UI::PanelHeaderDivider();

    UI::PushSecondaryFont();
    ImGui::TextDisabled("Paste a row (comma or tab separated)");
    UI::PopSecondaryFont();
    ImGui::SetNextItemWidth(-1);
    if (pasteRowFocusPending_) { ImGui::SetKeyboardFocusHere(); pasteRowFocusPending_ = false; }
    ImGui::InputTextWithHint("##pasterow", "name,age,...", pasteRowBuf_, sizeof(pasteRowBuf_));
    UI::DrawFocusRingIfActive();

    ImGui::Dummy(ImVec2(0, 6));
    UI::PushSecondaryFont();
    ImGui::TextDisabled("Preview");
    UI::PopSecondaryFont();

    std::vector<std::string> parts = SplitRowText(pasteRowBuf_);
    ImGui::BeginChild("##importrowpreview", ImVec2(0, 150), true);
    for (size_t i = 0; i < currentPage_.columns.size(); i++) {
        ImGui::TextUnformatted(currentPage_.columns[i].c_str());
        ImGui::SameLine(160);
        ImGui::TextUnformatted((i < parts.size()) ? parts[i].c_str() : "");
    }
    ImGui::EndChild();

    ImGui::Dummy(ImVec2(0, 8));
    if (UI::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    if (UI::Button("Add Row", ImVec2(0, 0), UI::ButtonVariant::Success)) {
        ImportPastedRow(pasteRowBuf_);
        pasteRowBuf_[0] = '\0';
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
    ImGui::PopStyleVar();
}

void App::OnFileDropped(const std::string& path) {
    if (!hasExt(path, { ".db", ".sqlite", ".sqlite3" })) {
        statusMessage_ = "Dropped file isn't a .db/.sqlite/.sqlite3 file";
        statusIsError_ = true;
        return;
    }
    OpenDatabase(path);
}

void App::OpenDatabase(const std::string& path) {
    std::string err;
    if (!db_.open(path, err)) {
        statusMessage_ = "Failed to open: " + err;
        statusIsError_ = true;
        return;
    }
    statusMessage_.clear();
    statusIsError_ = false;
    currentTable_.clear();
    currentColumns_.clear();
    pendingEdits_.clear();
    currentPage_ = QueryResult{};
    columnFilterBuf_.clear();
    lastSeenColumnFilters_.clear();
    committedColumnFilters_.clear();
    currentFilteredCount_ = -1;
    requestSeq_++;
    RefreshObjects();
    RememberRecentFile(path);
}

void App::RememberRecentFile(const std::string& pathIn) {
    std::string path = pathIn;
    auto& recent = Settings::Get().recentFiles;
    recent.erase(std::remove(recent.begin(), recent.end(), path), recent.end());
    recent.insert(recent.begin(), path);
    if ((int)recent.size() > Settings::kMaxRecentFiles)
        recent.resize(Settings::kMaxRecentFiles);
    Settings::Save();
}

void App::RefreshObjects() {
    std::string err;
    objects_ = db_.listObjects(err);
    if (!err.empty()) {
        statusMessage_ = err;
        statusIsError_ = true;
    }
}

void App::SelectTable(const std::string& name) {
    currentTable_ = name;
    pendingEdits_.clear();
    pendingDeletes_.clear();
    hasPendingNewRow_ = false;
    editingKey_.clear();
    offset_ = 0;
    sortColumn_.clear();

    std::string err;
    currentColumns_ = db_.getColumns(name, err);
    currentIsView_ = false;
    currentTableRowCount_ = -1;
    for (auto& o : objects_) {
        if (o.name == name) {
            currentIsView_ = o.isView;
            currentTableRowCount_ = o.rowCount;
            break;
        }
    }
    currentHasRowid_ = !currentIsView_ && db_.tableHasRowid(name);

    columnFilterBuf_.assign(currentColumns_.size(), {});
    lastSeenColumnFilters_.assign(currentColumns_.size(), std::string());
    committedColumnFilters_.assign(currentColumns_.size(), std::string());
    currentFilteredCount_ = -1;

    UI::ResetAnim(kTableFadeAnimId, 0.0f);
    ReloadCurrentPage();
}

void App::ClearColumnFilters() {
    for (auto& buf : columnFilterBuf_) buf[0] = '\0';
    lastSeenColumnFilters_.assign(columnFilterBuf_.size(), std::string());
    committedColumnFilters_.assign(columnFilterBuf_.size(), std::string());
    offset_ = 0;
    ReloadCurrentPage();
}

bool App::AnyFilterActive() const {
    for (auto& s : committedColumnFilters_)
        if (!s.empty()) return true;
    return false;
}

std::string App::ActiveFilterSummary() const {
    std::string out;
    for (size_t i = 0; i < currentColumns_.size() && i < committedColumnFilters_.size(); i++) {
        if (committedColumnFilters_[i].empty()) continue;
        if (!out.empty()) out += ", ";
        out += currentColumns_[i].name + "='" + committedColumnFilters_[i] + "'";
    }
    return out;
}

std::pair<std::string, std::vector<std::string>> App::BuildFilterWhereAndParams() const {
    std::vector<std::string> clauses;
    std::vector<std::string> params;
    for (size_t i = 0; i < currentColumns_.size() && i < committedColumnFilters_.size(); i++) {
        const std::string& term = committedColumnFilters_[i];
        if (term.empty()) continue;
        std::string ident = QuoteIdent(currentColumns_[i].name);
        std::string placeholder = "?" + std::to_string(params.size() + 1);
        if (isNumericType(currentColumns_[i].type))
            clauses.push_back("CAST(" + ident + " AS TEXT) LIKE " + placeholder + " ESCAPE '\\'");
        else
            clauses.push_back(ident + " LIKE " + placeholder + " ESCAPE '\\'");
        params.push_back("%" + escapeLikePattern(term) + "%");
    }
    if (clauses.empty()) return { "", {} };
    std::string where = "(";
    for (size_t i = 0; i < clauses.size(); i++) {
        if (i) where += " AND ";
        where += clauses[i];
    }
    where += ")";
    return { where, params };
}

void App::ReloadCurrentPage() {
    if (currentTable_.empty()) return;

    long long id = ++requestSeq_;
    loading_ = true;

    std::string table = currentTable_;
    int limit = kLimitOptions[limitIndex_];
    int off = offset_;
    std::string orderBy = sortColumn_;
    bool asc = sortAsc_;
    auto [whereClause, whereParams] = BuildFilterWhereAndParams();
    bool hasFilter = !whereClause.empty();

    inFlightLoads_++;
    std::thread([this, id, table, limit, off, orderBy, asc, hasFilter, whereClause, whereParams]() {
        QueryResult page = db_.fetchPage(table, limit, off, orderBy, asc, whereClause, whereParams);
        long long filteredCount = hasFilter ? db_.countRows(table, whereClause, whereParams) : -1;
        {
            std::lock_guard<std::mutex> lock(loadMutex_);
            if (id == requestSeq_.load()) {
                pendingPage_ = std::move(page);
                pendingFilteredCount_ = filteredCount;
                resultId_ = id;
                resultReady_ = true;
            }
        }
        inFlightLoads_--;
    }).detach();
}

void App::PollLoadResult() {
    std::lock_guard<std::mutex> lock(loadMutex_);
    if (!resultReady_) return;
    currentPage_ = std::move(pendingPage_);
    currentFilteredCount_ = pendingFilteredCount_;
    resultReady_ = false;
    if (resultId_ == requestSeq_.load())
        loading_ = false;
}

void App::TickFilterDebounce() {
    if (currentTable_.empty() || columnFilterBuf_.empty()) return;
    std::vector<std::string> live(columnFilterBuf_.size());
    for (size_t i = 0; i < columnFilterBuf_.size(); i++) live[i] = columnFilterBuf_[i].data();

    auto now = std::chrono::steady_clock::now();
    if (live != lastSeenColumnFilters_) {
        lastSeenColumnFilters_ = live;
        lastKeystroke_ = now;
    }
    if (live != committedColumnFilters_) {
        double idleMs = std::chrono::duration<double, std::milli>(now - lastKeystroke_).count();
        if (idleMs >= kDebounceMs) {
            committedColumnFilters_ = live;
            offset_ = 0;
            ReloadCurrentPage();
        }
    }
}

void App::TickGlobalSearchDebounce() {
    std::string live(globalSearchBuf_);
    auto now = std::chrono::steady_clock::now();
    if (live != lastSeenGlobalSearch_) {
        lastSeenGlobalSearch_ = live;
        lastGlobalSearchKeystroke_ = now;
    }
    if (live != committedGlobalSearch_) {
        double idleMs = std::chrono::duration<double, std::milli>(now - lastGlobalSearchKeystroke_).count();
        if (idleMs >= kDebounceMs) {
            committedGlobalSearch_ = live;
            RunGlobalSearch(committedGlobalSearch_);
        }
    }
}

void App::RunGlobalSearch(const std::string& term) {
    globalSearchResults_.clear();
    if (term.empty() || !db_.isOpen()) return;
    UI::ResetAnim(kSearchResultsFadeAnimId, 0.0f);

    const int kMaxRowsPerTable = 30;
    const int kMaxGroups = 200;
    std::string termLower = toLower(term);
    std::string pattern = "%" + escapeLikePattern(term) + "%";

    for (auto& obj : objects_) {
        if ((int)globalSearchResults_.size() >= kMaxGroups) break;
        std::string err;
        std::vector<ColumnInfo> cols = db_.getColumns(obj.name, err);
        if (cols.empty()) continue;

        std::vector<std::string> clauses, params;
        for (auto& col : cols) {
            std::string ident = QuoteIdent(col.name);
            std::string placeholder = "?" + std::to_string(params.size() + 1);
            clauses.push_back(isNumericType(col.type)
                ? "CAST(" + ident + " AS TEXT) LIKE " + placeholder + " ESCAPE '\\'"
                : ident + " LIKE " + placeholder + " ESCAPE '\\'");
            params.push_back(pattern);
        }
        std::string where = "(";
        for (size_t i = 0; i < clauses.size(); i++) { if (i) where += " OR "; where += clauses[i]; }
        where += ")";

        QueryResult page = db_.fetchPage(obj.name, kMaxRowsPerTable, 0, "", true, where, params);
        if (!page.success || page.rows.empty()) continue;

        int ncols = (int)page.columns.size();
        std::map<std::string, SearchMatch> byColumn;
        for (size_t r = 0; r < page.rows.size(); r++) {
            for (int c = 0; c < ncols; c++) {
                size_t idx = r * (size_t)ncols + c;
                if (idx >= page.isNull.size() || page.isNull[idx]) continue;
                const std::string& cell = page.rows[r][c];
                if (toLower(cell).find(termLower) == std::string::npos) continue;
                SearchMatch& m = byColumn[page.columns[c]];
                if (m.matchCount == 0) {
                    m.table = obj.name;
                    m.column = page.columns[c];
                    m.sample = cell;
                    for (char& ch : m.sample) if (ch == '\n' || ch == '\r') ch = ' ';
                    if (m.sample.size() > 60) m.sample = m.sample.substr(0, 60) + "...";
                }
                m.matchCount++;
            }
        }
        for (auto& [colName, m] : byColumn) {
            globalSearchResults_.push_back(m);
            if ((int)globalSearchResults_.size() >= kMaxGroups) break;
        }
    }
}

void App::JumpToSearchMatch(const SearchMatch& match) {
    SelectTable(match.table);
    std::string term = committedGlobalSearch_;
    for (size_t i = 0; i < currentColumns_.size(); i++) {
        if (currentColumns_[i].name != match.column) continue;
        snprintf(columnFilterBuf_[i].data(), columnFilterBuf_[i].size(), "%s", term.c_str());
        lastSeenColumnFilters_[i] = term;
        committedColumnFilters_[i] = term;
        break;
    }
    offset_ = 0;
    ReloadCurrentPage();

    globalSearchBuf_[0] = '\0';
    lastSeenGlobalSearch_.clear();
    committedGlobalSearch_.clear();
    globalSearchResults_.clear();
}

void App::DrawGlobalSearchBar() {
    if (!db_.isOpen()) return;
    ImGui::SetNextItemWidth(320);
    UI::IconInputTextWithHint(UI::IconKind::Search, "##globalsearch", "Search everywhere (every table & column)...",
                               globalSearchBuf_, sizeof(globalSearchBuf_));
    if (committedGlobalSearch_.empty()) return;

    UI::PushSecondaryFont();
    if (globalSearchResults_.empty())
        ImGui::TextDisabled("No matches for \"%s\"", committedGlobalSearch_.c_str());
    else
        ImGui::TextDisabled("%d match%s for \"%s\" across every table/view", (int)globalSearchResults_.size(),
                             globalSearchResults_.size() == 1 ? "" : "es", committedGlobalSearch_.c_str());
    UI::PopSecondaryFont();
    if (globalSearchResults_.empty()) return;

    float h = std::min(220.0f, ImGui::GetTextLineHeightWithSpacing() * 2.0f * (float)globalSearchResults_.size() +
                                ImGui::GetStyle().FramePadding.y * 2.0f);
    float resultsFadeT = UI::Animate(kSearchResultsFadeAnimId, 1.0f, UI::kContentFadeSpeed);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, resultsFadeT);
    ImGui::BeginChild("##globalsearchresults", ImVec2(0, h), ImGuiChildFlags_AlwaysUseWindowPadding);
    for (size_t i = 0; i < globalSearchResults_.size(); i++) {
        const SearchMatch& m = globalSearchResults_[i];
        ImGui::PushID((int)i);
        char label[400];
        snprintf(label, sizeof(label), "%s -> %s\n%lld match%s - e.g. \"%s\"",
                 m.table.c_str(), m.column.c_str(), m.matchCount, m.matchCount == 1 ? "" : "es", m.sample.c_str());
        if (UI::SelectableAnimated(label, false, ImVec2(0, 0), UI::IconKind::Table))
            JumpToSearchMatch(m);
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::GetColorU32(UI::Color::BorderSubtle()),
                ImGui::GetStyle().ChildRounding);
    ImGui::PopStyleVar();
    ImGui::Dummy(ImVec2(0, 4));
}

void App::ApplyPendingEdits() {
    std::string err;

    for (long long rowid : pendingDeletes_) {
        std::string e;
        if (!db_.deleteRow(currentTable_, rowid, e))
            err += e + "\n";
    }
    for (auto it = pendingEdits_.begin(); it != pendingEdits_.end(); ) {
        if (pendingDeletes_.count(it->second.rowid)) it = pendingEdits_.erase(it);
        else ++it;
    }
    pendingDeletes_.clear();

    if (hasPendingNewRow_) {
        std::vector<Database::ColumnValue> values;
        for (auto& [key, edit] : pendingEdits_)
            if (edit.rowid == kNewRowId) values.push_back({ edit.column, edit.newValue, edit.setNull });

        std::string insertErr;
        if (db_.insertRow(currentTable_, values, insertErr)) {
            hasPendingNewRow_ = false;
            for (auto it = pendingEdits_.begin(); it != pendingEdits_.end(); ) {
                if (it->second.rowid == kNewRowId) it = pendingEdits_.erase(it);
                else ++it;
            }
        } else {
            err += "New row: " + insertErr + "\n";
        }
    }

    for (auto it = pendingEdits_.begin(); it != pendingEdits_.end(); ) {
        if (it->second.rowid == kNewRowId) { ++it; continue; }
        std::string e;
        if (!db_.updateCell(currentTable_, it->second.rowid, it->second.column, it->second.newValue, it->second.setNull, e))
            err += e + "\n";
        it = pendingEdits_.erase(it);
    }

    if (!err.empty()) {
        statusMessage_ = "Some edits failed: " + err;
        statusIsError_ = true;
    }
    RefreshObjects();
    ReloadCurrentPage();
}

void App::RevertPendingEdits() {
    pendingEdits_.clear();
    pendingDeletes_.clear();
    hasPendingNewRow_ = false;
    editingKey_.clear();
}

void App::AddRow() {
    hasPendingNewRow_ = true;
}

void App::ImportPastedRow(const std::string& text) {
    if (currentPage_.columns.empty()) return;
    std::vector<std::string> parts = SplitRowText(text);

    hasPendingNewRow_ = true;
    for (int i = 0; i < (int)parts.size() && i < (int)currentPage_.columns.size(); i++) {
        const std::string& col = currentPage_.columns[i];
        if (parts[i].empty() && i < (int)currentColumns_.size() && currentColumns_[i].pk &&
            toLower(currentColumns_[i].type).find("int") != std::string::npos)
            continue; // leave the integer primary key blank so SQLite auto-assigns a rowid
        std::string key = std::to_string(kNewRowId) + "|" + col;
        pendingEdits_[key] = PendingEdit{ kNewRowId, col, parts[i], false };
    }
}

void App::Render() {
    PollLoadResult();
    TickFilterDebounce();
    TickGlobalSearchDebounce();
    UI::TickThemeTransition();

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + UI::kTitleBarHeight));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - UI::kTitleBarHeight));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##MainWindow", nullptr, flags);
    ImGui::PopStyleVar(2);

    DrawTopBar();
    DrawSettingsPopup();
    DrawOpenFileDialog();
    DrawImportRowDialog();
    ImGui::Separator();
    DrawGlobalSearchBar();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 12));
    auto drawObjects = [&](ImVec2 size) {
        UI::DrawPanelChrome(ImGui::GetCursorScreenPos(), size);
        ImGui::BeginChild("##left", size, ImGuiChildFlags_AlwaysUseWindowPadding);
        DrawLeftPanel();
        ImGui::EndChild();
    };
    auto drawTable = [&](ImVec2 size) {
        UI::DrawPanelChrome(ImGui::GetCursorScreenPos(), size);
        ImGui::BeginChild("##center", size, ImGuiChildFlags_AlwaysUseWindowPadding);
        DrawCenterPanel();
        ImGui::EndChild();
    };

    ImVec2 avail = ImGui::GetContentRegionAvail();
    bool stacked = (currentLayoutPreset_ == LayoutPreset::Stacked || currentLayoutPreset_ == LayoutPreset::StackedReversed);
    bool reversed = (currentLayoutPreset_ == LayoutPreset::SideBySideReversed || currentLayoutPreset_ == LayoutPreset::StackedReversed);

    if (currentLayoutPreset_ == LayoutPreset::TableFocus) {
        drawTable(avail);
    } else if (currentLayoutPreset_ == LayoutPreset::ObjectsFocus) {
        drawObjects(avail);
    } else if (stacked) {
        float objectsH = avail.y * 0.35f;
        float tableH = avail.y - objectsH - ImGui::GetStyle().ItemSpacing.y;
        if (!reversed) { drawObjects(ImVec2(avail.x, objectsH)); drawTable(ImVec2(avail.x, tableH)); }
        else            { drawTable(ImVec2(avail.x, tableH)); drawObjects(ImVec2(avail.x, objectsH)); }
    } else {
        float tableW = avail.x - leftWidth_ - ImGui::GetStyle().ItemSpacing.x;
        if (!reversed) {
            drawObjects(ImVec2(leftWidth_, avail.y));
            ImGui::SameLine();
            drawTable(ImVec2(tableW, avail.y));
        } else {
            drawTable(ImVec2(tableW, avail.y));
            ImGui::SameLine();
            drawObjects(ImVec2(leftWidth_, avail.y));
        }
    }
    ImGui::PopStyleVar();

    ImGui::End();
}

void App::DrawTopBar() {
    UI::ButtonVariant openVariant = db_.isOpen() ? UI::ButtonVariant::Secondary : UI::ButtonVariant::Primary;
    if (UI::Button("Open Database...", ImVec2(0, 0), openVariant, UI::IconKind::Database))
        OpenFileDialog();
    ImGui::SameLine();
    if (UI::Button("##history", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Refresh)) {
        ImGui::OpenPopup("##historypopup");
        UI::ResetAnim(ImGui::GetID("##historypopup"), 0.0f);
    }
    std::string historyClick;
    float historyOpenT = UI::Animate(ImGui::GetID("##historypopup"), 1.0f, UI::kPopupOpenSpeed);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, historyOpenT);
    if (ImGui::BeginPopup("##historypopup")) {
        auto& recent = Settings::Get().recentFiles;
        UI::PanelHeaderTitle("Recent Files", UI::IconKind::History);
        UI::PanelHeaderDivider();
        if (recent.empty()) {
            UI::PushSecondaryFont();
            ImGui::TextDisabled("No recent files yet");
            UI::PopSecondaryFont();
        } else {
            for (size_t i = 0; i < recent.size(); i++) {
                ImGui::PushID((int)i);
                const std::string& path = recent[i];
                size_t slash = path.find_last_of("/\\");
                std::string base = (slash == std::string::npos) ? path : path.substr(slash + 1);
                std::string label = base + "\n" + path;
                if (UI::SelectableAnimated(label.c_str(), path == db_.path(), ImVec2(360, 0), UI::IconKind::Database)) {
                    historyClick = path;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
            ImGui::Dummy(ImVec2(0, 4));
            UI::PanelHeaderDivider();
            if (UI::Button("Clear history")) {
                recent.clear();
                Settings::Save();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    if (!historyClick.empty())
        OpenDatabase(historyClick);
    ImGui::SameLine();
    if (UI::Button("##settings", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Gear))
        showSettings_ = true;
    ImGui::SameLine();
    DrawUpdateBadge();
    ImGui::SameLine();
    UI::PushSecondaryFont();
    ImGui::TextDisabled("or drag & drop a .db / .sqlite / .sqlite3 file onto this window");

    if (db_.isOpen()) {
        int tables = 0, views = 0;
        for (auto& o : objects_) (o.isView ? views : tables)++;
        long long rowsShown = currentPage_.success ? (long long)currentPage_.rows.size() : 0;

        std::string full = db_.path();
        size_t slash = full.find_last_of("/\\");
        std::string base = (slash == std::string::npos) ? full : full.substr(slash + 1);
        std::string line = base + "   |   " + formatSize(db_.fileSizeBytes()) +
               "   |   " + std::to_string(tables) + " tables   |   " + std::to_string(views) + " views   |   " +
               std::to_string(rowsShown) + " rows shown   |   " + std::to_string((long long)pendingEdits_.size()) + " pending edits";
        ImGui::TextDisabled("%s", line.c_str());
    } else {
        ImGui::TextDisabled("No database open");
    }
    UI::PopSecondaryFont();

    if (!statusMessage_.empty()) {
        ImGuiID fadeId = ImGui::GetID("##statusFade");
        if (statusMessage_ != lastSeenStatusMessage_) {
            lastSeenStatusMessage_ = statusMessage_;
            UI::ResetAnim(fadeId, 0.0f);
        }
        float fadeT = UI::Animate(fadeId, 1.0f, UI::kContentFadeSpeed);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fadeT);
        ImGui::TextColored(statusIsError_ ? UI::Color::Error() : UI::Color::Success(), "%s", statusMessage_.c_str());
        ImGui::PopStyleVar();
    } else {
        lastSeenStatusMessage_.clear();
    }
}

void App::StartUpdateApply() {
    updateApplying_.store(true);
    Updater::UpdateInfo info = Updater::Result();
    inFlightLoads_.fetch_add(1);
    std::thread([this, info]() {
        std::string err;
        if (!Updater::DownloadAndApply(info, err)) {
            std::lock_guard<std::mutex> lock(updateErrorMutex_);
            updateErrorPending_ = "Update failed: " + err;
            updateErrorReady_ = true;
            updateApplying_.store(false);
        }
        inFlightLoads_.fetch_sub(1);
    }).detach();
}

void App::DrawUpdateBadge() {
    {
        std::lock_guard<std::mutex> lock(updateErrorMutex_);
        if (updateErrorReady_) {
            statusMessage_ = updateErrorPending_;
            statusIsError_ = true;
            updateErrorReady_ = false;
        }
    }

    if (!Updater::Checked() || !Updater::Result().available) return;
    bool silent = Settings::Get().silentUpdates;

    if (updateApplying_.load()) {
        if (!silent) {
            ImGui::BeginDisabled();
            UI::Button("Updating...", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Refresh);
            ImGui::EndDisabled();
        }
        return;
    }

    if (silent) {
        if (updateTriggered_ || !pendingEdits_.empty() || hasPendingNewRow_) return;
        updateTriggered_ = true;
        StartUpdateApply();
        return;
    }

    std::string label = "Update to v" + Updater::Result().latestVersion;
    if (UI::Button(label.c_str(), ImVec2(0, 0), UI::ButtonVariant::Success, UI::IconKind::Refresh))
        StartUpdateApply();
}

void App::DrawSettingsPopup() {
    ImGuiID openAnimId = ImGui::GetID("##SettingsOpenAnim");
    if (showSettings_) {
        ImGui::OpenPopup("Settings");
        showSettings_ = false;
        UI::ResetAnim(openAnimId, 0.0f);
    }
    float openT = UI::Animate(openAnimId, 1.0f, UI::kPopupOpenSpeed);

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    center.y += (1.0f - openT) * 18.0f;
    ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGuiWindowFlags popupFlags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, openT);
    if (!ImGui::BeginPopupModal("Settings", nullptr, popupFlags)) {
        ImGui::PopStyleVar();
        return;
    }

    const float themeGridWidth = 760.0f;

    UI::PanelHeaderTitle("Settings", UI::IconKind::Gear);
    float closeBtnW = ImGui::GetTextLineHeight() + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SameLine(themeGridWidth - closeBtnW);
    if (UI::Button("##closesettings", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Close))
        ImGui::CloseCurrentPopup();
    UI::PanelHeaderDivider();

    UI::PanelHeaderTitle("Appearance", UI::IconKind::None);
    UI::PanelHeaderDivider();

    ImGui::TextUnformatted("Theme");
    const int cols = 4;
    int themeCount = UI::ThemeCount();
    int currentTheme = UI::GetThemeIndex();

    ImGuiStyle& style = ImGui::GetStyle();
    const float swatchH = 72.0f;
    int rows = (themeCount + cols - 1) / cols;
    float gridHeight = rows * swatchH + (rows > 0 ? (rows - 1) * style.ItemSpacing.y : 0.0f);
    float maxVisibleHeight = 4.4f * swatchH;
    bool willScroll = gridHeight > maxVisibleHeight;

    float cellW = (themeGridWidth - (willScroll ? style.ScrollbarSize : 0.0f) - style.ItemSpacing.x * (cols - 1)) / cols;
    ImGui::BeginChild("##themegrid", ImVec2(themeGridWidth, std::min(gridHeight, maxVisibleHeight)), true);
    for (int i = 0; i < themeCount; i++) {
        const UI::ThemeSpec& t = UI::GetThemeSpec(i);
        bool selected = (i == currentTheme);
        if (ThemeSwatch(t, selected, ImVec2(cellW, swatchH))) {
            UI::SetThemeIndex(i);
            Settings::Get().themeIndex = i;
            Settings::Save();
        }
        if ((i + 1) % cols != 0 && i + 1 < themeCount) ImGui::SameLine();
    }
    ImGui::EndChild();

    ImGui::Dummy(ImVec2(0, 8));
    UI::PanelHeaderTitle("Layout", UI::IconKind::ListHeader);
    UI::PanelHeaderDivider();

    ImGui::TextUnformatted("Panel arrangement");
    static const char* kPresetNames[] = {
        "Side by Side", "Side by Side (Reversed)", "Stacked", "Stacked (Reversed)",
        "Wide Objects Panel", "Narrow Objects Panel", "Table Focus (hide Objects)", "Objects Focus (hide Table)"
    };
    int presetIdx = (int)currentLayoutPreset_;
    ImGui::SetNextItemWidth(240);
    if (ImGui::BeginCombo("##layoutpreset", kPresetNames[presetIdx])) {
        for (int i = 0; i < (int)(sizeof(kPresetNames) / sizeof(kPresetNames[0])); i++) {
            bool sel = (i == presetIdx);
            if (ImGui::Selectable(kPresetNames[i], sel)) {
                currentLayoutPreset_ = (LayoutPreset)i;
                if (currentLayoutPreset_ == LayoutPreset::WideObjects) leftWidth_ = 460.0f;
                else if (currentLayoutPreset_ == LayoutPreset::NarrowObjects) leftWidth_ = 200.0f;
                Settings::Get().layoutPreset = i;
                Settings::Get().leftPanelWidth = leftWidth_;
                Settings::Save();
            }
        }
        ImGui::EndCombo();
    }

    bool widthIrrelevant = (currentLayoutPreset_ == LayoutPreset::Stacked || currentLayoutPreset_ == LayoutPreset::StackedReversed ||
                            currentLayoutPreset_ == LayoutPreset::TableFocus || currentLayoutPreset_ == LayoutPreset::ObjectsFocus);
    if (widthIrrelevant) ImGui::BeginDisabled();
    ImGui::SetNextItemWidth(240);
    ImGui::SliderFloat("Object list width", &leftWidth_, 200.0f, 500.0f, "%.0f px");
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        Settings::Get().leftPanelWidth = leftWidth_;
        Settings::Save();
    }
    if (widthIrrelevant) {
        ImGui::EndDisabled();
        UI::PushSecondaryFont();
        ImGui::TextDisabled("(only applies to the side-by-side arrangements)");
        UI::PopSecondaryFont();
    }

    ImGui::Dummy(ImVec2(0, 8));
    UI::PanelHeaderTitle("Updates", UI::IconKind::Refresh);
    UI::PanelHeaderDivider();
    if (UI::Toggle("Install updates automatically", &Settings::Get().silentUpdates))
        Settings::Save();

    UI::PanelHeaderDivider();
    UI::PushSecondaryFont();
    ImGui::TextDisabled("NexoraSQL v%s", NEXORASQL_VERSION);
    UI::PopSecondaryFont();

    ImGui::EndPopup();
    ImGui::PopStyleVar();
}

void App::DrawLeftPanel() {
    UI::PanelHeaderTitle("Objects", UI::IconKind::ListHeader);
    UI::PanelHeaderDivider();

    bool focusFilter = ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_K);
    if (focusFilter) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(-1);
    UI::IconInputTextWithHint(UI::IconKind::Search, "##objfilter", "Filter tables & views (Ctrl+K)",
                               objectFilter_, sizeof(objectFilter_));

    ImGui::BeginChild("##objlist", ImVec2(0, 0), false);
    std::string filterLower = toLower(objectFilter_);
    const std::string& dbPath = db_.path();

    std::vector<ObjectInfo*> sorted;
    for (auto& obj : objects_) sorted.push_back(&obj);
    std::stable_sort(sorted.begin(), sorted.end(), [&](ObjectInfo* a, ObjectInfo* b) {
        bool pa = Settings::IsPinned(dbPath, a->name);
        bool pb = Settings::IsPinned(dbPath, b->name);
        return pa && !pb;
    });

    int shown = 0;
    for (auto* objPtr : sorted) {
        auto& obj = *objPtr;
        if (!filterLower.empty() && toLower(obj.name).find(filterLower) == std::string::npos)
            continue;
        shown++;
        bool pinned = Settings::IsPinned(dbPath, obj.name);
        char label[320];
        std::string countStr = obj.rowCount >= 0 ? std::to_string(obj.rowCount) : "?";
        snprintf(label, sizeof(label), "%s\n%s  *  %s rows%s", obj.name.c_str(), obj.isView ? "view" : "table",
                 countStr.c_str(), pinned ? "  *  pinned" : "");
        bool selected = (currentTable_ == obj.name);
        ImGui::PushID(obj.name.c_str());
        ImGui::SetNextItemAllowOverlap();
        if (UI::SelectableAnimated(label, selected, ImVec2(0, 0), obj.isView ? UI::IconKind::View : UI::IconKind::Table))
            SelectTable(obj.name);
        if (ImGui::BeginPopupContextItem("##rowctx")) {
            if (ImGui::MenuItem(pinned ? "Unpin" : "Pin"))
                Settings::TogglePinned(dbPath, obj.name);
            ImGui::EndPopup();
        }

        ImVec2 rowMin = ImGui::GetItemRectMin(), rowMax = ImGui::GetItemRectMax();
        ImVec2 afterRow = ImGui::GetCursorScreenPos();
        bool rowHovered = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(rowMin, rowMax);
        float rowAmt = UI::AnimateHover(ImGui::GetID("##pinvis"), rowHovered || pinned);
        if (rowAmt > 0.02f) {
            float btn = ImGui::GetFrameHeight();
            ImVec2 bMin(rowMax.x - btn - 6.0f, (rowMin.y + rowMax.y - btn) * 0.5f);
            ImGui::SetCursorScreenPos(bMin);
            bool clicked = ImGui::InvisibleButton("##pin", ImVec2(btn, btn));
            bool btnHovered = ImGui::IsItemHovered();
            float btnAmt = UI::AnimateHover(ImGui::GetID("##pinhover"), btnHovered);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            if (btnAmt > 0.02f)
                dl->AddRectFilled(bMin, ImVec2(bMin.x + btn, bMin.y + btn),
                                  ImGui::GetColorU32(ImVec4(1, 1, 1, 0.10f * btnAmt)), ImGui::GetStyle().FrameRounding);
            ImVec4 muted = UI::Color::TextMuted(), primary = UI::Color::TextPrimary();
            ImVec4 col = pinned ? UI::Color::Accent()
                                : ImVec4(muted.x + (primary.x - muted.x) * btnAmt, muted.y + (primary.y - muted.y) * btnAmt,
                                         muted.z + (primary.z - muted.z) * btnAmt, muted.w + (primary.w - muted.w) * btnAmt);
            col.w *= rowAmt;
            UI::DrawIcon(pinned ? UI::IconKind::PinFilled : UI::IconKind::Pin, dl,
                         ImVec2(bMin.x + btn * 0.5f, bMin.y + btn * 0.5f), btn * 0.55f, ImGui::GetColorU32(col));
            if (btnHovered) ImGui::SetTooltip(pinned ? "Unpin" : "Pin to top");
            if (clicked) Settings::TogglePinned(dbPath, obj.name);
            ImGui::SetCursorScreenPos(afterRow);
        }
        ImGui::PopID();
    }
    if (shown == 0)
        DrawEmptyState(db_.isOpen() ? "No tables or views match" : "Open a database to see its tables", UI::IconKind::ListHeader);
    ImGui::EndChild();
}

void App::DrawCenterPanel() {
    if (!db_.isOpen()) {
        DrawEmptyState("No database open", UI::IconKind::UploadDrop, true);
        return;
    }
    if (currentTable_.empty()) {
        DrawEmptyState("Select a table or view to browse its rows", UI::IconKind::ArrowLeft);
        return;
    }

    UI::PanelHeaderTitle(currentTable_.c_str(), currentIsView_ ? UI::IconKind::View : UI::IconKind::Table);
    ImGui::SameLine();
    UI::PushSecondaryFont();
    ImGui::TextDisabled(currentIsView_ ? "(view, read-only)" : "(table)");
    UI::PopSecondaryFont();
    UI::PanelHeaderDivider();

    bool anyFilter = AnyFilterActive();
    if (anyFilter) {
        ImGui::SameLine(0, 16);
        if (UI::Button("Clear filters")) ClearColumnFilters();
    }
    ImGui::SameLine();
    if (loading_) {
        float r = ImGui::GetTextLineHeight() * 0.4f;
        ImVec2 p = ImGui::GetCursorScreenPos();
        UI::DrawSpinner(ImGui::GetWindowDrawList(), ImVec2(p.x + r, p.y + ImGui::GetTextLineHeight() * 0.5f),
                        r, ImGui::GetColorU32(UI::Color::Accent()), 2.0f);
        ImGui::Dummy(ImVec2(r * 2.0f + 4.0f, ImGui::GetTextLineHeight()));
        ImGui::SameLine();
        UI::PushSecondaryFont();
        ImGui::TextDisabled("Searching...");
        UI::PopSecondaryFont();
    } else if (anyFilter) {
        UI::PushSecondaryFont();
        ImGui::TextDisabled("%lld result(s)", currentFilteredCount_ >= 0 ? currentFilteredCount_ : 0);
        UI::PopSecondaryFont();
    }

    ImGui::SetNextItemWidth(120);
    if (ImGui::BeginCombo("Rows per page", std::to_string(kLimitOptions[limitIndex_]).c_str())) {
        for (int i = 0; i < kLimitCount; i++) {
            bool sel = (i == limitIndex_);
            if (ImGui::Selectable(std::to_string(kLimitOptions[i]).c_str(), sel)) {
                limitIndex_ = i;
                offset_ = 0;
                ReloadCurrentPage();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    bool canPrev = offset_ > 0;
    if (!canPrev) ImGui::BeginDisabled();
    if (UI::Button("< Prev")) { offset_ = std::max(0, offset_ - kLimitOptions[limitIndex_]); ReloadCurrentPage(); }
    if (!canPrev) ImGui::EndDisabled();
    ImGui::SameLine();
    bool canNext = currentPage_.success && (int)currentPage_.rows.size() >= kLimitOptions[limitIndex_];
    if (!canNext) ImGui::BeginDisabled();
    if (UI::Button("Next >")) { offset_ += kLimitOptions[limitIndex_]; ReloadCurrentPage(); }
    if (!canNext) ImGui::EndDisabled();
    ImGui::SameLine();
    long long shown = currentPage_.success ? (long long)currentPage_.rows.size() : 0;
    long long total = anyFilter ? currentFilteredCount_ : currentTableRowCount_;
    UI::PushSecondaryFont();
    if (total >= 0)
        ImGui::Text("Rows %d-%lld of %lld", shown ? offset_ + 1 : 0, (long long)offset_ + shown, total);
    else
        ImGui::Text("Rows %d-%lld", shown ? offset_ + 1 : 0, (long long)offset_ + shown);
    UI::PopSecondaryFont();

    if (currentHasRowid_ && !currentIsView_) {
        ImGui::SameLine(0, 16);
        if (UI::Button("Import row...", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::UploadDrop))
            showImportRowDialog_ = true;
    }

    if (!pendingEdits_.empty() || hasPendingNewRow_ || !pendingDeletes_.empty()) {
        std::vector<std::string> parts;
        if (hasPendingNewRow_) parts.push_back("1 new row");
        if (!pendingEdits_.empty()) parts.push_back(std::to_string(pendingEdits_.size()) + " edit(s)");
        if (!pendingDeletes_.empty()) parts.push_back(std::to_string(pendingDeletes_.size()) + " delete(s)");
        std::string label = "Save";
        for (size_t i = 0; i < parts.size(); i++) label += (i == 0 ? " " : ", ") + parts[i];
        label += "##applyedits";
        if (UI::Button(label.c_str(), ImVec2(0, 0), UI::ButtonVariant::Success))
            ApplyPendingEdits();
        ImGui::SameLine();
        if (UI::Button("Revert")) RevertPendingEdits();
    }

    float tableFadeT = UI::Animate(kTableFadeAnimId, 1.0f, UI::kContentFadeSpeed);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, tableFadeT);
    DrawDataTable();
    ImGui::PopStyleVar();
}

void App::DrawEmptyState(const std::string& message, UI::IconKind icon, bool dropZone) {
    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float margin = 16.0f;
    float wrapWidth = std::max(40.0f, avail.x - margin * 2.0f);
    ImVec2 textSize = ImGui::CalcTextSize(message.c_str(), nullptr, false, wrapWidth);
    float iconSize = 48.0f;
    float gapBelowIcon = icon != UI::IconKind::None ? 14.0f : 0.0f;
    float blockHeight = (icon != UI::IconKind::None ? iconSize + gapBelowIcon : 0.0f) + textSize.y;

    ImVec2 blockCenter(origin.x + avail.x * 0.5f, origin.y + avail.y * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (icon != UI::IconKind::None) {
        ImVec2 iconCenter(blockCenter.x, blockCenter.y - blockHeight * 0.5f + iconSize * 0.5f);
        UI::DrawIcon(icon, dl, iconCenter, iconSize, ImGui::GetColorU32(UI::Color::TextMuted()), 2.0f);
    }
    ImVec2 textPos(blockCenter.x - textSize.x * 0.5f, blockCenter.y - blockHeight * 0.5f + blockHeight - textSize.y);
    ImGui::SetCursorScreenPos(textPos);
    ImGui::PushTextWrapPos(textPos.x + wrapWidth - ImGui::GetWindowPos().x);
    ImGui::TextDisabled("%s", message.c_str());
    ImGui::PopTextWrapPos();

    if (dropZone) {
        ImVec2 mn(origin.x + 8.0f, origin.y + 8.0f);
        ImVec2 mx(origin.x + avail.x - 8.0f, origin.y + avail.y - 8.0f);
        UI::DrawDashedRect(mn, mx, ImGui::GetColorU32(UI::Color::BorderSubtle()));
    }
}

void App::DrawDataTable() {
    if (!currentPage_.success) {
        ImGui::TextColored(UI::Color::Error(), "Query error: %s", currentPage_.error.c_str());
        return;
    }
    if (currentPage_.columns.empty()) {
        ImGui::TextDisabled("(no columns)");
        return;
    }

    bool empty = currentPage_.rows.empty();
    bool editable = currentHasRowid_ && !currentIsView_;
    ImGuiTableFlags tflags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable |
                              ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit;
    int ncols = (int)currentPage_.columns.size();
    int totalCols = ncols + (editable ? 1 : 0);
    ImVec2 tableSize = empty
        ? ImVec2(ImGui::GetContentRegionAvail().x, ImGui::GetFrameHeightWithSpacing() * 3.2f)
        : ImGui::GetContentRegionAvail();
    if (!ImGui::BeginTable("datagrid", totalCols, tflags, tableSize))
        return;

    for (auto& name : currentPage_.columns)
        ImGui::TableSetupColumn(name.c_str(), ImGuiTableColumnFlags_WidthFixed, 150.0f);
    if (editable)
        ImGui::TableSetupColumn("##rowactions", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize, 32.0f);
    ImGui::TableSetupScrollFreeze(0, 2);

    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int c = 0; c < ncols; c++) {
        ImGui::TableSetColumnIndex(c);
        const std::string& name = currentPage_.columns[c];
        std::string type = (c < (int)currentColumns_.size()) ? currentColumns_[c].type : "";
        std::string arrow = (sortColumn_ == name) ? (sortAsc_ ? "  ^" : "  v") : "";
        std::string headerLabel = name + arrow;
        if (UI::SelectableAnimated(headerLabel.c_str(), false)) {
            if (sortColumn_ == name) sortAsc_ = !sortAsc_;
            else { sortColumn_ = name; sortAsc_ = true; }
            offset_ = 0;
            ReloadCurrentPage();
        }
        if (!type.empty()) {
            UI::PushSecondaryFont();
            ImGui::TextDisabled("%s", type.c_str());
            UI::PopSecondaryFont();
        }
    }

    ImGui::TableNextRow();
    for (int c = 0; c < ncols; c++) {
        ImGui::TableSetColumnIndex(c);
        if (c >= (int)columnFilterBuf_.size()) continue;
        ImGui::PushID(c);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##colfilter", "filter...", columnFilterBuf_[c].data(), columnFilterBuf_[c].size());
        UI::DrawFocusRingIfActive();
        ImGui::PopID();
    }

    auto drawCell = [&](long long rowid, int c, const std::string& baseValue, bool baseIsNull) {
        ImGui::PushID(c);
        std::string key = std::to_string(rowid) + "|" + currentPage_.columns[c];
        auto pendingIt = pendingEdits_.find(key);

        if (editable && editingKey_ == key) {
            ImGui::SetNextItemWidth(-1);
            if (editFocusPending_) { ImGui::SetKeyboardFocusHere(); editFocusPending_ = false; }
            bool enter = ImGui::InputText("##e", editBuf_, sizeof(editBuf_),
                                            ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
            if (enter || ImGui::IsItemDeactivated()) {
                PendingEdit pe{ rowid, currentPage_.columns[c], editBuf_, false };
                pendingEdits_[key] = pe;
                editingKey_.clear();
            }
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) editingKey_.clear();
        } else {
            std::string display;
            bool showNull = baseIsNull;
            if (pendingIt != pendingEdits_.end()) {
                display = pendingIt->second.newValue;
                showNull = pendingIt->second.setNull;
            } else {
                display = baseValue;
            }

            ImVec2 cellStart = ImGui::GetCursorScreenPos();
            ImGui::Selectable("##cell", false);
            bool dbl = editable && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            ImGui::SetCursorScreenPos(cellStart);
            const std::string& colTerm = (c < (int)committedColumnFilters_.size()) ? committedColumnFilters_[c] : std::string();
            if (showNull)
                ImGui::TextDisabled("NULL");
            else
                drawHighlightedText(display.empty() ? " " : display, colTerm);

            if (dbl) {
                editingKey_ = key;
                std::string initial = (pendingIt != pendingEdits_.end()) ? pendingIt->second.newValue : baseValue;
                snprintf(editBuf_, sizeof(editBuf_), "%s", initial.c_str());
                editFocusPending_ = true;
            }
        }
        ImGui::PopID();
    };

    if (!empty) {
        ImGuiListClipper clipper;
        clipper.Begin((int)currentPage_.rows.size());
        while (clipper.Step()) {
            for (int r = clipper.DisplayStart; r < clipper.DisplayEnd; r++) {
                ImGui::TableNextRow();
                auto& row = currentPage_.rows[r];
                long long rowid = currentPage_.rowids[r];
                bool pendingDelete = pendingDeletes_.count(rowid) > 0;
                if (pendingDelete)
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImVec4(0.55f, 0.14f, 0.14f, 0.35f)));
                ImGui::PushID(r);
                for (int c = 0; c < ncols; c++) {
                    ImGui::TableSetColumnIndex(c);
                    bool isNullCell = currentPage_.isNull[(size_t)r * ncols + c];
                    drawCell(rowid, c, row[c], isNullCell);
                }
                if (editable) {
                    ImGui::TableSetColumnIndex(ncols);
                    if (pendingDelete) {
                        if (UI::Button("##undodel", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::History))
                            pendingDeletes_.erase(rowid);
                    } else {
                        if (UI::Button("##del", ImVec2(0, 0), UI::ButtonVariant::Secondary, UI::IconKind::Trash))
                            pendingDeletes_.insert(rowid);
                    }
                }
                ImGui::PopID();
            }
        }
    }

    if (editable && hasPendingNewRow_) {
        ImGui::TableNextRow();
        ImGui::PushID("##newrow");
        for (int c = 0; c < ncols; c++) {
            ImGui::TableSetColumnIndex(c);
            drawCell(kNewRowId, c, "", false);
        }
        ImGui::PopID();
    } else if (editable) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::PushStyleColor(ImGuiCol_Text, UI::Color::TextMuted());
        if (ImGui::Selectable("+ Add row", false, ImGuiSelectableFlags_SpanAllColumns))
            AddRow();
        ImGui::PopStyleColor();
    }

    ImGui::EndTable();

    if (empty && !editable) {
        std::string summary = ActiveFilterSummary();
        DrawEmptyState(summary.empty() ? "No rows" : ("No results for " + summary));
    }
}

