// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/arinc429.hpp"

#include <bit>
#include <cstdio>

namespace aerotest {

namespace {

constexpr std::uint32_t kMaxData19 = 0x7FFFFU;
constexpr std::int32_t kMinBnr19 = -262144;
constexpr std::int32_t kMaxBnr19 = 262143;

std::uint8_t reverse_byte(std::uint8_t value) noexcept {
    unsigned reversed = 0U;
    const unsigned input = static_cast<unsigned>(value);
    for (unsigned bit = 0U; bit < 8U; ++bit) {
        reversed = (reversed << 1U) | ((input >> bit) & 0x01U);
    }
    return static_cast<std::uint8_t>(reversed);
}

bool has_odd_parity(std::uint32_t word) noexcept {
    return (std::popcount(word) % 2) == 1;
}

} // namespace

const char* to_string(Arinc429Ssm ssm) {
    switch (ssm) {
    case Arinc429Ssm::FailureWarning:
        return "failure_warning";
    case Arinc429Ssm::NoComputedData:
        return "no_computed_data";
    case Arinc429Ssm::FunctionalTest:
        return "functional_test";
    case Arinc429Ssm::NormalOperation:
        return "normal_operation";
    }
    return "unknown";
}

Status Arinc429Word::validate() const {
    if (sdi > 3U) {
        return Status::failure(Error::InvalidArgument, "ARINC 429 SDI must be in 0..3");
    }
    if (data > kMaxData19) {
        return Status::failure(Error::InvalidArgument, "ARINC 429 data exceeds 19-bit range");
    }
    return Status::success();
}

Status Arinc429Word::encode(std::uint32_t& out_raw) const {
    if (const Status valid = validate(); !valid.ok()) {
        return valid;
    }

    const std::uint32_t label_bits = reverse_byte(label);
    const std::uint32_t sdi_bits = static_cast<std::uint32_t>(sdi & 0x03U) << 8U;
    const std::uint32_t data_bits = (data & kMaxData19) << 10U;
    const std::uint32_t ssm_bits =
        static_cast<std::uint32_t>(static_cast<std::uint8_t>(ssm) & 0x03U) << 29U;

    std::uint32_t word = label_bits | sdi_bits | data_bits | ssm_bits;
    if (!has_odd_parity(word)) {
        word |= (1U << 31U);
    }
    out_raw = word;
    return Status::success();
}

Status Arinc429Word::decode(std::uint32_t raw, Arinc429Word& out) {
    if (!has_odd_parity(raw)) {
        return Status::failure(Error::InvalidArgument, "ARINC 429 parity check failed");
    }

    Arinc429Word decoded;
    decoded.label = reverse_byte(static_cast<std::uint8_t>(raw & 0xFFU));
    decoded.sdi = static_cast<std::uint8_t>((raw >> 8U) & 0x03U);
    decoded.data = (raw >> 10U) & kMaxData19;
    decoded.ssm = static_cast<Arinc429Ssm>((raw >> 29U) & 0x03U);
    out = decoded;
    return Status::success();
}

std::string Arinc429Word::octal_label() const {
    char buf[4] = {};
    std::snprintf(buf, sizeof(buf), "%03o", static_cast<unsigned>(label));
    return std::string(buf);
}

std::int32_t Arinc429Word::signed_bnr() const noexcept {
    const std::uint32_t masked = data & kMaxData19;
    if ((masked & (1U << 18U)) != 0U) {
        return static_cast<std::int32_t>(masked | ~kMaxData19);
    }
    return static_cast<std::int32_t>(masked);
}

Status Arinc429Word::from_signed_bnr(std::int32_t value, std::uint32_t& out_data) {
    if (value < kMinBnr19 || value > kMaxBnr19) {
        return Status::failure(Error::InvalidArgument, "ARINC 429 signed BNR out of 19-bit range");
    }
    out_data = static_cast<std::uint32_t>(value) & kMaxData19;
    return Status::success();
}

Status decode_arinc429_telemetry(std::uint32_t raw, DecodedArinc429Telemetry& out) {
    Arinc429Word word;
    if (const Status st = Arinc429Word::decode(raw, word); !st.ok()) {
        return st;
    }

    DecodedArinc429Telemetry telemetry;
    telemetry.label_octal = word.octal_label();
    telemetry.ssm = word.ssm;

    switch (word.label) {
    case 0203U:
        telemetry.parameter_name = "altitude";
        telemetry.value = static_cast<double>(word.signed_bnr());
        telemetry.units = "ft";
        break;
    case 0206U:
        telemetry.parameter_name = "airspeed";
        telemetry.value = static_cast<double>(word.signed_bnr()) * 0.25;
        telemetry.units = "kt";
        break;
    case 0320U:
        telemetry.parameter_name = "heading";
        telemetry.value = static_cast<double>(word.signed_bnr()) * 0.1;
        telemetry.units = "deg";
        break;
    default:
        return Status::failure(Error::InvalidArgument,
                               "unsupported synthetic ARINC 429 label: " + telemetry.label_octal);
    }

    out = telemetry;
    return Status::success();
}

} // namespace aerotest
