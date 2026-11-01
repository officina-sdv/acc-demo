// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/gateway/output_policy.h"

#include "src/acc/xcom/xcom_keys.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace acc::gateway
{
namespace
{

using std::chrono::milliseconds;

const Publication* Find(const std::vector<Publication>& pubs, std::string_view key)
{
    const auto it = std::find_if(pubs.begin(), pubs.end(), [key](const Publication& p) { return p.key == key; });
    return it == pubs.end() ? nullptr : &*it;
}

class OutputPolicyTest : public ::testing::Test
{
  protected:
    TimePoint now_{TimePoint{} + std::chrono::hours{1}};
    OutputPolicy policy_{OutputPolicyConfig{}};
};

TEST_F(OutputPolicyTest, NothingBeforeTheFirstCommand)
{
    EXPECT_TRUE(policy_.Poll(now_).empty());
    EXPECT_TRUE(policy_.Poll(now_ + milliseconds{100}).empty());
}

TEST_F(OutputPolicyTest, PublishesAccelerationSetSpeedAndCompatKeyEachPeriod)
{
    policy_.OnCommand(Command{1.5, 80.0, false}, now_);
    auto pubs = policy_.Poll(now_);
    ASSERT_NE(Find(pubs, xcom::kAccelerationRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kAccelerationRequest)->payload, "1.500");
    ASSERT_NE(Find(pubs, xcom::kAccelerationRequestCompat), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kAccelerationRequestCompat)->payload, "1.500");
    ASSERT_NE(Find(pubs, xcom::kTargetSpeed), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kTargetSpeed)->payload, "80.000");
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest), nullptr);

    policy_.OnCommand(Command{1.5, 80.0, false}, now_ + milliseconds{5});
    EXPECT_TRUE(policy_.Poll(now_ + milliseconds{5}).empty());
    policy_.OnCommand(Command{1.5, 80.0, false}, now_ + milliseconds{20});
    EXPECT_FALSE(policy_.Poll(now_ + milliseconds{20}).empty());
}

TEST_F(OutputPolicyTest, CompatKeyCanBeSwitchedOff)
{
    OutputPolicyConfig config{};
    config.publish_compat_key = false;
    OutputPolicy policy{config};
    policy.OnCommand(Command{1.0, 80.0, false}, now_);
    EXPECT_EQ(Find(policy.Poll(now_), xcom::kAccelerationRequestCompat), nullptr);
}

TEST_F(OutputPolicyTest, NewCancelIsPublishedImmediately)
{
    policy_.OnCommand(Command{1.0, 80.0, false}, now_);
    (void)policy_.Poll(now_);
    const TimePoint t = now_ + milliseconds{3};
    policy_.OnCommand(Command{0.0, 80.0, true}, t);
    const auto pubs = policy_.Poll(t);
    ASSERT_NE(Find(pubs, xcom::kCancelRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest)->payload, "true");
    ASSERT_NE(Find(pubs, xcom::kAccelerationRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kAccelerationRequest)->payload, "0.000");
}

TEST_F(OutputPolicyTest, CancelIsRepeatedWhileLatchedAndClearedOnce)
{
    policy_.OnCommand(Command{0.0, 80.0, true}, now_);
    (void)policy_.Poll(now_);
    policy_.OnCommand(Command{0.0, 80.0, true}, now_ + milliseconds{20});
    auto pubs = policy_.Poll(now_ + milliseconds{20});
    ASSERT_NE(Find(pubs, xcom::kCancelRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest)->payload, "true");

    policy_.OnCommand(Command{0.5, 80.0, false}, now_ + milliseconds{25});
    pubs = policy_.Poll(now_ + milliseconds{25});
    ASSERT_NE(Find(pubs, xcom::kCancelRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest)->payload, "false");

    policy_.OnCommand(Command{0.5, 80.0, false}, now_ + milliseconds{45});
    pubs = policy_.Poll(now_ + milliseconds{45});
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest), nullptr);
}

TEST_F(OutputPolicyTest, SilentControllerIsCancelledByTheGateway)
{
    policy_.OnCommand(Command{1.8, 80.0, false}, now_);
    (void)policy_.Poll(now_);
    EXPECT_FALSE(policy_.controller_timed_out());

    // No command for longer than the timeout.
    const TimePoint t = now_ + milliseconds{31};
    const auto pubs = policy_.Poll(t);
    EXPECT_TRUE(policy_.controller_timed_out());
    ASSERT_NE(Find(pubs, xcom::kCancelRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kCancelRequest)->payload, "true");
    ASSERT_NE(Find(pubs, xcom::kAccelerationRequest), nullptr);
    EXPECT_EQ(Find(pubs, xcom::kAccelerationRequest)->payload, "0.000");

    // The controller comes back without a cancel: follow it again.
    policy_.OnCommand(Command{0.0, 80.0, false}, t + milliseconds{100});
    const auto back = policy_.Poll(t + milliseconds{100});
    EXPECT_FALSE(policy_.controller_timed_out());
    ASSERT_NE(Find(back, xcom::kCancelRequest), nullptr);
    EXPECT_EQ(Find(back, xcom::kCancelRequest)->payload, "false");
}

}  // namespace
}  // namespace acc::gateway
