// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/results_writer.hpp"
#include "aerotest/status.hpp"

#include <cstddef>
#include <filesystem>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace aerotest {

enum class VerificationStatus { Verified, Failed, Unverified };

[[nodiscard]] const char* to_string(VerificationStatus status);

struct RequirementEntry {
    std::string id;
    std::string description;
    std::string component;
    std::string verification_method;
    VerificationStatus status{VerificationStatus::Unverified};
    std::vector<std::string> tests;
    std::size_t passed_checks{0};
    std::size_t failed_checks{0};
};

/// Requirements traceability matrix linking requirement IDs to test results.
class TraceabilityMatrix {
  public:
    Status load_csv_text(std::string_view csv);
    Status load_csv(const std::filesystem::path& path);

    void record_result(const ScenarioResult& result);

    /// Ingest one JSON file produced by `JsonResultsWriter`.
    Status ingest_json_text(std::string_view json);
    Status ingest_json_file(const std::filesystem::path& path);

    Status write_csv(std::ostream& out) const;
    Status write_markdown(std::ostream& out) const;

    [[nodiscard]] const std::vector<RequirementEntry>& entries() const noexcept { return entries_; }
    [[nodiscard]] std::size_t count(VerificationStatus status) const noexcept;

  private:
    std::vector<RequirementEntry> entries_;
};

} // namespace aerotest
