// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/traceability.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

namespace aerotest {

namespace {

std::vector<std::string> split_csv_line(std::string_view line) {
    std::vector<std::string> fields;
    std::string current;
    bool in_quotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (ch == '"') {
            if (in_quotes && i + 1 < line.size() && line[i + 1] == '"') {
                current.push_back('"');
                ++i;
            } else {
                in_quotes = !in_quotes;
            }
        } else if (ch == ',' && !in_quotes) {
            fields.push_back(std::move(current));
            current.clear();
        } else if (ch != '\r') {
            current.push_back(ch);
        }
    }
    fields.push_back(std::move(current));
    return fields;
}

void write_csv_field(std::ostream& out, std::string_view field) {
    const bool needs_quotes = field.find(',') != std::string_view::npos ||
                              field.find('"') != std::string_view::npos ||
                              field.find('\n') != std::string_view::npos;
    if (!needs_quotes) {
        out << field;
        return;
    }
    out << '"';
    for (const char ch : field) {
        if (ch == '"') {
            out << "\"\"";
        } else {
            out << ch;
        }
    }
    out << '"';
}

bool extract_json_string(std::string_view text, std::size_t& pos, std::string& out) {
    if (pos >= text.size() || text[pos] != '"') {
        return false;
    }
    ++pos;
    std::string result;
    while (pos < text.size()) {
        const char ch = text[pos++];
        if (ch == '"') {
            out = std::move(result);
            return true;
        }
        if (ch == '\\') {
            if (pos >= text.size()) {
                return false;
            }
            const char esc = text[pos++];
            switch (esc) {
            case '"':
                result.push_back('"');
                break;
            case '\\':
                result.push_back('\\');
                break;
            case 'n':
                result.push_back('\n');
                break;
            default:
                result.push_back(esc);
                break;
            }
        } else {
            result.push_back(ch);
        }
    }
    return false;
}

bool find_json_key_string(std::string_view obj, std::string_view key, std::string& out) {
    const std::string needle = "\"" + std::string(key) + "\":";
    const std::size_t found = obj.find(needle);
    if (found == std::string_view::npos) {
        return false;
    }
    std::size_t pos = found + needle.size();
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) {
        ++pos;
    }
    return extract_json_string(obj, pos, out);
}

bool find_json_key_bool(std::string_view obj, std::string_view key, bool& out) {
    const std::string needle = "\"" + std::string(key) + "\":";
    const std::size_t found = obj.find(needle);
    if (found == std::string_view::npos) {
        return false;
    }
    std::size_t pos = found + needle.size();
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) {
        ++pos;
    }
    if (obj.substr(pos, 4) == "true") {
        out = true;
        return true;
    }
    if (obj.substr(pos, 5) == "false") {
        out = false;
        return true;
    }
    return false;
}

} // namespace

const char* to_string(VerificationStatus status) {
    switch (status) {
    case VerificationStatus::Verified:
        return "verified";
    case VerificationStatus::Failed:
        return "failed";
    case VerificationStatus::Unverified:
        return "unverified";
    }
    return "unknown";
}

Status TraceabilityMatrix::load_csv_text(std::string_view csv) {
    std::istringstream in{std::string(csv)};
    std::string line;
    if (!std::getline(in, line)) {
        return Status::failure(Error::InvalidArgument, "requirements CSV is empty");
    }

    std::vector<RequirementEntry> parsed;
    while (std::getline(in, line)) {
        if (line.empty() || line == "\r") {
            continue;
        }
        const std::vector<std::string> cols = split_csv_line(line);
        if (cols.size() < 4U || cols[0].empty()) {
            return Status::failure(Error::InvalidArgument,
                                   "requirements CSV row must have at least 4 columns");
        }
        RequirementEntry entry;
        entry.id = cols[0];
        entry.description = cols[1];
        entry.component = cols[2];
        entry.verification_method = cols[3];
        parsed.push_back(std::move(entry));
    }

    entries_ = std::move(parsed);
    return Status::success();
}

