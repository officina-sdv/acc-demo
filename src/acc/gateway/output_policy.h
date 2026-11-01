// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_GATEWAY_OUTPUT_POLICY_H
#define ACC_GATEWAY_OUTPUT_POLICY_H

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace acc::gateway
{

using Clock = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

/// Command produced by the controller every cycle.
struct Command
{
    double acceleration_mps2{0.0};
    double target_speed_kph{0.0};
    bool cancel_request{false};
};

/// One message to put on the X-COM bus.
struct Publication
{
    std::string key;
    std::string payload;
};

struct OutputPolicyConfig
{
    /// Period of the regular output messages.
    std::chrono::milliseconds period{20};
    /// A controller that sends no command for this long is treated as failed:
    /// the gateway cancels on its behalf and requests zero acceleration.
    std::chrono::milliseconds command_timeout{30};
    /// Also publish the acceleration request under the compatibility key.
    bool publish_compat_key{true};
};

/// Decides what the gateway puts on the bus and when.
///
/// - Nothing is published before the first command.
/// - A new cancel is published at once, together with a zero acceleration.
/// - Every period: acceleration request, set speed, and the cancel while latched.
/// - When the cancel clears, "false" is published once.
/// - When commands stop, the gateway cancels on behalf of the controller.
class OutputPolicy
{
  public:
    explicit OutputPolicy(const OutputPolicyConfig& config);

    void OnCommand(const Command& command, TimePoint now);
    std::vector<Publication> Poll(TimePoint now);

    /// True while the controller has missed its command timeout.
    bool controller_timed_out() const { return timed_out_; }

  private:
    void AppendAll(std::vector<Publication>& out, const Command& command, bool cancel) const;

    OutputPolicyConfig config_;
    std::optional<Command> last_command_{};
    std::optional<TimePoint> last_command_time_{};
    std::optional<TimePoint> last_publish_time_{};
    bool published_cancel_{false};
    bool timed_out_{false};
};

}  // namespace acc::gateway

#endif  // ACC_GATEWAY_OUTPUT_POLICY_H
