// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/results_writer.hpp"

#include <string_view>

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

void write_xml_escaped(std::ostream& out, std::string_view text) {
    for (const char ch : text) {
        switch (ch) {
        case '&':
            out << "&amp;";
            break;
        case '<':
            out << "&lt;";
            break;
        case '>':
            out << "&gt;";
            break;
        case '"':
            out << "&quot;";
            break;
        default:
            out << ch;
            break;
        }
    }
}

} // namespace

Status JsonResultsWriter::write(const ScenarioResult& result, std::ostream& out) const {
    out << "{\"name\":\"";
    write_json_escaped(out, result.scenario_name);
    out << "\",\"passed\":" << (result.passed() ? "true" : "false") << ",\"checks\":[";
    for (std::size_t i = 0; i < result.checks.size(); ++i) {
        if (i > 0) {
            out << ',';
        }
        const CheckResult& check = result.checks[i];
        out << "{\"name\":\"";
        write_json_escaped(out, check.name);
        out << "\",\"passed\":" << (check.passed ? "true" : "false") << ",\"requirement\":\"";
        write_json_escaped(out, check.requirement_id);
        out << "\",\"detail\":\"";
        write_json_escaped(out, check.detail);
        out << "\"}";
    }
    out << "]}\n";
    if (!out) {
        return Status::failure(Error::Io, "failed to write JSON results");
    }
    return Status::success();
}

Status JunitResultsWriter::write(const ScenarioResult& result, std::ostream& out) const {
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    out << "<testsuite name=\"";
    write_xml_escaped(out, result.scenario_name);
    out << "\" tests=\"" << result.checks.size() << "\" failures=\"" << result.failure_count()
        << "\">\n";
    for (const CheckResult& check : result.checks) {
        out << "  <testcase name=\"";
        write_xml_escaped(out, check.name);
        out << "\" classname=\"";
        write_xml_escaped(out, check.requirement_id);
        if (check.passed) {
            out << "\"/>\n";
        } else {
            out << "\">\n";
            out << "    <failure message=\"failed\">";
            write_xml_escaped(out, check.detail);
            out << "</failure>\n";
            out << "  </testcase>\n";
        }
    }
    out << "</testsuite>\n";
    if (!out) {
        return Status::failure(Error::Io, "failed to write JUnit results");
    }
    return Status::success();
}

Status MarkdownResultsWriter::write(const ScenarioResult& result, std::ostream& out) const {
    const std::size_t total = result.checks.size();
    const std::size_t failed = result.failure_count();
    const std::size_t passed = total - failed;

    out << "# Verification Report: " << result.scenario_name << "\n\n";
    out << "- **Result:** " << (result.passed() ? "PASSED" : "FAILED") << '\n';
    out << "- **Checks:** " << passed << '/' << total << " passed (" << failed << " failed)\n\n";
    out << "| Check | Requirement | Result | Detail |\n";
    out << "| --- | --- | --- | --- |\n";
    for (const CheckResult& check : result.checks) {
        out << "| " << check.name << " | "
            << (check.requirement_id.empty() ? "-" : check.requirement_id) << " | "
            << (check.passed ? "PASS" : "FAIL") << " | " << check.detail << " |\n";
    }
    if (!out) {
        return Status::failure(Error::Io, "failed to write Markdown results");
    }
    return Status::success();
}

} // namespace aerotest
