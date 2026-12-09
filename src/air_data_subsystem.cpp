// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/air_data_subsystem.hpp"

namespace aerotest {

std::string_view AirDataSubsystem::name() const noexcept {
    return "air-data";
}

Status AirDataSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kAirDataRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kAirDataReplyId;
    reply.data = {
        static_cast<std::uint8_t>(altitude_ft & 0xFFu),
        static_cast<std::uint8_t>((altitude_ft >> 8u) & 0xFFu),
        static_cast<std::uint8_t>(airspeed_kt & 0xFFu),
        static_cast<std::uint8_t>((airspeed_kt >> 8u) & 0xFFu),
    };
    return bus.send(reply);
}

} // namespace aerotest
