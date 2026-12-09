// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/results_writer.hpp"
#include "aerotest/traceability.hpp"

#include <sstream>
#include <string>

using aerotest::CheckResult;
using aerotest::JsonResultsWriter;
using aerotest::ScenarioResult;
using aerotest::TraceabilityMatrix;
using aerotest::VerificationStatus;

TEST(TraceabilityMatrix, ComputesVerifiedFailedAndUnverified) {
    constexpr const char* kCsv =
        "requirement_id,description,component,verification_method\n"
        "REQ-AD-001,Air-data node replies to request,air_data_subsystem,Automated scenario\n"
        "REQ-ENG-001,Engine reply drop is detected,fault_injector,Fault injection\n"
        "REQ-1553-001,MIL-STD-1553 BC-RT exchange,mil1553,Integration test\n";

    TraceabilityMatrix matrix;
    ASSERT_TRUE(matrix.load_csv_text(kCsv).ok());
    ASSERT_EQ(matrix.entries().size(), 3U);
    EXPECT_EQ(matrix.count(VerificationStatus::Unverified), 3U);

    ScenarioResult pass_run;
    pass_run.scenario_name = "air-data-smoke";
    pass_run.checks.push_back(CheckResult{"indicated", true, {}, "REQ-AD-001"});

    ScenarioResult fail_run;
    fail_run.scenario_name = "engine-drop";
    fail_run.checks.push_back(CheckResult{"drop", false, "unexpected frame", "REQ-ENG-001"});

    std::ostringstream pass_json;
    ASSERT_TRUE(JsonResultsWriter{}.write(pass_run, pass_json).ok());
    ASSERT_TRUE(matrix.ingest_json_text(pass_json.str()).ok());

    std::ostringstream fail_json;
    ASSERT_TRUE(JsonResultsWriter{}.write(fail_run, fail_json).ok());
    ASSERT_TRUE(matrix.ingest_json_text(fail_json.str()).ok());

    EXPECT_EQ(matrix.count(VerificationStatus::Verified), 1U);
    EXPECT_EQ(matrix.count(VerificationStatus::Failed), 1U);
    EXPECT_EQ(matrix.count(VerificationStatus::Unverified), 1U);

    std::ostringstream md;
    ASSERT_TRUE(matrix.write_markdown(md).ok());
    EXPECT_NE(md.str().find("| REQ-AD-001 |"), std::string::npos);
    EXPECT_NE(md.str().find("| verified |"), std::string::npos);
    EXPECT_NE(md.str().find("| failed |"), std::string::npos);
    EXPECT_NE(md.str().find("| unverified |"), std::string::npos);

    std::ostringstream csv_out;
    ASSERT_TRUE(matrix.write_csv(csv_out).ok());
    EXPECT_NE(csv_out.str().find("air-data-smoke::indicated"), std::string::npos);
}
