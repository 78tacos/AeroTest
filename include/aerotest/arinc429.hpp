// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/status.hpp"

#include <cstdint>
#include <string>

namespace aerotest {

/// Educational ARINC 429 32-bit word encoder/decoder (not certified).
///
/// Bit layout (1-indexed per ARINC 429 convention, bit 1 = LSB, bit 32 = MSB):
/// - Bits  1..8:  8-bit Label (transmitted MSB-first in bits 1..8)
/// - Bits  9..10: 2-bit Source/Destination Identifier (SDI, 0..3)
/// - Bits 11..29: 19-bit Data field (BNR / raw)
/// - Bits 30..31: 2-bit Sign/Status Matrix (SSM)
/// - Bit  32:     Odd parity bit (total 1-bits across all 32 bits must be odd)

enum class Arinc429Ssm : std::uint8_t {
    FailureWarning = 0U,
    NoComputedData = 1U,
    FunctionalTest = 2U,
    NormalOperation = 3U
};

[[nodiscard]] const char* to_string(Arinc429Ssm ssm);

struct Arinc429Word {
    /// Octal label value in 0..255 (e.g. 0203 octal = 131 decimal).
    std::uint8_t label{0U};
    /// 2-bit SDI in 0..3.
    std::uint8_t sdi{0U};
    /// 19-bit unsigned raw data field in 0..0x7FFFF.
    std::uint32_t data{0U};
    Arinc429Ssm ssm{Arinc429Ssm::NormalOperation};

    [[nodiscard]] Status validate() const;

    /// Encode into a 32-bit ARINC 429 word with reversed label bits and odd parity.
    [[nodiscard]] Status encode(std::uint32_t& out_raw) const;

    /// Decode a 32-bit ARINC 429 word. Rejects even parity with Error::InvalidArgument.
    [[nodiscard]] static Status decode(std::uint32_t raw, Arinc429Word& out);

    /// Format `label` as a 3-digit octal string (e.g., 0203 -> "203").
    [[nodiscard]] std::string octal_label() const;

    /// Interpret the 19-bit data field as signed two's complement BNR.
    [[nodiscard]] std::int32_t signed_bnr() const noexcept;

    /// Helper to pack a signed BNR integer (-262144 .. +262143) into `data`.
    [[nodiscard]] static Status from_signed_bnr(std::int32_t value, std::uint32_t& out_data);
};

/// Selected synthetic label interpretation for engineering display and tests.
struct DecodedArinc429Telemetry {
    std::string label_octal;
    std::string parameter_name;
    double value{0.0};
    std::string units;
    Arinc429Ssm ssm{Arinc429Ssm::NormalOperation};
};

/// Decode selected synthetic BNR labels:
/// - Octal 203 (0203): Synthetic Altitude (ft), 1 ft/LSB
/// - Octal 206 (0206): Synthetic Airspeed (kt), 0.25 kt/LSB
/// - Octal 320 (0320): Synthetic Magnetic Heading (deg), 0.1 deg/LSB
[[nodiscard]] Status decode_arinc429_telemetry(std::uint32_t raw, DecodedArinc429Telemetry& out);

} // namespace aerotest
