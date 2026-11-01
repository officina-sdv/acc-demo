// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
//
// acc_gateway: bridges the X-COM bus (Zenoh) and the controller (mw::com).
// Vehicle inputs are parsed, time-stamped and forwarded to the controller.
// Controller commands are published on the bus according to OutputPolicy.

#include "src/acc/com/acc_services.h"
#include "src/acc/gateway/output_policy.h"
#include "src/acc/xcom/payload.h"
#include "src/acc/xcom/xcom_keys.h"

#include "score/mw/com/runtime.h"
#include "score/mw/com/runtime_configuration.h"
#include "score/mw/log/logging.h"

#include "zenoh.hxx"

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace
{

std::atomic<bool> g_running{true};

void OnSignal(int /*signal*/)
{
    g_running.store(false);
}

struct Options
{
    std::string connect{"tcp/127.0.0.1:7447"};
    std::string manifest{"./etc/mw_com_config.json"};
    bool compat_key{true};
};

void PrintUsage()
{
    std::cout << "Usage: acc_gateway [--connect ENDPOINT] [--service_instance_manifest FILE] [--no-compat-key]\n";
}

std::optional<Options> ParseOptions(int argc, const char* argv[])
{
    Options options{};
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg{argv[i]};
        const bool has_value = i + 1 < argc;
        if (arg == "--connect" && has_value)
        {
            options.connect = argv[++i];
        }
        else if (arg == "--service_instance_manifest" && has_value)
        {
            options.manifest = argv[++i];
        }
        else if (arg == "--no-compat-key")
        {
            options.compat_key = false;
        }
        else
        {
            return std::nullopt;
        }
    }
    return options;
}

std::optional<zenoh::Session> Connect(const std::string& endpoint)
{
    while (g_running.load())
    {
        try
        {
            zenoh::Config config = zenoh::Config::create_default();
            config.insert(Z_CONFIG_MODE_KEY, "client");
            config.insert(Z_CONFIG_CONNECT_KEY, endpoint.c_str());
            return zenoh::Session::open(std::move(config));
        }
        catch (const zenoh::ZException& e)
        {
            score::mw::log::LogWarn() << "cannot reach the bus at " << endpoint << ", retrying";
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{500});
    }
    return std::nullopt;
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

    auto input_specifier = score::mw::com::InstanceSpecifier::Create(std::string{acc::com::kInputInstance});
    auto command_specifier = score::mw::com::InstanceSpecifier::Create(std::string{acc::com::kCommandInstance});
    if (!input_specifier.has_value() || !command_specifier.has_value())
    {
        score::mw::log::LogError() << "invalid mw::com instance specifier";
        return EXIT_FAILURE;
    }
    auto skeleton_result = acc::com::AccInputSkeleton::Create(input_specifier.value());
    if (!skeleton_result.has_value())
    {
        score::mw::log::LogError() << "cannot create the input service";
        return EXIT_FAILURE;
    }
    auto skeleton = std::move(skeleton_result).value();
    if (!skeleton.OfferService().has_value())
    {
        score::mw::log::LogError() << "cannot offer the input service";
        return EXIT_FAILURE;
    }

    std::optional<zenoh::Session> session = Connect(options->connect);
    if (!session.has_value())
    {
        skeleton.StopOfferService();
        return EXIT_SUCCESS;
    }
    score::mw::log::LogInfo() << "connected to the bus at " << options->connect;

    // Inputs: bus -> controller. Each sample is stamped on reception.
    std::mutex send_mutex{};
    using Event = decltype(skeleton.clock_s);
    using Parser = std::function<std::optional<double>(std::string_view)>;
    const Parser number = [](std::string_view text) { return acc::xcom::ParseNumber(text); };
    const Parser boolean = [](std::string_view text) -> std::optional<double> {
        const auto value = acc::xcom::ParseBool(text);
        return value.has_value() ? std::optional<double>{*value ? 1.0 : 0.0} : std::nullopt;
    };
    const std::vector<std::tuple<std::string_view, Event*, Parser>> routes = {
        {acc::xcom::kClockStatus, &skeleton.clock_s, number},
        {acc::xcom::kVelocityStatus, &skeleton.velocity_kph, number},
        {acc::xcom::kObstacleDistance, &skeleton.obstacle_distance_m, number},
        {acc::xcom::kEngageStatus, &skeleton.engage_status, boolean},
        {acc::xcom::kEngageRequest, &skeleton.engage_request, boolean},
        {acc::xcom::kDeltaSpeed, &skeleton.delta_speed_kph, number},
    };
    std::vector<zenoh::Subscriber<void>> subscribers{};
    for (const auto& [key, event, parse] : routes)
    {
        Event* target = event;
        Parser parser = parse;
        subscribers.push_back(session->declare_subscriber(
            zenoh::KeyExpr{std::string{key}},
            [target, parser, &send_mutex](const zenoh::Sample& sample) {
                const auto received = acc::gateway::Clock::now();
                const auto value = parser(sample.get_payload().as_string());
                if (!value.has_value())
                {
                    return;  // malformed samples do not refresh the input
                }
                std::lock_guard<std::mutex> lock{send_mutex};
                (void)target->Send(acc::com::InputSample{*value, acc::com::ToNs(received)});
            },
            zenoh::closures::none));
    }

    // Outputs: controller -> bus.
    acc::gateway::OutputPolicyConfig policy_config{};
    policy_config.publish_compat_key = options->compat_key;
    acc::gateway::OutputPolicy policy{policy_config};
    std::optional<acc::com::AccCommandProxy> proxy{};
    auto next_find = acc::gateway::Clock::now();
    bool was_timed_out{false};

    while (g_running.load())
    {
        const auto now = acc::gateway::Clock::now();
        if (!proxy.has_value() && now >= next_find)
        {
            next_find = now + std::chrono::milliseconds{20};
            auto handles = acc::com::AccCommandProxy::FindService(command_specifier.value());
            if (handles.has_value() && !handles.value().empty())
            {
                auto proxy_result = acc::com::AccCommandProxy::Create(handles.value().front());
                if (proxy_result.has_value() && proxy_result.value().command.Subscribe(16U).has_value())
                {
                    proxy.emplace(std::move(proxy_result).value());
                    score::mw::log::LogInfo() << "connected to the controller";
                }
            }
        }
        if (proxy.has_value())
        {
            (void)proxy->command.GetNewSamples(
                [&policy, now](auto sample) {
                    policy.OnCommand(
                        acc::gateway::Command{sample->acceleration_mps2, sample->target_speed_kph,
                                              sample->cancel_request},
                        now);
                },
                16U);
        }
        for (const auto& publication : policy.Poll(now))
        {
            session->put(zenoh::KeyExpr{publication.key}, zenoh::Bytes{publication.payload});
        }
        if (policy.controller_timed_out() != was_timed_out)
        {
            was_timed_out = policy.controller_timed_out();
            if (was_timed_out)
            {
                score::mw::log::LogWarn() << "controller silent: cancelling on its behalf";
            }
            else
            {
                score::mw::log::LogInfo() << "controller commands resumed";
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }

    score::mw::log::LogInfo() << "stopping";
    skeleton.StopOfferService();
    // Leave without tearing down the Zenoh background tasks, which can block
    // inside a subscriber callback during shutdown.
    std::cout.flush();
    _exit(EXIT_SUCCESS);
}
