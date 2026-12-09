// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/results_store.hpp"

#include <sqlite3.h>
#include <string>
#include <utility>

namespace aerotest {

namespace {

std::string sqlite_error(sqlite3* db, const char* context) {
    const char* msg = db != nullptr ? sqlite3_errmsg(db) : "database not open";
    return std::string(context) + ": " + (msg != nullptr ? msg : "unknown sqlite error");
}

std::string column_text(sqlite3_stmt* stmt, int col) {
    const unsigned char* raw = sqlite3_column_text(stmt, col);
    return raw != nullptr ? std::string(reinterpret_cast<const char*>(raw)) : std::string{};
}

} // namespace

ResultsStore::~ResultsStore() {
    (void)close();
}

Status ResultsStore::open(const std::filesystem::path& path) {
    if (path.empty()) {
        return Status::failure(Error::InvalidArgument, "database path must not be empty");
    }
    if (is_open()) {
        (void)close();
    }

    sqlite3* handle = nullptr;
    if (sqlite3_open(path.c_str(), &handle) != SQLITE_OK) {
        const std::string detail = sqlite_error(handle, "sqlite3_open");
        if (handle != nullptr) {
            sqlite3_close(handle);
        }
        return Status::failure(Error::Io, detail);
    }

    constexpr const char* kSchemaSql =
        "PRAGMA foreign_keys = ON;"
        "CREATE TABLE IF NOT EXISTS runs ("
        "  run_id TEXT PRIMARY KEY,"
        "  scenario_name TEXT NOT NULL,"
        "  timestamp_utc TEXT NOT NULL,"
        "  passed INTEGER NOT NULL,"
        "  total_checks INTEGER NOT NULL,"
        "  failed_checks INTEGER NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS checks ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  run_id TEXT NOT NULL,"
        "  name TEXT NOT NULL,"
        "  requirement_id TEXT NOT NULL,"
        "  passed INTEGER NOT NULL,"
        "  detail TEXT NOT NULL,"
        "  FOREIGN KEY(run_id) REFERENCES runs(run_id) ON DELETE CASCADE"
        ");";

    char* err_msg = nullptr;
    if (sqlite3_exec(handle, kSchemaSql, nullptr, nullptr, &err_msg) != SQLITE_OK) {
        const std::string detail = err_msg != nullptr ? std::string(err_msg) : "schema init failed";
        sqlite3_free(err_msg);
        sqlite3_close(handle);
        return Status::failure(Error::Io, "sqlite3_exec(schema): " + detail);
    }

    db_ = handle;
    return Status::success();
}

Status ResultsStore::close() {
    if (db_ == nullptr) {
        return Status::success();
    }
    sqlite3_close(db_);
    db_ = nullptr;
    return Status::success();
}

Status ResultsStore::save_run(const std::string& run_id, const std::string& timestamp_utc,
                              const ScenarioResult& result) {
    if (!is_open()) {
        return Status::failure(Error::NotOpen, "results store is not open");
    }
    if (run_id.empty()) {
        return Status::failure(Error::InvalidArgument, "run_id must not be empty");
    }

    if (sqlite3_exec(db_, "BEGIN TRANSACTION;", nullptr, nullptr, nullptr) != SQLITE_OK) {
        return Status::failure(Error::Io, sqlite_error(db_, "BEGIN TRANSACTION"));
    }

    auto rollback = [this]() { (void)sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr); };

    sqlite3_stmt* run_stmt = nullptr;
    constexpr const char* kInsertRun =
        "INSERT INTO runs (run_id, scenario_name, timestamp_utc, passed, total_checks, "
        "failed_checks) VALUES (?, ?, ?, ?, ?, ?);";
    if (sqlite3_prepare_v2(db_, kInsertRun, -1, &run_stmt, nullptr) != SQLITE_OK) {
        rollback();
        return Status::failure(Error::Io, sqlite_error(db_, "prepare(insert run)"));
    }

