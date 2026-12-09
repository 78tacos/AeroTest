// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/status.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace aerotest {

enum class LogSeverity { Info, Warning, Error };

[[nodiscard]] const char* to_string(LogSeverity severity);

struct LogEvent {
    std::chrono::nanoseconds timestamp{0};
    std::string run_id;
    LogSeverity severity{LogSeverity::Info};
    std::string protocol;
    std::string source;
    std::string destination;
    std::uint32_t message_id{0};
    std::vector<std::uint8_t> raw_data;
    std::string detail;
};

/// Structured JSONL event logger with zero external dependencies.
class EventLogger {
  public:
    EventLogger(std::ostream& out, std::string run_id);

    EventLogger(const EventLogger&) = delete;
    EventLogger& operator=(const EventLogger&) = delete;

    Status log(const LogEvent& event);

    [[nodiscard]] std::size_t count() const noexcept { return count_; }
    [[nodiscard]] const std::string& run_id() const noexcept { return run_id_; }

  private:
    std::ostream& out_;
    std::string run_id_;
    std::size_t count_{0};
};

} // namespace aerotest
