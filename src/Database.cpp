#include "Database.h"
#include "sqlite3.h"
#include <chrono>
#include <cstdio>
#include <sys/stat.h>

std::string QuoteIdent(const std::string& ident) {
    std::string out = "\"";
    for (char c : ident) {
        if (c == '"') out += '"';
        out += c;
    }
    out += "\"";
    return out;
}

namespace {
    void populateColumns(sqlite3_stmt* stmt, int firstCol, QueryResult& out) {
        int n = sqlite3_column_count(stmt);
        for (int i = firstCol; i < n; i++)
            out.columns.push_back(sqlite3_column_name(stmt, i));
    }

    void appendRowData(sqlite3_stmt* stmt, int firstCol, QueryResult& out) {
        int n = sqlite3_column_count(stmt);
        std::vector<std::string> row;
        for (int i = firstCol; i < n; i++) {
            if (sqlite3_column_type(stmt, i) == SQLITE_NULL) {
                row.push_back("");
                out.isNull.push_back(true);
            } else {
                const unsigned char* txt = sqlite3_column_text(stmt, i);
                row.push_back(txt ? reinterpret_cast<const char*>(txt) : "");
                out.isNull.push_back(false);
            }
        }
        out.rows.push_back(std::move(row));
    }
}

Database::~Database() { close(); }

bool Database::open(const std::string& path, std::string& err) {
    close();
    sqlite3* handle = nullptr;
    int rc = sqlite3_open_v2(path.c_str(), &handle, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    if (rc != SQLITE_OK) {
        err = handle ? sqlite3_errmsg(handle) : "failed to open database";
        if (handle) sqlite3_close(handle);
        return false;
    }
    sqlite3_stmt* stmt = nullptr;
    rc = sqlite3_prepare_v2(handle, "SELECT count(*) FROM sqlite_master", -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        err = sqlite3_errmsg(handle);
        sqlite3_close(handle);
        return false;
    }
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    db_ = handle;
    path_ = path;
    sqlite3_busy_timeout(db_, 3000);
    return true;
}

void Database::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
    path_.clear();
}

long long Database::fileSizeBytes() const {
    if (path_.empty()) return 0;
    struct stat st{};
    if (stat(path_.c_str(), &st) == 0) return (long long)st.st_size;
    return 0;
}

std::vector<ObjectInfo> Database::listObjects(std::string& err) {
    std::vector<ObjectInfo> out;
    if (!db_) return out;
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT name, type FROM sqlite_master "
                       "WHERE type IN ('table','view') AND name NOT LIKE 'sqlite_%' "
                       "ORDER BY type, name COLLATE NOCASE";
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(db_);
        return out;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ObjectInfo info;
        info.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        std::string type = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        info.isView = (type == "view");
        out.push_back(std::move(info));
    }
    sqlite3_finalize(stmt);

    for (auto& obj : out) {
        std::string countSql = "SELECT count(*) FROM " + QuoteIdent(obj.name);
        sqlite3_stmt* cstmt = nullptr;
        if (sqlite3_prepare_v2(db_, countSql.c_str(), -1, &cstmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(cstmt) == SQLITE_ROW)
                obj.rowCount = sqlite3_column_int64(cstmt, 0);
        }
        sqlite3_finalize(cstmt);
    }
    return out;
}

std::vector<ColumnInfo> Database::getColumns(const std::string& table, std::string& err) {
    std::vector<ColumnInfo> out;
    if (!db_) return out;
    std::string sql = "PRAGMA table_info(" + QuoteIdent(table) + ")";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(db_);
        return out;
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        ColumnInfo col;
        col.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        const unsigned char* t = sqlite3_column_text(stmt, 2);
        col.type = t ? reinterpret_cast<const char*>(t) : "";
        col.notnull = sqlite3_column_int(stmt, 3) != 0;
        col.pk = sqlite3_column_int(stmt, 5) != 0;
        out.push_back(std::move(col));
    }
    sqlite3_finalize(stmt);
    return out;
}

bool Database::tableHasRowid(const std::string& table) {
    if (!db_) return false;
    std::string sql = "SELECT rowid FROM " + QuoteIdent(table) + " LIMIT 1";
    sqlite3_stmt* stmt = nullptr;
    bool has = false;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        has = true;
    }
    sqlite3_finalize(stmt);
    return has;
}