Status TraceabilityMatrix::load_csv(const std::filesystem::path& path) {
    std::ifstream in{path};
    if (!in.is_open()) {
        return Status::failure(Error::Io, "failed to open requirements CSV: " + path.string());
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return load_csv_text(text);
}

void TraceabilityMatrix::record_result(const ScenarioResult& result) {
    for (const CheckResult& check : result.checks) {
        if (check.requirement_id.empty()) {
            continue;
        }
        for (RequirementEntry& entry : entries_) {
            if (entry.id != check.requirement_id) {
                continue;
            }
            const std::string test_ref = result.scenario_name + "::" + check.name;
            if (std::find(entry.tests.begin(), entry.tests.end(), test_ref) == entry.tests.end()) {
                entry.tests.push_back(test_ref);
            }
            if (check.passed) {
                ++entry.passed_checks;
            } else {
                ++entry.failed_checks;
            }
            entry.status = entry.failed_checks > 0U ? VerificationStatus::Failed
                                                    : VerificationStatus::Verified;
        }
    }
}

Status TraceabilityMatrix::ingest_json_text(std::string_view json) {
    ScenarioResult result;
    if (!find_json_key_string(json, "name", result.scenario_name)) {
        return Status::failure(Error::InvalidArgument, "JSON results missing scenario name");
    }

    const std::size_t checks_pos = json.find("\"checks\":[");
    if (checks_pos == std::string_view::npos) {
        return Status::failure(Error::InvalidArgument, "JSON results missing checks array");
    }

    std::size_t pos = checks_pos + std::string_view{"\"checks\":["}.size();
    while (pos < json.size()) {
        const std::size_t obj_start = json.find('{', pos);
        if (obj_start == std::string_view::npos) {
            break;
        }
        bool in_string = false;
        std::size_t obj_end = obj_start + 1;
        while (obj_end < json.size()) {
            const char ch = json[obj_end];
            if (ch == '\\' && in_string) {
                obj_end += 2;
                continue;
            }
            if (ch == '"') {
                in_string = !in_string;
            } else if (ch == '}' && !in_string) {
                break;
            }
            ++obj_end;
        }
        if (obj_end >= json.size()) {
            return Status::failure(Error::InvalidArgument, "unterminated check object in JSON");
        }

        const std::string_view obj = json.substr(obj_start, obj_end - obj_start + 1);
        CheckResult check;
        if (!find_json_key_string(obj, "name", check.name) ||
            !find_json_key_bool(obj, "passed", check.passed)) {
            return Status::failure(Error::InvalidArgument, "malformed check object in JSON");
        }
        (void)find_json_key_string(obj, "requirement", check.requirement_id);
        (void)find_json_key_string(obj, "detail", check.detail);
        result.checks.push_back(std::move(check));

        pos = obj_end + 1;
    }

    record_result(result);
    return Status::success();
}

Status TraceabilityMatrix::ingest_json_file(const std::filesystem::path& path) {
    std::ifstream in{path};
    if (!in.is_open()) {
        return Status::failure(Error::Io, "failed to open results JSON: " + path.string());
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return ingest_json_text(text);
}

Status TraceabilityMatrix::write_csv(std::ostream& out) const {
    out << "requirement_id,description,component,verification_method,status,passed_checks,"
           "failed_checks,tests\n";
    for (const RequirementEntry& entry : entries_) {
        write_csv_field(out, entry.id);
        out << ',';
        write_csv_field(out, entry.description);
        out << ',';
        write_csv_field(out, entry.component);
        out << ',';
        write_csv_field(out, entry.verification_method);
        out << ',' << to_string(entry.status) << ',' << entry.passed_checks << ','
            << entry.failed_checks << ',';
        std::string joined;
        for (std::size_t i = 0; i < entry.tests.size(); ++i) {
            if (i > 0U) {
                joined += "; ";
            }
            joined += entry.tests[i];
        }
        write_csv_field(out, joined);
        out << '\n';
    }
    if (!out) {
        return Status::failure(Error::Io, "failed to write traceability CSV");
    }
    return Status::success();
}

Status TraceabilityMatrix::write_markdown(std::ostream& out) const {
    out << "# Requirements Traceability Report\n\n";
    out << "- **Total requirements:** " << entries_.size() << '\n';
    out << "- **Verified:** " << count(VerificationStatus::Verified) << '\n';
    out << "- **Failed:** " << count(VerificationStatus::Failed) << '\n';
    out << "- **Unverified:** " << count(VerificationStatus::Unverified) << "\n\n";
    out << "| Requirement | Component | Method | Status | Passed | Failed | Evidence |\n";
    out << "| --- | --- | --- | --- | ---: | ---: | --- |\n";
    for (const RequirementEntry& entry : entries_) {
        out << "| " << entry.id << " | " << entry.component << " | " << entry.verification_method
            << " | " << to_string(entry.status) << " | " << entry.passed_checks << " | "
            << entry.failed_checks << " | ";
        if (entry.tests.empty()) {
            out << "(none)";
        } else {
            for (std::size_t i = 0; i < entry.tests.size(); ++i) {
                if (i > 0U) {
                    out << ", ";
                }
                out << entry.tests[i];
            }
        }
        out << " |\n";
    }
    if (!out) {
        return Status::failure(Error::Io, "failed to write traceability Markdown");
    }
    return Status::success();
}

std::size_t TraceabilityMatrix::count(VerificationStatus status) const noexcept {
    std::size_t total = 0;
    for (const RequirementEntry& entry : entries_) {
        if (entry.status == status) {
            ++total;
        }
    }
    return total;
}

} // namespace aerotest
