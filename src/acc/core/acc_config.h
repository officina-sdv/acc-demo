// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_CORE_ACC_CONFIG_H
#define ACC_CORE_ACC_CONFIG_H

#include <chrono>
#include <optional>
#include <string>

namespace acc
{

/// Tuning and timing of the adaptive cruise controller.
///
/// Units are part of every field name: seconds (_s), metres (_m), metres per
/// second squared (_mps2), kilometres per hour (_kph).
struct AccConfig
{
    /// Period of the control cycle.
    std::chrono::milliseconds cycle{5};

    /// Freshness deadlines: an input whose last valid sample is older than its
    /// deadline is stale. The inputs are expected every 20 ms.
    std::chrono::milliseconds clock_deadline{35};
    std::chrono::milliseconds velocity_deadline{35};
    std::chrono::milliseconds obstacle_deadline{35};
    std::chrono::milliseconds engage_status_deadline{35};

    /// Longest allowed time from the last valid sample of a lost input to the
    /// cancel request on the bus.
    std::chrono::milliseconds reaction_budget{50};
    /// Time reserved for the transport of the cancel to the bus.
    std::chrono::milliseconds transport_margin{5};

    /// Acceleration request limits.
    double min_acceleration_mps2{-3.0};
    double max_acceleration_mps2{2.0};

    /// Constant time-gap policy: desired gap = standstill_gap_m + time_gap_s * speed.
    double time_gap_s{1.8};
    double standstill_gap_m{5.0};

    /// Speed loop gain (1/s): acceleration per m/s of speed error.
    double speed_gain{0.5};
    /// Gap loop gains: acceleration per metre of gap error (1/s^2) and per m/s
    /// of opening rate (1/s).
    double gap_gain{0.2};
    double opening_rate_gain{0.7};
    /// Minimum deceleration requested while the gap is shorter than the time gap.
    double min_gap_braking_mps2{0.3};
    /// Low-pass factor for the opening-rate estimate (0 < f <= 1).
    double opening_rate_filter{0.3};

    /// Range of the driver's set speed.
    double min_set_speed_kph{30.0};
    double max_set_speed_kph{180.0};
};

/// Checks a configuration. Returns an explanation when it is not usable, for
/// example when a deadline plus one cycle plus the transport margin exceeds
/// the reaction budget.
std::optional<std::string> Validate(const AccConfig& config);

}  // namespace acc

#endif  // ACC_CORE_ACC_CONFIG_H
