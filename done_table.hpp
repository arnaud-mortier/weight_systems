#ifndef DONE_TABLE_HPP
#define DONE_TABLE_HPP

#include <sqlite3.h>

#include <cstdio>
#include <cstdlib>
#include <string>

namespace done_table {

inline void fail(sqlite3* db, const char* what) {
    std::fprintf(stderr, "error: %s: %s\n", what, sqlite3_errmsg(db));
    std::exit(EXIT_FAILURE);
}

inline void exec(sqlite3* db, const char* sql) {
    char* err = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        std::fprintf(stderr, "error: %s: %s\n", sql, err ? err : sqlite3_errmsg(db));
        sqlite3_free(err);
        std::exit(EXIT_FAILURE);
    }
}

inline void ensure_table(sqlite3* db) {
    exec(db,
         "CREATE TABLE IF NOT EXISTS Done ("
         " n         INTEGER NOT NULL,"
         " relations TEXT    NOT NULL,"
         " PRIMARY KEY (n, relations)"
         ")");
}

inline bool contains(sqlite3* db, sqlite3_int64 n, const std::string& relations) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "SELECT 1 FROM Done WHERE n = ?1 AND relations = ?2",
                           -1, &stmt, nullptr) != SQLITE_OK)
        fail(db, "cannot prepare Done lookup");
    sqlite3_bind_int64(stmt, 1, n);
    sqlite3_bind_text(stmt, 2, relations.c_str(),
                      static_cast<int>(relations.size()), SQLITE_TRANSIENT);
    const bool found = sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_finalize(stmt);
    return found;
}

inline void record(sqlite3* db, sqlite3_int64 n, const std::string& relations) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "INSERT INTO Done (n, relations) VALUES (?1, ?2)",
                           -1, &stmt, nullptr) != SQLITE_OK)
        fail(db, "cannot prepare Done insert");
    sqlite3_bind_int64(stmt, 1, n);
    sqlite3_bind_text(stmt, 2, relations.c_str(),
                      static_cast<int>(relations.size()), SQLITE_TRANSIENT);
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        fail(db, "cannot insert into Done");
    }
    sqlite3_finalize(stmt);
}

inline bool check_and_record(sqlite3* db, sqlite3_int64 n, const std::string& relations) {
    ensure_table(db);
    exec(db, "BEGIN IMMEDIATE");
    if (contains(db, n, relations)) {
        exec(db, "ROLLBACK");
        return false;
    }
    record(db, n, relations);
    exec(db, "COMMIT");
    return true;
}

}  // namespace done_table

#endif
