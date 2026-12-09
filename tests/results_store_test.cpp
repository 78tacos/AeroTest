// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include <gtest/gtest.h>

#include "aerotest/results_store.hpp"

#include <vector>

using aerotest::CheckResult;
using aerotest::Error;
using aerotest::ResultsStore;
using aerotest::RunSummary;
using aerotest::ScenarioResult;

TEST(ResultsStore, SavesLoadsAndListsRunsInMemory) {
    ResultsStore store;
    ASSERT_TRUE(store.open(":memory:").ok());
    EXPECT_TRUE(store.is_open());

    ScenarioResult run1;
    run1.scenario_name = "air-data-smoke";
    run1.checks.push_back(CheckResult{"request", true, {}, "REQ-AD-001"});
    run1.checks.push_back(CheckResult{"reply", true, {}, "REQ-AD-001"});

    ScenarioResult run2;
    run2.scenario_name = "engine-fault";
    run2.checks.push_back(CheckResult{"corrupt", false, "mismatch", "REQ-FLT-001"});

    ASSERT_TRUE(store.save_run("run-001", "2026-12-09T00:00:00Z", run1).ok());
    ASSERT_TRUE(store.save_run("run-002", "2026-12-09T00:01:00Z", run2).ok());

    ScenarioResult loaded;
    ASSERT_TRUE(store.load_run("run-001", loaded).ok());
    EXPECT_EQ(loaded.scenario_name, "air-data-smoke");
    ASSERT_EQ(loaded.checks.size(), 2U);
    EXPECT_EQ(loaded.checks[0].name, "request");
    EXPECT_EQ(loaded.checks[1].requirement_id, "REQ-AD-001");
    EXPECT_TRUE(loaded.passed());

    ScenarioResult missing;
    EXPECT_EQ(store.load_run("no-such-run", missing).code, Error::InvalidArgument);

    std::vector<RunSummary> summaries;
    ASSERT_TRUE(store.list_runs(summaries).ok());
    ASSERT_EQ(summaries.size(), 2U);
    EXPECT_EQ(summaries[0].run_id, "run-001");
    EXPECT_TRUE(summaries[0].passed);
    EXPECT_EQ(summaries[0].total_checks, 2U);
    EXPECT_EQ(summaries[1].run_id, "run-002");
    EXPECT_FALSE(summaries[1].passed);
    EXPECT_EQ(summaries[1].failed_checks, 1U);

    ASSERT_TRUE(store.close().ok());
    EXPECT_FALSE(store.is_open());
}

TEST(ResultsStore, RejectsOperationsWhenClosed) {
    ResultsStore store;
    ScenarioResult res;
    EXPECT_EQ(store.save_run("r1", "2026-12-09T00:00:00Z", res).code, Error::NotOpen);
    EXPECT_EQ(store.load_run("r1", res).code, Error::NotOpen);
    std::vector<RunSummary> runs;
    EXPECT_EQ(store.list_runs(runs).code, Error::NotOpen);
}
