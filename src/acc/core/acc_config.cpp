// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/core/acc_config.h"

#include <sstream>

namespace acc
{

std::optional<std::string> Validate(const AccConfig& config)
{
    using std::chrono::milliseconds;
    if (config.cycle <= milliseconds{0})
    {
        return "cycle must be positive";
    }
    const std::pair<const char*, milliseconds> deadlines[] = {
        {"clock", config.clock_deadline},
        {"velocity", config.velocity_deadline},
        {"obstacle distance", config.obstacle_deadline},
        {"engage status", config.engage_status_deadline},
    };
    for (const auto& [name, deadline] : deadlines)
    {
        if (deadline <= milliseconds{0})
        {
            return std::string{name} + " deadline must be positive";
        }
        // Worst case: the deadline expires just after a cycle, so the cancel
        // leaves one cycle later and still needs the transport margin.
        if (deadline + config.cycle + config.transport_margin > config.reaction_budget)
        {
            std::ostringstream message;
            message << name << " deadline " << deadline.count() << " ms + cycle " << config.cycle.count()
                    << " ms + transport margin " << config.transport_margin.count()
                    << " ms exceeds the reaction budget of " << config.reaction_budget.count() << " ms";
            return message.str();
        }
    }
    if (!(config.min_acceleration_mps2 < 0.0 && config.max_acceleration_mps2 > 0.0))
    {
        return "acceleration limits must satisfy min < 0 < max";
    }
    if (config.time_gap_s <= 0.0 || config.standstill_gap_m < 0.0)
    {
        return "time gap must be positive and standstill gap non-negative";
    }
    if (config.speed_gain <= 0.0 || config.gap_gain <= 0.0 || config.opening_rate_gain < 0.0)
    {
        return "controller gains must be positive";
    }
    if (config.opening_rate_filter <= 0.0 || config.opening_rate_filter > 1.0)
    {
        return "opening rate filter must be in (0, 1]";
    }
    if (config.min_gap_braking_mps2 < 0.0 || config.min_gap_braking_mps2 > -config.min_acceleration_mps2)
    {
        return "minimum gap braking must be within the deceleration limit";
    }
    if (!(config.min_set_speed_kph > 0.0 && config.min_set_speed_kph < config.max_set_speed_kph))
    {
        return "set speed range must satisfy 0 < min < max";
    }
    return std::nullopt;
}

}  // namespace acc
