// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_CORE_ACC_CONTROLLER_H
#define ACC_CORE_ACC_CONTROLLER_H

#include "src/acc/core/acc_config.h"
#include "src/acc/core/set_speed_store.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <optional>

namespace acc
{

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

/// Periodic inputs supervised by the freshness watchdog.
enum class Input : std::size_t
{
    kClock = 0,
    kVelocity,
    kObstacleDistance,
    kEngageStatus,
    kCount,
};

/// Why the controller cancelled.
enum class CancelReason
{
    kNone = 0,
    kStaleClock,
    kStaleVelocity,
    kStaleObstacleDistance,
    kStaleEngageStatus,
};

const char* ToString(CancelReason reason);

/// Result of one control cycle.
struct AccOutput
{
    /// Acceleration request in m/s^2, always within the configured limits.
    double acceleration_mps2{0.0};
    /// Driver's set speed in km/h, 0 when none is set.
    double target_speed_kph{0.0};
    /// True while a cancel is latched. Cleared by a new engage request.
    bool cancel_request{false};
    /// True when the controller is in control of the longitudinal motion.
    bool active{false};
    CancelReason cancel_reason{CancelReason::kNone};
};

/// Adaptive cruise controller: set speed, gap keeping and freshness watchdog.
///
/// The controller has no threads and no I/O. The caller feeds input samples
/// with their reception time and calls Step() once per cycle.
class AccController
{
  public:
    /// \p store may be null; then the set speed is not persisted.
    /// The configuration must pass Validate().
    AccController(const AccConfig& config, SetSpeedStore* store);

    /// Vehicle clock: elapsed time in seconds. A clock that does not advance
    /// does not count as a fresh sample.
    void OnClock(double elapsed_s, TimePoint now);
    /// Vehicle speed in km/h.
    void OnVelocity(double speed_kph, TimePoint now);
    /// Distance to the nearest obstacle ahead in metres; negative means none.
    void OnObstacleDistance(double distance_m, TimePoint now);
    /// Cruise control engaged status reported by the vehicle control unit.
    void OnEngageStatus(bool engaged, TimePoint now);
    /// Driver's engage request. A rising edge engages.
    void OnEngageRequest(bool requested, TimePoint now);
    /// Driver's set speed change in km/h. Zero is ignored.
    void OnDeltaSpeed(double delta_kph, TimePoint now);

    /// Runs one control cycle.
    AccOutput Step(TimePoint now);

    /// Current set speed in km/h, if any.
    std::optional<double> set_speed_kph() const { return set_speed_kph_; }
    bool engaged() const { return engaged_; }

  private:
    std::optional<Input> FirstStaleInput(TimePoint now) const;
    void MarkFresh(Input input, TimePoint now);
    void ChangeSetSpeed(double set_speed_kph);
    double ComputeAcceleration() const;

    AccConfig config_;
    SetSpeedStore* store_;

    std::array<std::optional<TimePoint>, static_cast<std::size_t>(Input::kCount)> last_fresh_{};

    std::optional<double> last_clock_s_{};
    double speed_kph_{0.0};
    double obstacle_distance_m_{-1.0};
    std::optional<TimePoint> last_obstacle_time_{};
    double opening_rate_mps_{0.0};
    bool engage_status_{false};
    bool engage_request_{false};

    std::optional<double> set_speed_kph_{};
    bool engaged_{false};
    bool cancel_latched_{false};
    CancelReason cancel_reason_{CancelReason::kNone};
};

}  // namespace acc

#endif  // ACC_CORE_ACC_CONTROLLER_H
