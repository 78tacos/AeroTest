// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/mil1553.hpp"

#include <optional>
#include <vector>

using aerotest::BusChannel;
using aerotest::CommandWord;
using aerotest::DataWord;
using aerotest::EngineRemoteTerminal;
using aerotest::Error;
using aerotest::Mil1553BusController;
using aerotest::Mil1553Monitor;
using aerotest::Status;
using aerotest::StatusWord;

TEST(Mil1553Words, CommandWordEncodeDecodeRoundTrips) {
    CommandWord cmd;
    cmd.rt_address = 5U;
    cmd.transmit = true;
    cmd.subaddress = 12U;
    cmd.word_count = 4U;

    ASSERT_TRUE(cmd.validate().ok());
    const std::uint16_t raw = cmd.encode();
    const CommandWord decoded = CommandWord::decode(raw);
    EXPECT_EQ(decoded.rt_address, 5U);
    EXPECT_TRUE(decoded.transmit);
    EXPECT_EQ(decoded.subaddress, 12U);
    EXPECT_EQ(decoded.word_count, 4U);
    EXPECT_EQ(decoded.effective_word_count(), 4U);
}

TEST(Mil1553Words, ZeroWordCountEncodes32Words) {
    CommandWord cmd;
    cmd.rt_address = 1U;
    cmd.subaddress = 1U;
    cmd.word_count = 0U;
    EXPECT_EQ(cmd.effective_word_count(), 32U);
}

TEST(Mil1553Words, RejectsInvalidCommandAndStatusWords) {
    CommandWord bad_rt;
    bad_rt.rt_address = 32U;
    EXPECT_EQ(bad_rt.validate().code, Error::InvalidArgument);

    CommandWord bad_bcast;
    bad_bcast.rt_address = 31U;
    bad_bcast.transmit = true;
    EXPECT_EQ(bad_bcast.validate().code, Error::InvalidArgument);

    StatusWord bad_sw;
    bad_sw.rt_address = 31U;
    EXPECT_EQ(bad_sw.validate().code, Error::InvalidArgument);
}

TEST(Mil1553Words, StatusWordEncodeDecodeRoundTrips) {
    StatusWord sw;
    sw.rt_address = 3U;
    sw.message_error = true;
    sw.service_request = true;
    sw.busy = true;
    sw.terminal_flag = true;

    ASSERT_TRUE(sw.validate().ok());
    const StatusWord decoded = StatusWord::decode(sw.encode());
    EXPECT_EQ(decoded.rt_address, 3U);
    EXPECT_TRUE(decoded.message_error);
    EXPECT_FALSE(decoded.instrumentation);
    EXPECT_TRUE(decoded.service_request);
    EXPECT_FALSE(decoded.broadcast_received);
    EXPECT_TRUE(decoded.busy);
    EXPECT_FALSE(decoded.subsystem_flag);
    EXPECT_FALSE(decoded.dynamic_bus_control);
    EXPECT_TRUE(decoded.terminal_flag);
}

TEST(Mil1553Integration, DeterministicBcToEngineRtExchangeAndMonitorRecord) {
    Mil1553BusController bc;
    Mil1553Monitor monitor;
    EngineRemoteTerminal engine{1U};
    bc.set_monitor(&monitor);
    ASSERT_TRUE(bc.register_terminal(engine).ok());

    CommandWord poll;
    poll.rt_address = 1U;
    poll.transmit = true;
    poll.subaddress = 1U;
    poll.word_count = 4U;

    std::optional<StatusWord> sw;
    std::vector<DataWord> rx;
    const Status st = bc.execute(poll, {}, sw, rx);
    ASSERT_TRUE(st.ok()) << st.detail;
    ASSERT_TRUE(sw.has_value());
    EXPECT_EQ(sw->rt_address, 1U);
    EXPECT_FALSE(sw->message_error);
    ASSERT_EQ(rx.size(), 4U);
    EXPECT_EQ(rx[0].value, 2400U);
    EXPECT_EQ(rx[1].value, 650U);
    EXPECT_EQ(rx[2].value, 55U);
    EXPECT_EQ(rx[3].value, 0U);

    ASSERT_EQ(monitor.size(), 1U);
    EXPECT_EQ(monitor.count_errors(), 0U);
    EXPECT_EQ(monitor.records()[0].channel, BusChannel::BusA);
    EXPECT_EQ(monitor.records()[0].outcome, Error::Ok);
}

TEST(Mil1553Integration, BcUpdatesEngineRpmAndFailsOverToBusB) {
    Mil1553BusController bc;
    Mil1553Monitor monitor;
    EngineRemoteTerminal engine{1U};
    bc.set_monitor(&monitor);
    ASSERT_TRUE(bc.register_terminal(engine).ok());

    bc.set_channel_enabled(BusChannel::BusA, false);
    CommandWord set_rpm;
    set_rpm.rt_address = 1U;
    set_rpm.transmit = false;
    set_rpm.subaddress = 2U;
    set_rpm.word_count = 1U;

    std::optional<StatusWord> sw;
    std::vector<DataWord> rx;
    ASSERT_TRUE(bc.execute(set_rpm, {DataWord{3100U}}, sw, rx).ok());
    EXPECT_EQ(bc.active_channel(), BusChannel::BusB);
    EXPECT_EQ(engine.rpm, 3100U);
    ASSERT_EQ(monitor.size(), 1U);
    EXPECT_EQ(monitor.records()[0].channel, BusChannel::BusB);
}

TEST(Mil1553Integration, OfflineRtTimesOutAndBadParityIsRejected) {
    Mil1553BusController bc;
    Mil1553Monitor monitor;
    EngineRemoteTerminal engine{1U};
    bc.set_monitor(&monitor);
    ASSERT_TRUE(bc.register_terminal(engine).ok());

    CommandWord poll;
    poll.rt_address = 1U;
    poll.transmit = true;
    poll.subaddress = 1U;
    poll.word_count = 4U;

    bc.set_rt_online(1U, false);
    std::optional<StatusWord> sw;
    std::vector<DataWord> rx;
    EXPECT_EQ(bc.execute(poll, {}, sw, rx).code, Error::Timeout);

    bc.set_rt_online(1U, true);
    bc.inject_bad_parity_next();
    EXPECT_EQ(bc.execute(poll, {}, sw, rx).code, Error::FaultInjected);

    EXPECT_EQ(monitor.size(), 2U);
    EXPECT_EQ(monitor.count_errors(), 2U);
}
