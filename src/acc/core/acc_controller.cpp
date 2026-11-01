// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/core/acc_controller.h"

#include <algorithm>
#include <cmath>

namespace acc
{
namespace
{

constexpr double kKphPerMps = 3.6;

std::size_t Index(Input input)
{
    return static_cast<std::size_t>(input);
}

CancelReason ReasonFor(Input input)
{
    switch (input)
    {
        case Input::kClock:
            return CancelReason::kStaleClock;
        case Input::kVelocity:
            return CancelReason::kStaleVelocity;
        case Input::kObstacleDistance:
            return CancelReason::kStaleObstacleDistance;
        case Input::kEngageStatus:
            return CancelReason::kStaleEngageStatus;
        case Input::kCount:
        default:
            return CancelReason::kNone;
    }
}

}  // namespace

const char* ToString(CancelReason reason)
{
    switch (reason)
    {
        case CancelReason::kNone:
            return "none";
        case CancelReason::kStaleClock:
            return "stale vehicle clock";
        case CancelReason::kStaleVelocity:
            return "stale vehicle speed";
        case CancelReason::kStaleObstacleDistance:
            return "stale obstacle distance";
        case CancelReason::kStaleEngageStatus:
            return "stale engage status";
        default:
            return "unknown";
    }
}

AccController::AccController(const AccConfig& config, SetSpeedStore* store) : config_{config}, store_{store}
{
    if (store_ != nullptr)
    {
        const std::optional<double> stored = store_->Load();
        if (stored.has_value() && std::isfinite(*stored))
        {
            set_speed_kph_ = std::clamp(*stored, config_.min_set_speed_kph, config_.max_set_speed_kph);
        }
    }
}

void AccController::MarkFresh(Input input, TimePoint now)
{
    last_fresh_[Index(input)] = now;
}

void AccController::OnClock(double elapsed_s, TimePoint now)
{
    if (!std::isfinite(elapsed_s))
    {
        return;
    }
    // A clock that does not advance means the vehicle has stopped updating.
    if (!last_clock_s_.has_value() || elapsed_s > *last_clock_s_)
    {
        MarkFresh(Input::kClock, now);
    }
    last_clock_s_ = elapsed_s;
}

void AccController::OnVelocity(double speed_kph, TimePoint now)
{
    if (!std::isfinite(speed_kph))
    {
        return;
    }
    speed_kph_ = speed_kph;
    MarkFresh(Input::kVelocity, now);
}

void AccController::OnObstacleDistance(double distance_m, TimePoint now)
{
    if (!std::isfinite(distance_m))
    {
        return;
    }
    if (distance_m >= 0.0 && obstacle_distance_m_ >= 0.0 && last_obstacle_time_.has_value())
    {
        const double dt = std::chrono::duration<double>(now - *last_obstacle_time_).count();
        if (dt > 1e-3)
        {
            const double rate = (distance_m - obstacle_distance_m_) / dt;
            opening_rate_mps_ += config_.opening_rate_filter * (rate - opening_rate_mps_);
        }
    }
    else
    {
        opening_rate_mps_ = 0.0;
    }
    obstacle_distance_m_ = distance_m;
    last_obstacle_time_ = now;
    MarkFresh(Input::kObstacleDistance, now);
}

void AccController::OnEngageStatus(bool engaged, TimePoint now)
{
    // The vehicle control unit switched cruise control off: a normal
    // disengagement, not a fault.
    if (engage_status_ && !engaged)
    {
        engaged_ = false;
    }
    engage_status_ = engaged;
    MarkFresh(Input::kEngageStatus, now);
}

void AccController::OnEngageRequest(bool requested, TimePoint now)
{
    const bool rising_edge = requested && !engage_request_;
    engage_request_ = requested;
    if (!rising_edge || FirstStaleInput(now).has_value())
    {
        return;
    }
    if (!set_speed_kph_.has_value())
    {
        ChangeSetSpeed(std::round(speed_kph_));
    }
    engaged_ = true;
    cancel_latched_ = false;
    cancel_reason_ = CancelReason::kNone;
}

void AccController::OnDeltaSpeed(double delta_kph, TimePoint /*now*/)
{
    if (!std::isfinite(delta_kph) || delta_kph == 0.0 || !set_speed_kph_.has_value())
    {
        return;
    }
    ChangeSetSpeed(*set_speed_kph_ + delta_kph);
}

void AccController::ChangeSetSpeed(double set_speed_kph)
{
    const double clamped = std::clamp(set_speed_kph, config_.min_set_speed_kph, config_.max_set_speed_kph);
    if (set_speed_kph_.has_value() && *set_speed_kph_ == clamped)
    {
        return;
    }
    set_speed_kph_ = clamped;
    if (store_ != nullptr)
    {
        (void)store_->Save(clamped);
    }
}

std::optional<Input> AccController::FirstStaleInput(TimePoint now) const
{
    const std::chrono::milliseconds deadlines[] = {
        config_.clock_deadline,
        config_.velocity_deadline,
        config_.obstacle_deadline,
        config_.engage_status_deadline,
    };
    for (std::size_t i = 0; i < Index(Input::kCount); ++i)
    {
        if (!last_fresh_[i].has_value() || (now - *last_fresh_[i]) > deadlines[i])
        {
            return static_cast<Input>(i);
        }
    }
    return std::nullopt;
}

double AccController::ComputeAcceleration() const
{
    const double speed_mps = speed_kph_ / kKphPerMps;
    const double set_mps = set_speed_kph_.value_or(0.0) / kKphPerMps;

    double acceleration = config_.speed_gain * (set_mps - speed_mps);

    if (obstacle_distance_m_ >= 0.0)
    {
        const double desired_gap_m = config_.standstill_gap_m + config_.time_gap_s * std::max(speed_mps, 0.0);
        const double gap_acceleration = config_.gap_gain * (obstacle_distance_m_ - desired_gap_m) +
                                        config_.opening_rate_gain * opening_rate_mps_;
        acceleration = std::min(acceleration, gap_acceleration);
        if (obstacle_distance_m_ < config_.time_gap_s * speed_mps)
        {
            acceleration = std::min(acceleration, -config_.min_gap_braking_mps2);
        }
    }
    if (!std::isfinite(acceleration))
    {
        return 0.0;
    }
    return std::clamp(acceleration, config_.min_acceleration_mps2, config_.max_acceleration_mps2);
}

AccOutput AccController::Step(TimePoint now)
{
    const std::optional<Input> stale = FirstStaleInput(now);
    if (engaged_ && stale.has_value())
    {
        engaged_ = false;
        cancel_latched_ = true;
        cancel_reason_ = ReasonFor(*stale);
    }

    AccOutput out{};
    out.active = engaged_ && engage_status_ && !stale.has_value();
    out.acceleration_mps2 = out.active ? ComputeAcceleration() : 0.0;
    out.target_speed_kph = set_speed_kph_.value_or(0.0);
    out.cancel_request = cancel_latched_;
    out.cancel_reason = cancel_reason_;
    return out;
}

}  // namespace acc
