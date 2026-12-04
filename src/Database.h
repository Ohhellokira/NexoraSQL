#pragma once
#include <string>
#include <vector>

struct sqlite3;

struct ColumnInfo {
    std::string name;
    std::string type;
    bool pk = false;
    bool notnull = false;
};

struct ObjectInfo {
    std::string name;
    bool isView = false;
    long long rowCount = -1;
};

struct QueryResult {
    bool success = false;
    std::string error;
    std::vector<std::string> columns;
    std::vector<std::vector<std::string>> rows;
    std::vector<bool> isNull;
    std::vector<long long> rowids;
    double elapsedMs = 0.0;
    long long changes = -1;
};

std::string QuoteIdent(const std::string& ident);

class Database {
public:
    ~Database();

    bool open(const std::string& path, std::string& err);
    void close();
    bool isOpen() const { return db_ != nullptr; }
    const std::string& path() const { return path_; }
    long long fileSizeBytes() const;

    std::vector<ObjectInfo> listObjects(std::string& err);
    std::vector<ColumnInfo> getColumns(const std::string& table, std::string& err);
    bool tableHasRowid(const std::string& table);

    QueryResult fetchPage(const std::string& table, int limit, int offset,
                           const std::string& orderBy, bool asc,
                           const std::string& whereClause, const std::vector<std::string>& whereParams);

    long long countRows(const std::string& table, const std::string& whereClause,
                         const std::vector<std::string>& whereParams);

    bool updateCell(const std::string& table, long long rowid, const std::string& col,
                     const std::string& newVal, bool setNull, std::string& err);
    bool insertRow(const std::string& table, std::string& err);

    struct ColumnValue {
        std::string column;
        std::string value;
        bool isNull;
    };
    bool insertRow(const std::string& table, const std::vector<ColumnValue>& values, std::string& err);
    bool deleteRow(const std::string& table, long long rowid, std::string& err);

private:
    sqlite3* db_ = nullptr;
    std::string path_;
};
