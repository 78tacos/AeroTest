// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/scenario_runner.hpp"

#include <string>
#include <thread>
#include <utility>

namespace aerotest {

namespace {

std::string format_status(const Status& status) {
    std::string text = std::string(to_string(status.code));
    if (!status.detail.empty()) {
        text += ": " + status.detail;
    }
    return text;
}

} // namespace

ScenarioRunner::ScenarioRunner(Bus& bus, TestRunner& checks, FaultInjector& faults)
    : bus_(bus), checks_(checks), faults_(faults) {}

Status ScenarioRunner::run(const Scenario& scenario, ScenarioResult& out) {
    if (scenario.bus != bus_.name()) {
        return Status::failure(Error::InvalidArgument, "scenario bus does not match bus name");
    }
    if (!bus_.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    std::vector<Subsystem*> active_subsystems;
    active_subsystems.reserve(scenario.subsystems.size());
    for (const std::string& wanted : scenario.subsystems) {
        Subsystem* found = nullptr;
        for (Subsystem* candidate : subsystems_) {
            if (candidate != nullptr && candidate->name() == wanted) {
                found = candidate;
                break;
            }
        }
        if (found == nullptr) {
            return Status::failure(Error::InvalidArgument, "unknown subsystem: " + wanted);
        }
        active_subsystems.push_back(found);
    }

    bus_.set_fault_injector(&faults_);

    ScenarioResult result;
    result.scenario_name = scenario.name;
    result.checks.reserve(scenario.steps.size());

    for (const ScenarioStep& step : scenario.steps) {
        switch (step.kind) {
        case StepKind::Send: {
            const Message copy = step.message;
            Status status = bus_.send(copy);
            if (status.ok() && !active_subsystems.empty()) {
                Message delivered;
                const Status rx = bus_.receive(delivered, std::chrono::milliseconds{0});
                if (rx.ok()) {
                    for (Subsystem* subsystem : active_subsystems) {
                        status = subsystem->on_frame(bus_, delivered);
                        if (!status.ok()) {
                            break;
                        }
                    }
                }
            }
            result.checks.push_back(CheckResult{step.name, status.ok(),
                                                status.ok() ? std::string{} : format_status(status),
                                                step.requirement_id});
            break;
        }
        case StepKind::Expect: {
            if (!step.absent) {
                CheckResult check = checks_.expect_message(step.name, step.message, step.timeout);
                check.requirement_id = step.requirement_id;
                result.checks.push_back(std::move(check));
            } else {
                Message unexpected;
                const Status status = bus_.receive(unexpected, step.timeout);
                if (status.code == Error::Timeout) {
                    result.checks.push_back(CheckResult{step.name, true, {}, step.requirement_id});
                } else if (status.ok()) {
                    result.checks.push_back(CheckResult{
                        step.name, false, "unexpected frame received", step.requirement_id});
                } else {
                    result.checks.push_back(
                        CheckResult{step.name, false, format_status(status), step.requirement_id});
                }
            }
            break;
        }
        case StepKind::Inject: {
            const Status status = faults_.arm(step.fault);
            result.checks.push_back(CheckResult{step.name, status.ok(),
                                                status.ok() ? std::string{} : format_status(status),
                                                step.requirement_id});
            break;
        }
        case StepKind::Wait: {
            if (step.wait.count() > 0) {
                std::this_thread::sleep_for(step.wait);
            }
            result.checks.push_back(CheckResult{step.name, true, {}, step.requirement_id});
            break;
        }
        }
    }

    out = std::move(result);
    return Status::success();
}

} // namespace aerotest
