// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_COM_ACC_SERVICES_H
#define ACC_COM_ACC_SERVICES_H

#include "score/mw/com/types.h"

#include <chrono>
#include <cstdint>

/// Eclipse S-CORE mw::com service interfaces between the gateway and the controller.
namespace acc::com
{

/// One input sample, stamped with the steady-clock time at which the gateway
/// received it from the bus. Boolean signals carry 0.0 or 1.0.
struct InputSample
{
    double value;
    std::int64_t received_ns;
};

/// Controller output of one cycle.
struct CommandSample
{
    double acceleration_mps2;
    double target_speed_kph;
    bool cancel_request;
    bool active;
    std::uint32_t sequence;
};

inline std::int64_t ToNs(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();
}

inline std::chrono::steady_clock::time_point FromNs(std::int64_t ns)
{
    return std::chrono::steady_clock::time_point{
        std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::nanoseconds{ns})};
}

/// Inputs from the vehicle, offered by the gateway.
template <typename Trait>
class AccInputInterface : public Trait::Base
{
  public:
    using Trait::Base::Base;

    typename Trait::template Event<InputSample> clock_s{*this, "clock_s"};
    typename Trait::template Event<InputSample> velocity_kph{*this, "velocity_kph"};
    typename Trait::template Event<InputSample> obstacle_distance_m{*this, "obstacle_distance_m"};
    typename Trait::template Event<InputSample> engage_status{*this, "engage_status"};
    typename Trait::template Event<InputSample> engage_request{*this, "engage_request"};
    typename Trait::template Event<InputSample> delta_speed_kph{*this, "delta_speed_kph"};
};

/// Commands to the vehicle, offered by the controller.
template <typename Trait>
class AccCommandInterface : public Trait::Base
{
  public:
    using Trait::Base::Base;

    typename Trait::template Event<CommandSample> command{*this, "command"};
};

using AccInputSkeleton = score::mw::com::AsSkeleton<AccInputInterface>;
using AccInputProxy = score::mw::com::AsProxy<AccInputInterface>;
using AccCommandSkeleton = score::mw::com::AsSkeleton<AccCommandInterface>;
using AccCommandProxy = score::mw::com::AsProxy<AccCommandInterface>;

inline constexpr const char* kInputInstance{"acc/input"};
inline constexpr const char* kCommandInstance{"acc/command"};

}  // namespace acc::com

#endif  // ACC_COM_ACC_SERVICES_H
