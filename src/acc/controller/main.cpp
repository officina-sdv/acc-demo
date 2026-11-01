// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
//
// acc_controller: runs the adaptive cruise controller. Reads vehicle inputs
// from the gateway over mw::com, stores the set speed in the S-CORE key-value
// store and offers the command service back to the gateway.

#include "src/acc/com/acc_services.h"
#include "src/acc/core/acc_controller.h"
#include "src/acc/persistence/async_set_speed_store.h"
#include "src/acc/persistence/kvs_set_speed_store.h"

#include "score/mw/com/runtime.h"
#include "score/mw/com/runtime_configuration.h"
#include "score/mw/log/logging.h"

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

namespace
{

std::atomic<bool> g_running{true};

void OnSignal(int /*signal*/)
{
    g_running.store(false);
}

struct Options
{
    std::string kvs_dir{"./run/kvs/"};
    std::string manifest{"./etc/mw_com_config.json"};
};

void PrintUsage()
{
    std::cout << "Usage: acc_controller [--kvs-dir DIR] [--service_instance_manifest FILE]\n";
}

std::optional<Options> ParseOptions(int argc, const char* argv[])
{
    Options options{};
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg{argv[i]};
        const bool has_value = i + 1 < argc;
        if (arg == "--kvs-dir" && has_value)
        {
            options.kvs_dir = argv[++i];
        }
        else if (arg == "--service_instance_manifest" && has_value)
        {
            options.manifest = argv[++i];
        }
        else
        {
            return std::nullopt;
        }
    }
    if (!options.kvs_dir.empty() && options.kvs_dir.back() != '/')
    {
        options.kvs_dir += '/';
    }
    return options;
}

template <typename Event, typename Handler>
void Drain(Event& event, Handler&& handler)
{
    (void)event.GetNewSamples([&handler](auto sample) { handler(*sample); }, 16U);
}

}  // namespace

int main(int argc, const char* argv[])
{
    const std::optional<Options> options = ParseOptions(argc, argv);
    if (!options.has_value())
    {
        PrintUsage();
        return EXIT_FAILURE;
    }
    std::signal(SIGINT, OnSignal);
    std::signal(SIGTERM, OnSignal);

    score::mw::com::runtime::InitializeRuntime(
        score::mw::com::runtime::RuntimeConfiguration{score::filesystem::Path{options->manifest}});

    const acc::AccConfig config{};
    if (const auto error = acc::Validate(config); error.has_value())
    {
        score::mw::log::LogError() << "invalid configuration: " << *error;
        return EXIT_FAILURE;
    }

    auto store = acc::KvsSetSpeedStore::Open(options->kvs_dir);
    if (store == nullptr)
    {
        score::mw::log::LogError() << "cannot open the set speed store in " << options->kvs_dir;
        return EXIT_FAILURE;
    }
    // Storage writes run on their own thread so that they never delay the control cycle.
    acc::AsyncSetSpeedStore async_store{*store};
    acc::AccController controller{config, &async_store};
    if (controller.set_speed_kph().has_value())
    {
        score::mw::log::LogInfo() << "restored set speed " << *controller.set_speed_kph() << " km/h";
    }

    auto command_specifier = score::mw::com::InstanceSpecifier::Create(std::string{acc::com::kCommandInstance});
    auto input_specifier = score::mw::com::InstanceSpecifier::Create(std::string{acc::com::kInputInstance});
    if (!command_specifier.has_value() || !input_specifier.has_value())
    {
        score::mw::log::LogError() << "invalid mw::com instance specifier";
        return EXIT_FAILURE;
    }

    auto skeleton_result = acc::com::AccCommandSkeleton::Create(command_specifier.value());
    if (!skeleton_result.has_value())
    {
        score::mw::log::LogError() << "cannot create the command service";
        return EXIT_FAILURE;
    }
    auto skeleton = std::move(skeleton_result).value();
    if (!skeleton.OfferService().has_value())
    {
        score::mw::log::LogError() << "cannot offer the command service";
        return EXIT_FAILURE;
    }

    std::optional<acc::com::AccInputProxy> proxy{};
    while (g_running.load() && !proxy.has_value())
    {
        auto handles = acc::com::AccInputProxy::FindService(input_specifier.value());
        if (handles.has_value() && !handles.value().empty())
        {
            auto proxy_result = acc::com::AccInputProxy::Create(handles.value().front());
            if (proxy_result.has_value())
            {
                proxy.emplace(std::move(proxy_result).value());
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    if (!proxy.has_value())
    {
        skeleton.StopOfferService();
        return EXIT_SUCCESS;
    }
    for (auto* event : {&proxy->clock_s, &proxy->velocity_kph, &proxy->obstacle_distance_m, &proxy->engage_status,
                        &proxy->engage_request, &proxy->delta_speed_kph})
    {
        if (!event->Subscribe(16U).has_value())
        {
            score::mw::log::LogError() << "cannot subscribe to an input event";
            return EXIT_FAILURE;
        }
    }
    score::mw::log::LogInfo() << "connected to the gateway; control cycle " << config.cycle.count() << " ms";

    using acc::com::FromNs;
    using acc::com::InputSample;
    std::uint32_t sequence{0};
    bool was_active{false};
    bool was_cancelled{false};
    auto next_cycle = acc::Clock::now();
    while (g_running.load())
    {
        // Periodic signals first, so that an engage request sees fresh inputs.
        Drain(proxy->clock_s, [&](const InputSample& s) { controller.OnClock(s.value, FromNs(s.received_ns)); });
        Drain(proxy->velocity_kph,
              [&](const InputSample& s) { controller.OnVelocity(s.value, FromNs(s.received_ns)); });
        Drain(proxy->obstacle_distance_m,
              [&](const InputSample& s) { controller.OnObstacleDistance(s.value, FromNs(s.received_ns)); });
        Drain(proxy->engage_status,
              [&](const InputSample& s) { controller.OnEngageStatus(s.value != 0.0, FromNs(s.received_ns)); });
        Drain(proxy->delta_speed_kph,
              [&](const InputSample& s) { controller.OnDeltaSpeed(s.value, FromNs(s.received_ns)); });
        Drain(proxy->engage_request,
              [&](const InputSample& s) { controller.OnEngageRequest(s.value != 0.0, FromNs(s.received_ns)); });

        const acc::AccOutput out = controller.Step(acc::Clock::now());
        const acc::com::CommandSample command{out.acceleration_mps2, out.target_speed_kph, out.cancel_request,
                                              out.active, sequence++};
        (void)skeleton.command.Send(command);

        if (out.cancel_request && !was_cancelled)
        {
            score::mw::log::LogWarn() << "cancel: " << acc::ToString(out.cancel_reason);
        }
        if (out.active != was_active)
        {
            score::mw::log::LogInfo() << (out.active ? "active, set speed " : "inactive, set speed ")
                                      << out.target_speed_kph << " km/h";
        }
        was_active = out.active;
        was_cancelled = out.cancel_request;

        next_cycle += config.cycle;
        const auto now = acc::Clock::now();
        if (next_cycle < now)
        {
            next_cycle = now;  // overrun: do not try to catch up
        }
        std::this_thread::sleep_until(next_cycle);
    }

    skeleton.StopOfferService();
    score::mw::log::LogInfo() << "stopped";
    return EXIT_SUCCESS;
}
