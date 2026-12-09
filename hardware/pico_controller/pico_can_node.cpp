// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle
//
// Educational Raspberry Pi Pico synthetic Engine CAN node template.
// Target: Pico SDK + MCP2515 SPI CAN controller (isolated bench lab only).
// Protocol matches AeroTest `EngineSubsystem`:
//   - Listens for standard CAN ID 0x200 (request)
//   - Replies with standard CAN ID 0x201 and 4-byte little-endian payload:
//     [rpm_lo, rpm_hi, coolant_c_lo, coolant_c_hi]

#include <cstdint>

namespace aerotest_hil {

inline constexpr std::uint32_t kEngineRequestId = 0x200U;
inline constexpr std::uint32_t kEngineReplyId = 0x201U;

struct SyntheticEngineState {
    std::uint16_t rpm{2400U};
    std::uint16_t coolant_c{90U};
};

struct CanFrame {
    std::uint32_t id{0U};
    std::uint8_t dlc{0U};
    std::uint8_t data[8]{};
};

inline bool handle_can_request(const SyntheticEngineState& state, const CanFrame& rx,
                               CanFrame& tx_out) {
    if (rx.id != kEngineRequestId) {
        return false;
    }
    tx_out.id = kEngineReplyId;
    tx_out.dlc = 4U;
    tx_out.data[0] = static_cast<std::uint8_t>(state.rpm & 0xFFU);
    tx_out.data[1] = static_cast<std::uint8_t>((state.rpm >> 8U) & 0xFFU);
    tx_out.data[2] = static_cast<std::uint8_t>(state.coolant_c & 0xFFU);
    tx_out.data[3] = static_cast<std::uint8_t>((state.coolant_c >> 8U) & 0xFFU);
    return true;
}

} // namespace aerotest_hil
