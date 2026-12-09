// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/event_log.hpp"

#include <array>
#include <string_view>
#include <utility>

namespace aerotest {

namespace {

void write_json_escaped(std::ostream& out, std::string_view text) {
    for (const char ch : text) {
        switch (ch) {
        case '\\':
            out << "\\\\";
            break;
        case '"':
            out << "\\\"";
            break;
        case '\n':
            out << "\\n";
            break;
        default:
            out << ch;
            break;
        }
    }
}

void write_hex_bytes(std::ostream& out, const std::vector<std::uint8_t>& bytes) {
    static constexpr std::array<char, 16> kHex{'0', '1', '2', '3', '4', '5', '6', '7',
                                               '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i > 0U) {
            out << ' ';
        }
        const std::uint8_t byte = bytes[i];
        out << kHex[(byte >> 4U) & 0x0FU] << kHex[byte & 0x0FU];
    }
}

} // namespace

const char* to_string(LogSeverity severity) {
    switch (severity) {
    case LogSeverity::Info:
        return "info";
    case LogSeverity::Warning:
        return "warning";
    case LogSeverity::Error:
        return "error";
    }
    return "unknown";
}

EventLogger::EventLogger(std::ostream& out, std::string run_id)
    : out_(out), run_id_(std::move(run_id)) {}

Status EventLogger::log(const LogEvent& event) {
    const std::string_view effective_run_id = event.run_id.empty() ? run_id_ : event.run_id;
    out_ << "{\"timestamp_ns\":" << event.timestamp.count() << ",\"run_id\":\"";
    write_json_escaped(out_, effective_run_id);
    out_ << "\",\"severity\":\"" << to_string(event.severity) << "\",\"protocol\":\"";
    write_json_escaped(out_, event.protocol);
    out_ << "\",\"source\":\"";
    write_json_escaped(out_, event.source);
    out_ << "\",\"destination\":\"";
    write_json_escaped(out_, event.destination);
    out_ << "\",\"message_id\":" << event.message_id << ",\"raw_hex\":\"";
    write_hex_bytes(out_, event.raw_data);
    out_ << "\",\"detail\":\"";
    write_json_escaped(out_, event.detail);
    out_ << "\"}\n";

    if (!out_) {
        return Status::failure(Error::Io, "failed to write structured event log");
    }
    ++count_;
    return Status::success();
}

} // namespace aerotest