QueryResult Database::fetchPage(const std::string& table, int limit, int offset,
                                 const std::string& orderBy, bool asc,
                                 const std::string& whereClause, const std::vector<std::string>& whereParams) {
    QueryResult out;
    if (!db_) { out.error = "no database open"; return out; }
    auto t0 = std::chrono::steady_clock::now();

    bool hasRowid = tableHasRowid(table);
    bool hasWhere = !whereClause.empty();
    int base = (int)whereParams.size();

    std::string sql = "SELECT ";
    if (hasRowid) sql += "rowid AS __rowid__, ";
    sql += "* FROM " + QuoteIdent(table);
    if (hasWhere)
        sql += " WHERE " + whereClause;
    if (!orderBy.empty())
        sql += " ORDER BY " + QuoteIdent(orderBy) + (asc ? " ASC" : " DESC");
    sql += " LIMIT ?" + std::to_string(base + 1) + " OFFSET ?" + std::to_string(base + 2);

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        out.error = sqlite3_errmsg(db_);
        return out;
    }
    for (int i = 0; i < base; i++)
        sqlite3_bind_text(stmt, i + 1, whereParams[i].c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, base + 1, limit);
    sqlite3_bind_int(stmt, base + 2, offset);

    int firstDataCol = hasRowid ? 1 : 0;
    populateColumns(stmt, firstDataCol, out);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        out.rowids.push_back(hasRowid ? sqlite3_column_int64(stmt, 0) : -1);
        appendRowData(stmt, firstDataCol, out);
    }
    sqlite3_finalize(stmt);
    out.success = true;
    auto t1 = std::chrono::steady_clock::now();
    out.elapsedMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return out;
}

long long Database::countRows(const std::string& table, const std::string& whereClause,
                               const std::vector<std::string>& whereParams) {
    if (!db_) return -1;
    bool hasWhere = !whereClause.empty();
    std::string sql = "SELECT COUNT(*) FROM " + QuoteIdent(table);
    if (hasWhere) sql += " WHERE " + whereClause;

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return -1;
    for (size_t i = 0; i < whereParams.size(); i++)
        sqlite3_bind_text(stmt, (int)i + 1, whereParams[i].c_str(), -1, SQLITE_TRANSIENT);

    long long count = -1;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        count = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return count;
}

bool Database::updateCell(const std::string& table, long long rowid, const std::string& col,
                           const std::string& newVal, bool setNull, std::string& err) {
    if (!db_) { err = "no database open"; return false; }
    std::string sql = "UPDATE " + QuoteIdent(table) + " SET " + QuoteIdent(col) +
                       " = ?1 WHERE rowid = ?2";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(db_);
        return false;
    }
    if (setNull)
        sqlite3_bind_null(stmt, 1);
    else
        sqlite3_bind_text(stmt, 1, newVal.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, rowid);
    int rc = sqlite3_step(stmt);
    bool ok = (rc == SQLITE_DONE);
    if (!ok) err = sqlite3_errmsg(db_);
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::insertRow(const std::string& table, std::string& err) {
    if (!db_) { err = "no database open"; return false; }
    std::string sql = "INSERT INTO " + QuoteIdent(table) + " DEFAULT VALUES";
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    bool ok = (rc == SQLITE_OK);
    if (!ok) {
        err = errMsg ? errMsg : "insert failed";
        sqlite3_free(errMsg);
    }
    return ok;
}

bool Database::insertRow(const std::string& table, const std::vector<ColumnValue>& values, std::string& err) {
    if (!db_) { err = "no database open"; return false; }
    if (values.empty()) return insertRow(table, err);

    std::string sql = "INSERT INTO " + QuoteIdent(table) + " (";
    for (size_t i = 0; i < values.size(); i++) {
        if (i) sql += ", ";
        sql += QuoteIdent(values[i].column);
    }
    sql += ") VALUES (";
    for (size_t i = 0; i < values.size(); i++) {
        if (i) sql += ", ";
        sql += "?" + std::to_string(i + 1);
    }
    sql += ")";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(db_);
        return false;
    }
    for (size_t i = 0; i < values.size(); i++) {
        if (values[i].isNull)
            sqlite3_bind_null(stmt, (int)i + 1);
        else
            sqlite3_bind_text(stmt, (int)i + 1, values[i].value.c_str(), -1, SQLITE_TRANSIENT);
    }
    int rc = sqlite3_step(stmt);
    bool ok = (rc == SQLITE_DONE);
    if (!ok) err = sqlite3_errmsg(db_);
    sqlite3_finalize(stmt);
    return ok;
}

bool Database::deleteRow(const std::string& table, long long rowid, std::string& err) {
    if (!db_) { err = "no database open"; return false; }
    std::string sql = "DELETE FROM " + QuoteIdent(table) + " WHERE rowid = ?1";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        err = sqlite3_errmsg(db_);
        return false;
    }
    sqlite3_bind_int64(stmt, 1, rowid);
    int rc = sqlite3_step(stmt);
    bool ok = (rc == SQLITE_DONE);
    if (!ok) err = sqlite3_errmsg(db_);
    sqlite3_finalize(stmt);
    return ok;
}
