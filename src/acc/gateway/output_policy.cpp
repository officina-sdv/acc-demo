// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/gateway/output_policy.h"

#include "src/acc/xcom/payload.h"
#include "src/acc/xcom/xcom_keys.h"

namespace acc::gateway
{

OutputPolicy::OutputPolicy(const OutputPolicyConfig& config) : config_{config} {}

void OutputPolicy::OnCommand(const Command& command, TimePoint now)
{
    last_command_ = command;
    last_command_time_ = now;
}

void OutputPolicy::AppendAll(std::vector<Publication>& out, const Command& command, bool cancel) const
{
    const std::string acceleration = xcom::FormatNumber(cancel ? 0.0 : command.acceleration_mps2);
    out.push_back({std::string{xcom::kAccelerationRequest}, acceleration});
    if (config_.publish_compat_key)
    {
        out.push_back({std::string{xcom::kAccelerationRequestCompat}, acceleration});
    }
    out.push_back({std::string{xcom::kTargetSpeed}, xcom::FormatNumber(command.target_speed_kph)});
}

std::vector<Publication> OutputPolicy::Poll(TimePoint now)
{
    std::vector<Publication> out{};
    if (!last_command_.has_value())
    {
        return out;
    }

    timed_out_ = (now - *last_command_time_) > config_.command_timeout;
    const bool cancel = timed_out_ || last_command_->cancel_request;

    const bool cancel_changed = cancel != published_cancel_;
    const bool period_elapsed = !last_publish_time_.has_value() || (now - *last_publish_time_) >= config_.period;
    if (!cancel_changed && !period_elapsed)
    {
        return out;
    }

    // Cancel first, so that a reader sees it before the zero acceleration.
    if (cancel || cancel_changed)
    {
        out.push_back({std::string{xcom::kCancelRequest}, xcom::FormatBool(cancel)});
    }
    AppendAll(out, *last_command_, cancel);
    published_cancel_ = cancel;
    last_publish_time_ = now;
    return out;
}

}  // namespace acc::gateway
