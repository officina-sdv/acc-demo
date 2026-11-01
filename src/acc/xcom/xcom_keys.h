// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_XCOM_XCOM_KEYS_H
#define ACC_XCOM_XCOM_KEYS_H

#include <string_view>

/// X-COM (Zenoh) key expressions used by the ACC. Every payload is UTF-8 text.
namespace acc::xcom
{

// Inputs
/// Vehicle clock, elapsed time in seconds.
inline constexpr std::string_view kClockStatus{"vehicle/status/clock_status"};
/// Vehicle speed in km/h.
inline constexpr std::string_view kVelocityStatus{"vehicle/status/velocity_status"};
/// Driver's engage request, boolean.
inline constexpr std::string_view kEngageRequest{"vehicle/control/cc_engage_req"};
/// Driver's set speed change in km/h.
inline constexpr std::string_view kDeltaSpeed{"vehicle/control/delta_speed"};
/// Distance to the nearest obstacle ahead in metres, -1 when there is none.
inline constexpr std::string_view kObstacleDistance{"adas/radar_sensor/near_obstacle_distance"};
/// Cruise control engaged status from the vehicle control unit, boolean.
inline constexpr std::string_view kEngageStatus{"vcu/control/cc_engage_sts"};

// Outputs
/// Set speed in km/h.
inline constexpr std::string_view kTargetSpeed{"adas/cruise_control/target_speed"};
/// Acceleration request in m/s^2, range [-3, +2]. The unit is part of the key.
inline constexpr std::string_view kAccelerationRequest{"adas/cruise_control/acceleration_request_mps2"};
/// Compatibility key for vehicle units that read the acceleration request
/// under its historical spelling. Same value and unit (m/s^2).
inline constexpr std::string_view kAccelerationRequestCompat{"adas/cruise_control/thruttle_req"};
/// Cancel request, boolean. Repeated every output cycle while latched.
inline constexpr std::string_view kCancelRequest{"adas/cruise_control/cancel_req"};

}  // namespace acc::xcom

#endif  // ACC_XCOM_XCOM_KEYS_H
