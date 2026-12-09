// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/event_log.hpp"

#include <chrono>
#include <sstream>

using aerotest::EventLogger;
using aerotest::LogEvent;
using aerotest::LogSeverity;

TEST(EventLogger, WritesStructuredJsonLineWithHexPayload) {
    std::ostringstream out;
    EventLogger logger{out, "run-001"};

    LogEvent event;
    event.timestamp = std::chrono::nanoseconds{12345};
    event.severity = LogSeverity::Warning;
    event.protocol = "can";
    event.source = "engine";
    event.destination = "bus";
    event.message_id = 0x201U;
    event.raw_data = {0x60U, 0x09U, 0x5AU, 0x00U};
    event.detail = "dropped \"reply\"";

    ASSERT_TRUE(logger.log(event).ok());
    EXPECT_EQ(logger.count(), 1U);
    EXPECT_EQ(
        out.str(),
        R"({"timestamp_ns":12345,"run_id":"run-001","severity":"warning","protocol":"can","source":"engine","destination":"bus","message_id":513,"raw_hex":"60 09 5A 00","detail":"dropped \"reply\""})"
        "\n");
}
