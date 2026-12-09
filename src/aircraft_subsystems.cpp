// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/aircraft_subsystems.hpp"

namespace aerotest {

Status FuelSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kFuelRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kFuelReplyId;
    reply.data = {
        tank_level_pct,
        static_cast<std::uint8_t>(pump_on ? 1U : 0U),
        static_cast<std::uint8_t>(fuel_flow_pph & 0xFFU),
        static_cast<std::uint8_t>((fuel_flow_pph >> 8U) & 0xFFU),
    };
    return bus.send(reply);
}

Status NavigationSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kNavigationRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kNavigationReplyId;
    reply.data = {
        static_cast<std::uint8_t>(heading_deg & 0xFFU),
        static_cast<std::uint8_t>((heading_deg >> 8U) & 0xFFU),
        static_cast<std::uint8_t>(altitude_ft & 0xFFU),
        static_cast<std::uint8_t>((altitude_ft >> 8U) & 0xFFU),
    };
    return bus.send(reply);
}

Status FlightControlSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kFlightControlRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kFlightControlReplyId;
    reply.data = {mode, aileron_pct, elevator_pct, rudder_pct};
    return bus.send(reply);
}

Status LandingGearSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kLandingGearRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kLandingGearReplyId;
    reply.data = {
        deployed_pct,
        static_cast<std::uint8_t>(locked ? 1U : 0U),
        static_cast<std::uint8_t>(sensor_ok ? 1U : 0U),
    };
    return bus.send(reply);
}

} // namespace aerotest
