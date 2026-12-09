// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/scenario_parser.hpp"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>
#include <yaml-cpp/yaml.h>

namespace aerotest {

namespace {

template <typename Int> bool parse_decimal(const YAML::Node& node, Int& out) {
    if (!node || !node.IsScalar()) {
        return false;
    }
    const std::string raw = node.Scalar();
    if (raw.empty()) {
        return false;
    }
    std::size_t pos = 0;
    if constexpr (std::is_signed_v<Int>) {
        if (raw[0] == '-') {
            if (raw.size() == 1) {
                return false;
            }
            pos = 1;
        }
    }
    for (; pos < raw.size(); ++pos) {
        if (raw[pos] < '0' || raw[pos] > '9') {
            return false;
        }
    }
    Int value{};
    const char* begin = raw.data();
    const char* end = raw.data() + raw.size();
    const auto [ptr, ec] = std::from_chars(begin, end, value, 10);
    if (ec != std::errc{} || ptr != end) {
        return false;
    }
    out = value;
    return true;
}

Status parse_bytes(const YAML::Node& node, std::vector<std::uint8_t>& out) {
    if (!node.IsSequence()) {
        return Status::failure(Error::InvalidArgument, "data must be a sequence");
    }
    std::vector<std::uint8_t> parsed;
    parsed.reserve(node.size());
    for (const YAML::Node& item : node) {
        std::int64_t val = 0;
        if (!parse_decimal(item, val) || val < 0 || val > 255) {
            return Status::failure(Error::InvalidArgument, "data byte must be decimal in 0..255");
        }
        parsed.push_back(static_cast<std::uint8_t>(val));
    }
    out = std::move(parsed);
    return Status::success();
}

bool parse_fault_kind(const std::string& text, FaultKind& out) {
    if (text == "drop") {
        out = FaultKind::Drop;
        return true;
    }
    if (text == "corrupt") {
        out = FaultKind::Corrupt;
        return true;
    }
    if (text == "delay") {
        out = FaultKind::Delay;
        return true;
    }
    if (text == "error") {
        out = FaultKind::Error;
        return true;
    }
    return false;
}

Status parse_step(const YAML::Node& node, ScenarioStep& out) {
    if (!node.IsMap()) {
        return Status::failure(Error::InvalidArgument, "step must be a mapping");
    }

    int kind_count = 0;
    for (const auto& entry : node) {
        if (!entry.first.IsScalar()) {
            return Status::failure(Error::InvalidArgument, "step key must be a string");
        }
        const std::string key = entry.first.Scalar();
        if (key == "send" || key == "expect" || key == "inject" || key == "wait") {
            ++kind_count;
        } else if (key != "name" && key != "requirement") {
            return Status::failure(Error::InvalidArgument, "unknown step key: " + key);
        }
    }
    if (kind_count != 1) {
        return Status::failure(Error::InvalidArgument,
                               "step must have exactly one of send, expect, inject, wait");
    }

    ScenarioStep step;
    if (const YAML::Node name_node = node["name"]; name_node) {
        if (!name_node.IsScalar()) {
            return Status::failure(Error::InvalidArgument, "step name must be a string");
        }
        step.name = name_node.Scalar();
    }
    if (const YAML::Node req_node = node["requirement"]; req_node) {
        if (!req_node.IsScalar()) {
            return Status::failure(Error::InvalidArgument, "step requirement must be a string");
        }
        step.requirement_id = req_node.Scalar();
    }

    if (const YAML::Node send_node = node["send"]; send_node) {
        if (!send_node.IsMap()) {
            return Status::failure(Error::InvalidArgument, "send must be a mapping");
        }
        step.kind = StepKind::Send;
        if (step.name.empty()) {
            step.name = "send";
        }
        std::uint32_t id = 0;
        if (!parse_decimal(send_node["id"], id)) {
            return Status::failure(Error::InvalidArgument, "send.id must be a decimal uint32");
        }
        step.message.id = id;
        if (const YAML::Node data_node = send_node["data"]; data_node) {
            if (const Status st = parse_bytes(data_node, step.message.data); !st.ok()) {
                return st;
            }
        }
    } else if (const YAML::Node expect_node = node["expect"]; expect_node) {
        if (!expect_node.IsMap()) {
            return Status::failure(Error::InvalidArgument, "expect must be a mapping");
        }
        step.kind = StepKind::Expect;
        if (step.name.empty()) {
            step.name = "expect";
        }
        std::uint32_t id = 0;
        if (!parse_decimal(expect_node["id"], id)) {
            return Status::failure(Error::InvalidArgument, "expect.id must be a decimal uint32");
        }
        step.message.id = id;
        if (const YAML::Node absent_node = expect_node["absent"]; absent_node) {
            if (!absent_node.IsScalar()) {
                return Status::failure(Error::InvalidArgument, "expect.absent must be a boolean");
            }
            step.absent = absent_node.as<bool>();
        }
        std::int64_t timeout_ms = 0;
        if (!parse_decimal(expect_node["timeout_ms"], timeout_ms) || timeout_ms <= 0) {
            return Status::failure(Error::InvalidArgument,
                                   "expect.timeout_ms must be a positive integer");
        }
        step.timeout = std::chrono::milliseconds{timeout_ms};
        if (const YAML::Node data_node = expect_node["data"]; data_node) {
            if (const Status st = parse_bytes(data_node, step.message.data); !st.ok()) {
                return st;
            }
        } else if (!step.absent) {
            return Status::failure(Error::InvalidArgument,
                                   "expect.data is required unless absent is true");
        }
    } else if (const YAML::Node inject_node = node["inject"]; inject_node) {
        if (!inject_node.IsMap()) {
            return Status::failure(Error::InvalidArgument, "inject must be a mapping");
        }
        step.kind = StepKind::Inject;
        if (step.name.empty()) {
            step.name = "inject";
        }
        const YAML::Node kind_node = inject_node["kind"];
        if (!kind_node || !kind_node.IsScalar() ||
            !parse_fault_kind(kind_node.Scalar(), step.fault.kind)) {
            return Status::failure(Error::InvalidArgument,
                                   "inject.kind must be drop, corrupt, delay, or error");
        }
        if (const YAML::Node match_node = inject_node["match_id"]; match_node) {
            std::uint32_t match_id = 0;
            if (!parse_decimal(match_node, match_id)) {
                return Status::failure(Error::InvalidArgument,
                                       "inject.match_id must be a decimal uint32");
            }
            step.fault.match_id = match_id;
        }
        if (const YAML::Node idx_node = inject_node["byte_index"]; idx_node) {
            std::size_t byte_index = 0;
            if (!parse_decimal(idx_node, byte_index)) {
                return Status::failure(Error::InvalidArgument,
                                       "inject.byte_index must be a non-negative integer");
            }
            step.fault.byte_index = byte_index;
        }
        if (const YAML::Node mask_node = inject_node["xor_mask"]; mask_node) {
            std::int64_t mask = 0;
            if (!parse_decimal(mask_node, mask) || mask < 0 || mask > 255) {
                return Status::failure(Error::InvalidArgument, "inject.xor_mask must be in 0..255");
            }
            step.fault.xor_mask = static_cast<std::uint8_t>(mask);
        }
        if (const YAML::Node delay_node = inject_node["delay_ms"]; delay_node) {
            std::int64_t delay_ms = 0;
            if (!parse_decimal(delay_node, delay_ms) || delay_ms < 0) {
                return Status::failure(Error::InvalidArgument,
                                       "inject.delay_ms must be non-negative");
            }
            step.fault.delay = std::chrono::milliseconds{delay_ms};
        }
        if (const YAML::Node rem_node = inject_node["remaining"]; rem_node) {
            int remaining = 0;
            if (!parse_decimal(rem_node, remaining) || remaining == 0 || remaining < -1) {
                return Status::failure(Error::InvalidArgument,
                                       "inject.remaining must be >= 1 or -1");
            }
            step.fault.remaining = remaining;
        }
    } else if (const YAML::Node wait_node = node["wait"]; wait_node) {
        if (!wait_node.IsMap()) {
            return Status::failure(Error::InvalidArgument, "wait must be a mapping");
        }
        step.kind = StepKind::Wait;
        if (step.name.empty()) {
            step.name = "wait";
        }
        std::int64_t wait_ms = 0;
        if (!parse_decimal(wait_node["ms"], wait_ms) || wait_ms < 0) {
            return Status::failure(Error::InvalidArgument,
                                   "wait.ms must be a non-negative integer");
        }
        step.wait = std::chrono::milliseconds{wait_ms};
    }

    out = std::move(step);
    return Status::success();
}

} // namespace

const char* YamlScenarioParser::backend() const {
    const YAML::Node probe;
    return probe.IsNull() ? "yaml-cpp" : "yaml-cpp-node";
}

Status YamlScenarioParser::parse(std::string_view yaml, Scenario& out) {
    try {
        const YAML::Node root = YAML::Load(std::string(yaml));
        if (!root || !root.IsMap()) {
            return Status::failure(Error::InvalidArgument, "scenario document must be a mapping");
        }

        Scenario parsed;

        const YAML::Node name_node = root["name"];
        if (!name_node || !name_node.IsScalar() || name_node.Scalar().empty()) {
            return Status::failure(Error::InvalidArgument, "scenario name is required");
        }
        parsed.name = name_node.Scalar();

        if (const YAML::Node desc_node = root["description"]; desc_node) {
            if (!desc_node.IsScalar()) {
                return Status::failure(Error::InvalidArgument, "description must be a string");
            }
            parsed.description = desc_node.Scalar();
        }

        if (const YAML::Node bus_node = root["bus"]; bus_node) {
            if (!bus_node.IsScalar() || bus_node.Scalar().empty()) {
                return Status::failure(Error::InvalidArgument, "bus must be a non-empty string");
            }
            parsed.bus = bus_node.Scalar();
        }

        if (const YAML::Node subs_node = root["subsystems"]; subs_node) {
            if (!subs_node.IsSequence()) {
                return Status::failure(Error::InvalidArgument, "subsystems must be a sequence");
            }
            for (const YAML::Node& sub : subs_node) {
                if (!sub.IsScalar()) {
                    return Status::failure(Error::InvalidArgument,
                                           "subsystem entry must be a string");
                }
                const std::string sub_name = sub.Scalar();
                if (sub_name != "air-data" && sub_name != "engine" && sub_name != "fuel" &&
                    sub_name != "navigation" && sub_name != "flight-control" &&
                    sub_name != "landing-gear") {
                    return Status::failure(Error::InvalidArgument,
                                           "unknown subsystem: " + sub_name);
                }
                parsed.subsystems.push_back(sub_name);
            }
        }

        const YAML::Node steps_node = root["steps"];
        if (!steps_node || !steps_node.IsSequence()) {
            return Status::failure(Error::InvalidArgument, "steps sequence is required");
        }
        parsed.steps.reserve(steps_node.size());
        for (const YAML::Node& step_node : steps_node) {
            ScenarioStep step;
            if (const Status st = parse_step(step_node, step); !st.ok()) {
                return st;
            }
            parsed.steps.push_back(std::move(step));
        }

        out = std::move(parsed);
        return Status::success();
    } catch (const YAML::Exception& ex) {
        return Status::failure(Error::InvalidArgument, ex.what());
    }
}

Status YamlScenarioParser::parse_file(const std::filesystem::path& path, Scenario& out) {
    std::ifstream in{path};
    if (!in.is_open()) {
        return Status::failure(Error::Io, "failed to open scenario file: " + path.string());
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) {
        return Status::failure(Error::Io, "failed to read scenario file: " + path.string());
    }
    return parse(text, out);
}

} // namespace aerotest
