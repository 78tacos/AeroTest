// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/test_runner.hpp"

#include <utility>

namespace aerotest {

TestRunner::TestRunner(Bus& bus) : bus_(bus) {}

CheckResult TestRunner::expect_message(std::string name, const Message& expected,
                                       std::chrono::milliseconds timeout) {
    Message actual;
    const Status status = bus_.receive(actual, timeout);
    if (!status.ok()) {
        std::string detail = std::string(to_string(status.code));
        if (!status.detail.empty()) {
            detail += ": " + status.detail;
        }
        CheckResult result{std::move(name), false, std::move(detail)};
        report_.checks.push_back(result);
        return result;
    }

    if (actual.id != expected.id || actual.id_kind != expected.id_kind ||
        actual.remote_request != expected.remote_request || actual.data != expected.data) {
        CheckResult result{std::move(name), false, "received frame did not match expected frame"};
        report_.checks.push_back(result);
        return result;
    }

    CheckResult result{std::move(name), true, {}};
    report_.checks.push_back(result);
    return result;
}

CheckResult TestRunner::expect_echo(std::string name, const Message& outbound,
                                    std::chrono::milliseconds timeout) {
    if (!bus_.is_open()) {
        CheckResult result{std::move(name), false, "bus is not open"};
        report_.checks.push_back(result);
        return result;
    }

    const Message copy = outbound;
    const Status sent = bus_.send(copy);
    if (!sent.ok()) {
        std::string detail = std::string(to_string(sent.code));
        if (!sent.detail.empty()) {
            detail += ": " + sent.detail;
        }
        CheckResult result{std::move(name), false, std::move(detail)};
        report_.checks.push_back(result);
        return result;
    }

    return expect_message(std::move(name), copy, timeout);
}

} // namespace aerotest
