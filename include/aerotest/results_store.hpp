// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/results_writer.hpp"
#include "aerotest/status.hpp"

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

struct sqlite3;

namespace aerotest {

/// Summary row for one persisted scenario run.
struct RunSummary {
    std::string run_id;
    std::string scenario_name;
    std::string timestamp_utc;
    bool passed{false};
    std::size_t total_checks{0};
    std::size_t failed_checks{0};
};

/// SQLite-backed persistence for scenario test runs and individual check evidence.
class ResultsStore {
  public:
    ResultsStore() = default;
    ~ResultsStore();

    ResultsStore(const ResultsStore&) = delete;
    ResultsStore& operator=(const ResultsStore&) = delete;

    [[nodiscard]] bool is_open() const noexcept { return db_ != nullptr; }

    /// Open (or create) the SQLite database at `path` and initialize schema.
    /// Pass `":memory:"` for an in-memory test database.
    Status open(const std::filesystem::path& path);
    Status close();

    Status save_run(const std::string& run_id, const std::string& timestamp_utc,
                    const ScenarioResult& result);

    Status load_run(const std::string& run_id, ScenarioResult& out);

    Status list_runs(std::vector<RunSummary>& out);

  private:
    sqlite3* db_{nullptr};
};

} // namespace aerotest