    sqlite3_bind_text(run_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(run_stmt, 2, result.scenario_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(run_stmt, 3, timestamp_utc.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(run_stmt, 4, result.passed() ? 1 : 0);
    sqlite3_bind_int64(run_stmt, 5, static_cast<sqlite3_int64>(result.checks.size()));
    sqlite3_bind_int64(run_stmt, 6, static_cast<sqlite3_int64>(result.failure_count()));

    if (sqlite3_step(run_stmt) != SQLITE_DONE) {
        const std::string detail = sqlite_error(db_, "step(insert run)");
        sqlite3_finalize(run_stmt);
        rollback();
        return Status::failure(Error::Io, detail);
    }
    sqlite3_finalize(run_stmt);

    sqlite3_stmt* check_stmt = nullptr;
    constexpr const char* kInsertCheck =
        "INSERT INTO checks (run_id, name, requirement_id, passed, detail) "
        "VALUES (?, ?, ?, ?, ?);";
    if (sqlite3_prepare_v2(db_, kInsertCheck, -1, &check_stmt, nullptr) != SQLITE_OK) {
        rollback();
        return Status::failure(Error::Io, sqlite_error(db_, "prepare(insert check)"));
    }

    for (const CheckResult& check : result.checks) {
        sqlite3_reset(check_stmt);
        sqlite3_clear_bindings(check_stmt);
        sqlite3_bind_text(check_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(check_stmt, 2, check.name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(check_stmt, 3, check.requirement_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(check_stmt, 4, check.passed ? 1 : 0);
        sqlite3_bind_text(check_stmt, 5, check.detail.c_str(), -1, SQLITE_TRANSIENT);

        if (sqlite3_step(check_stmt) != SQLITE_DONE) {
            const std::string detail = sqlite_error(db_, "step(insert check)");
            sqlite3_finalize(check_stmt);
            rollback();
            return Status::failure(Error::Io, detail);
        }
    }
    sqlite3_finalize(check_stmt);

    if (sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, nullptr) != SQLITE_OK) {
        const std::string detail = sqlite_error(db_, "COMMIT");
        rollback();
        return Status::failure(Error::Io, detail);
    }
    return Status::success();
}

Status ResultsStore::load_run(const std::string& run_id, ScenarioResult& out) {
    if (!is_open()) {
        return Status::failure(Error::NotOpen, "results store is not open");
    }

    sqlite3_stmt* run_stmt = nullptr;
    constexpr const char* kSelectRun = "SELECT scenario_name FROM runs WHERE run_id = ?;";
    if (sqlite3_prepare_v2(db_, kSelectRun, -1, &run_stmt, nullptr) != SQLITE_OK) {
        return Status::failure(Error::Io, sqlite_error(db_, "prepare(select run)"));
    }
    sqlite3_bind_text(run_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);

    const int rc = sqlite3_step(run_stmt);
    if (rc != SQLITE_ROW) {
        sqlite3_finalize(run_stmt);
        return Status::failure(Error::InvalidArgument, "run_id not found: " + run_id);
    }

    ScenarioResult loaded;
    loaded.scenario_name = column_text(run_stmt, 0);
    sqlite3_finalize(run_stmt);

    sqlite3_stmt* check_stmt = nullptr;
    constexpr const char* kSelectChecks =
        "SELECT name, passed, detail, requirement_id FROM checks WHERE run_id = ? ORDER BY id ASC;";
    if (sqlite3_prepare_v2(db_, kSelectChecks, -1, &check_stmt, nullptr) != SQLITE_OK) {
        return Status::failure(Error::Io, sqlite_error(db_, "prepare(select checks)"));
    }
    sqlite3_bind_text(check_stmt, 1, run_id.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(check_stmt) == SQLITE_ROW) {
        CheckResult check;
        check.name = column_text(check_stmt, 0);
        check.passed = sqlite3_column_int(check_stmt, 1) != 0;
        check.detail = column_text(check_stmt, 2);
        check.requirement_id = column_text(check_stmt, 3);
        loaded.checks.push_back(std::move(check));
    }
    sqlite3_finalize(check_stmt);

    out = std::move(loaded);
    return Status::success();
}

Status ResultsStore::list_runs(std::vector<RunSummary>& out) {
    if (!is_open()) {
        return Status::failure(Error::NotOpen, "results store is not open");
    }

    sqlite3_stmt* stmt = nullptr;
    constexpr const char* kSelectAll =
        "SELECT run_id, scenario_name, timestamp_utc, passed, total_checks, failed_checks "
        "FROM runs ORDER BY rowid ASC;";
    if (sqlite3_prepare_v2(db_, kSelectAll, -1, &stmt, nullptr) != SQLITE_OK) {
        return Status::failure(Error::Io, sqlite_error(db_, "prepare(list runs)"));
    }

    std::vector<RunSummary> summaries;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        RunSummary row;
        row.run_id = column_text(stmt, 0);
        row.scenario_name = column_text(stmt, 1);
        row.timestamp_utc = column_text(stmt, 2);
        row.passed = sqlite3_column_int(stmt, 3) != 0;
        row.total_checks = static_cast<std::size_t>(sqlite3_column_int64(stmt, 4));
        row.failed_checks = static_cast<std::size_t>(sqlite3_column_int64(stmt, 5));
        summaries.push_back(std::move(row));
    }
    sqlite3_finalize(stmt);

    out = std::move(summaries);
    return Status::success();
}

} // namespace aerotest
