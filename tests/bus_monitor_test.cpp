// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/bus_monitor.hpp"
#include "aerotest/fault_injector.hpp"
#include "aerotest/loopback_bus.hpp"

#include "support.hpp"

#include <chrono>

using aerotest::BusDirection;
using aerotest::BusMonitor;
using aerotest::Error;
using aerotest::FaultInjector;
using aerotest::FaultKind;
using aerotest::FaultSpec;
using aerotest::LoopbackBus;
using aerotest::Message;
using aerotest::test::bytes;

TEST(BusMonitor, CapturesTxAndRxOnLoopback) {
    LoopbackBus bus;
    BusMonitor monitor;
    bus.set_monitor(&monitor);
    ASSERT_TRUE(bus.open().ok());

    Message tx;
    tx.id = 0x100U;
    tx.data = bytes({0x11, 0x22});
    ASSERT_TRUE(bus.send(tx).ok());

    Message rx;
    ASSERT_TRUE(bus.receive(rx, std::chrono::milliseconds{0}).ok());

    ASSERT_EQ(monitor.size(), 2U);
    EXPECT_EQ(monitor.count_direction(BusDirection::Tx), 1U);
    EXPECT_EQ(monitor.count_direction(BusDirection::Rx), 1U);
    EXPECT_EQ(monitor.filter_by_id(0x100U).size(), 2U);
    EXPECT_TRUE(monitor.filter_by_id(0x200U).empty());
    EXPECT_EQ(monitor.records()[0].bus_name, "loopback");
    EXPECT_EQ(monitor.records()[1].message.data, bytes({0x11, 0x22}));
}

TEST(BusMonitor, CapturesDroppedAndErrorFaults) {
    LoopbackBus bus;
    BusMonitor monitor;
    FaultInjector faults;
    bus.set_monitor(&monitor);
    bus.set_fault_injector(&faults);
    ASSERT_TRUE(bus.open().ok());

    FaultSpec drop;
    drop.kind = FaultKind::Drop;
    ASSERT_TRUE(faults.arm(drop).ok());

    FaultSpec err;
    err.kind = FaultKind::Error;
    ASSERT_TRUE(faults.arm(err).ok());

    Message msg;
    msg.id = 0x201U;
    msg.data = bytes({0xAA});
    EXPECT_TRUE(bus.send(msg).ok());
    EXPECT_EQ(bus.send(msg).code, Error::FaultInjected);

    ASSERT_EQ(monitor.size(), 2U);
    EXPECT_EQ(monitor.count_direction(BusDirection::Fault), 2U);
    EXPECT_EQ(monitor.records()[0].status, Error::Ok);
    EXPECT_EQ(monitor.records()[1].status, Error::FaultInjected);
}
