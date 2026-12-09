// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/arinc429.hpp"

#include <cstdint>

using aerotest::Arinc429Ssm;
using aerotest::Arinc429Word;
using aerotest::DecodedArinc429Telemetry;
using aerotest::Error;

TEST(Arinc429, EncodesDecodesRoundTripWithOddParityAndOctalLabel) {
    Arinc429Word word;
    word.label = 0203U;
    word.sdi = 2U;
    ASSERT_TRUE(Arinc429Word::from_signed_bnr(12500, word.data).ok());
    word.ssm = Arinc429Ssm::NormalOperation;

    std::uint32_t raw = 0U;
    ASSERT_TRUE(word.encode(raw).ok());

    Arinc429Word decoded;
    ASSERT_TRUE(Arinc429Word::decode(raw, decoded).ok());
    EXPECT_EQ(decoded.label, 0203U);
    EXPECT_EQ(decoded.octal_label(), "203");
    EXPECT_EQ(decoded.sdi, 2U);
    EXPECT_EQ(decoded.signed_bnr(), 12500);
    EXPECT_EQ(decoded.ssm, Arinc429Ssm::NormalOperation);
}

TEST(Arinc429, RejectsCorruptedParityBit) {
    Arinc429Word word;
    word.label = 0206U;
    word.data = 1000U;
    std::uint32_t raw = 0U;
    ASSERT_TRUE(word.encode(raw).ok());

    // Flip parity bit (MSB) to force even parity.
    const std::uint32_t bad_raw = raw ^ (1U << 31U);
    Arinc429Word decoded;
    EXPECT_EQ(Arinc429Word::decode(bad_raw, decoded).code, Error::InvalidArgument);
}

TEST(Arinc429, SignedBnrHandlesNegativeValuesAndBounds) {
    std::uint32_t encoded_data = 0U;
    ASSERT_TRUE(Arinc429Word::from_signed_bnr(-500, encoded_data).ok());
    Arinc429Word word;
    word.label = 0203U;
    word.data = encoded_data;
    EXPECT_EQ(word.signed_bnr(), -500);

    std::uint32_t out_of_range = 0U;
    EXPECT_EQ(Arinc429Word::from_signed_bnr(300000, out_of_range).code, Error::InvalidArgument);
    EXPECT_EQ(Arinc429Word::from_signed_bnr(-300000, out_of_range).code, Error::InvalidArgument);
}

TEST(Arinc429, DecodesSyntheticTelemetryLabels) {
    Arinc429Word airspeed;
    airspeed.label = 0206U;
    ASSERT_TRUE(Arinc429Word::from_signed_bnr(1000, airspeed.data).ok()); // 250.0 kt
    std::uint32_t raw = 0U;
    ASSERT_TRUE(airspeed.encode(raw).ok());

    DecodedArinc429Telemetry telemetry;
    ASSERT_TRUE(aerotest::decode_arinc429_telemetry(raw, telemetry).ok());
    EXPECT_EQ(telemetry.label_octal, "206");
    EXPECT_EQ(telemetry.parameter_name, "airspeed");
    EXPECT_DOUBLE_EQ(telemetry.value, 250.0);
    EXPECT_EQ(telemetry.units, "kt");
    EXPECT_EQ(telemetry.ssm, Arinc429Ssm::NormalOperation);

    Arinc429Word unknown;
    unknown.label = 0111U;
    ASSERT_TRUE(unknown.encode(raw).ok());
    EXPECT_EQ(aerotest::decode_arinc429_telemetry(raw, telemetry).code, Error::InvalidArgument);
}
