// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/core/acc_controller.h"

#include <gtest/gtest.h>

#include <chrono>
#include <optional>
#include <vector>

namespace acc
{
namespace
{

using std::chrono::milliseconds;

constexpr milliseconds kInputPeriod{20};

class MemoryStore final : public SetSpeedStore
{
  public:
    std::optional<double> Load() override { return value; }
    bool Save(double set_speed_kph) override
    {
        value = set_speed_kph;
        ++saves;
        return true;
    }
    std::optional<double> value{};
    int saves{0};
};

/// Drives a controller with periodic inputs on a simulated clock.
class AccControllerTest : public ::testing::Test
{
  protected:
    AccControllerTest() : controller_{config_, &store_} {}

    /// Publishes every periodic input once at the current time.
    void FeedAll(double speed_kph, double distance_m = -1.0, bool engage_status = true)
    {
        clock_s_ += 0.02;
        controller_.OnClock(clock_s_, now_);
        controller_.OnVelocity(speed_kph, now_);
        controller_.OnObstacleDistance(distance_m, now_);
        controller_.OnEngageStatus(engage_status, now_);
    }

    /// Runs the inputs and the control cycle for \p duration, skipping \p dropped.
    AccOutput Run(milliseconds duration, double speed_kph, double distance_m = -1.0,
                  std::optional<Input> dropped = std::nullopt)
    {
        AccOutput out{};
        const TimePoint end = now_ + duration;
        while (now_ < end)
        {
            if ((now_ - start_) % kInputPeriod == milliseconds{0})
            {
                clock_s_ += 0.02;
                if (dropped != Input::kClock)
                {
                    controller_.OnClock(clock_s_, now_);
                }
                if (dropped != Input::kVelocity)
                {
                    controller_.OnVelocity(speed_kph, now_);
                }
                if (dropped != Input::kObstacleDistance)
                {
                    controller_.OnObstacleDistance(distance_m, now_);
                }
                if (dropped != Input::kEngageStatus)
                {
                    controller_.OnEngageStatus(true, now_);
                }
            }
            out = controller_.Step(now_);
            now_ += config_.cycle;
        }
        return out;
    }

    /// Feeds inputs, then sends an engage request (rising edge).
    void Engage(double speed_kph, double distance_m = -1.0)
    {
        Run(milliseconds{100}, speed_kph, distance_m);
        controller_.OnEngageRequest(true, now_);
        controller_.OnEngageRequest(false, now_);
    }

    AccConfig config_{};
    MemoryStore store_{};
    AccController controller_;
    TimePoint start_{TimePoint{} + std::chrono::hours{1}};
    TimePoint now_{start_};
    double clock_s_{0.0};
};

// --- Configuration -----------------------------------------------------------

TEST(AccConfigTest, DefaultConfigurationIsValid)
{
    EXPECT_FALSE(Validate(AccConfig{}).has_value());
}

TEST(AccConfigTest, RejectsDeadlineThatCannotMeetReactionBudget)
{
    AccConfig config{};
    config.velocity_deadline = milliseconds{60};
    EXPECT_TRUE(Validate(config).has_value());
}

TEST(AccConfigTest, RejectsInvertedAccelerationLimits)
{
    AccConfig config{};
    config.min_acceleration_mps2 = 1.0;
    config.max_acceleration_mps2 = -1.0;
    EXPECT_TRUE(Validate(config).has_value());
}

// --- Freshness watchdog ------------------------------------------------------

TEST_F(AccControllerTest, NotActiveBeforeEngaged)
{
    const AccOutput out = Run(milliseconds{200}, 80.0);
    EXPECT_FALSE(out.active);
    EXPECT_FALSE(out.cancel_request);
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, 0.0);
}

TEST_F(AccControllerTest, EngageRequestIsRejectedWhileAnInputIsStale)
{
    Run(milliseconds{100}, 80.0, -1.0, Input::kVelocity);
    controller_.OnEngageRequest(true, now_);
    const AccOutput out = controller_.Step(now_);
    EXPECT_FALSE(controller_.engaged());
    EXPECT_FALSE(out.active);
}

class FreshnessTest : public AccControllerTest, public ::testing::WithParamInterface<Input>
{
};

TEST_P(FreshnessTest, StaleInputCancelsAndRequestsZeroAcceleration)
{
    Engage(70.0);
    controller_.OnDeltaSpeed(30.0, now_);  // accelerate before the loss
    AccOutput out = Run(milliseconds{200}, 70.0);
    ASSERT_TRUE(out.active);
    ASSERT_GT(out.acceleration_mps2, 0.0);

    out = Run(milliseconds{100}, 70.0, -1.0, GetParam());
    EXPECT_FALSE(out.active);
    EXPECT_TRUE(out.cancel_request);
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, 0.0);
    EXPECT_NE(out.cancel_reason, CancelReason::kNone);
}

TEST_P(FreshnessTest, CancelStaysLatchedWhenTheInputReturns)
{
    Engage(70.0);
    Run(milliseconds{200}, 70.0);
    Run(milliseconds{100}, 70.0, -1.0, GetParam());
    const AccOutput out = Run(milliseconds{200}, 70.0);
    EXPECT_TRUE(out.cancel_request);
    EXPECT_FALSE(out.active);
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, 0.0);
}

TEST_P(FreshnessTest, NewEngageRequestClearsTheCancel)
{
    Engage(70.0);
    Run(milliseconds{200}, 70.0);
    Run(milliseconds{100}, 70.0, -1.0, GetParam());
    Engage(70.0);
    const AccOutput out = Run(milliseconds{100}, 70.0);
    EXPECT_FALSE(out.cancel_request);
    EXPECT_TRUE(out.active);
}

INSTANTIATE_TEST_SUITE_P(AllPeriodicInputs, FreshnessTest,
                         ::testing::Values(Input::kClock, Input::kVelocity, Input::kObstacleDistance,
                                           Input::kEngageStatus));

TEST_F(AccControllerTest, FrozenVehicleClockCountsAsStale)
{
    Engage(70.0);
    Run(milliseconds{100}, 70.0);
    AccOutput out{};
    const TimePoint end = now_ + milliseconds{100};
    while (now_ < end)
    {
        if ((now_ - start_) % kInputPeriod == milliseconds{0})
        {
            controller_.OnClock(clock_s_, now_);  // same value every time
            controller_.OnVelocity(70.0, now_);
            controller_.OnObstacleDistance(-1.0, now_);
            controller_.OnEngageStatus(true, now_);
        }
        out = controller_.Step(now_);
        now_ += config_.cycle;
    }
    EXPECT_TRUE(out.cancel_request);
    EXPECT_EQ(out.cancel_reason, CancelReason::kStaleClock);
}

// --- Reaction budget ---------------------------------------------------------

class ReactionBudgetTest : public AccControllerTest, public ::testing::WithParamInterface<Input>
{
};

TEST_P(ReactionBudgetTest, CancelWithinBudgetOfTheLastSample)
{
    Engage(70.0);
    Run(milliseconds{200}, 70.0);
    // The last sample of every input was delivered at the most recent input tick.
    const TimePoint last_sample = now_ - ((now_ - start_) % kInputPeriod == milliseconds{0}
                                              ? kInputPeriod
                                              : (now_ - start_) % kInputPeriod);
    std::optional<TimePoint> cancelled_at{};
    for (int i = 0; i < 40 && !cancelled_at; ++i)
    {
        const AccOutput out = Run(config_.cycle, 70.0, -1.0, GetParam());
        if (out.cancel_request)
        {
            cancelled_at = now_ - config_.cycle;
        }
    }
    ASSERT_TRUE(cancelled_at.has_value());
    const auto reaction = std::chrono::duration_cast<milliseconds>(*cancelled_at - last_sample);
    EXPECT_LE(reaction + config_.transport_margin, config_.reaction_budget);
    EXPECT_LE(reaction, milliseconds{50});
}

INSTANTIATE_TEST_SUITE_P(AllPeriodicInputs, ReactionBudgetTest,
                         ::testing::Values(Input::kClock, Input::kVelocity, Input::kObstacleDistance,
                                           Input::kEngageStatus));

// --- Units and limits ----------------------------------------------------------

TEST_F(AccControllerTest, AccelerationNeverExceedsTheLimits)
{
    Engage(30.0);
    controller_.OnDeltaSpeed(150.0, now_);
    AccOutput out = Run(milliseconds{100}, 30.0);
    ASSERT_TRUE(out.active);
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, 2.0);  // far below the set speed

    out = Run(milliseconds{100}, 30.0, 1.0);  // obstacle one metre ahead
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, -3.0);
}

TEST_F(AccControllerTest, AccelerationStaysInRangeOverASweep)
{
    Engage(100.0);
    for (double speed = 0.0; speed <= 200.0; speed += 10.0)
    {
        for (double distance : {-1.0, 0.0, 2.0, 10.0, 40.0, 120.0})
        {
            const AccOutput out = Run(milliseconds{40}, speed, distance);
            EXPECT_GE(out.acceleration_mps2, config_.min_acceleration_mps2);
            EXPECT_LE(out.acceleration_mps2, config_.max_acceleration_mps2);
        }
    }
}

// --- Speed keeping -------------------------------------------------------------

TEST_F(AccControllerTest, EngageTakesCurrentSpeedAsSetSpeed)
{
    Engage(72.4);
    const AccOutput out = Run(milliseconds{40}, 72.4);
    ASSERT_TRUE(controller_.set_speed_kph().has_value());
    EXPECT_NEAR(*controller_.set_speed_kph(), 72.0, 0.5);
    EXPECT_NEAR(out.target_speed_kph, 72.0, 0.5);
    EXPECT_TRUE(out.active);
}

TEST_F(AccControllerTest, AcceleratesBelowAndBrakesAboveSetSpeed)
{
    Engage(80.0);
    EXPECT_GT(Run(milliseconds{40}, 70.0).acceleration_mps2, 0.0);
    EXPECT_LT(Run(milliseconds{40}, 90.0).acceleration_mps2, 0.0);
    EXPECT_NEAR(Run(milliseconds{40}, 80.0).acceleration_mps2, 0.0, 1e-9);
}

TEST_F(AccControllerTest, DeltaSpeedChangesTheSetSpeedWithinRange)
{
    Engage(80.0);
    controller_.OnDeltaSpeed(5.0, now_);
    EXPECT_NEAR(*controller_.set_speed_kph(), 85.0, 1e-9);
    controller_.OnDeltaSpeed(0.0, now_);
    EXPECT_NEAR(*controller_.set_speed_kph(), 85.0, 1e-9);
    controller_.OnDeltaSpeed(500.0, now_);
    EXPECT_NEAR(*controller_.set_speed_kph(), config_.max_set_speed_kph, 1e-9);
    controller_.OnDeltaSpeed(-500.0, now_);
    EXPECT_NEAR(*controller_.set_speed_kph(), config_.min_set_speed_kph, 1e-9);
}

TEST_F(AccControllerTest, EngageStatusOffMeansNoRequestButNoCancel)
{
    Engage(80.0);
    controller_.OnDeltaSpeed(40.0, now_);
    AccOutput out{};
    for (int i = 0; i < 10; ++i)
    {
        FeedAll(80.0, -1.0, false);
        out = controller_.Step(now_);
        now_ += kInputPeriod;
    }
    EXPECT_FALSE(out.active);
    EXPECT_FALSE(out.cancel_request);
    EXPECT_DOUBLE_EQ(out.acceleration_mps2, 0.0);
}

// --- Gap keeping -------------------------------------------------------------

TEST_F(AccControllerTest, BrakesForCloseLeadVehicleBelowSetSpeed)
{
    Engage(72.0, -1.0);
    controller_.OnDeltaSpeed(38.0, now_);
    // 72 km/h = 20 m/s; time gap 1.8 s -> 36 m. The lead vehicle is 20 m ahead.
    const AccOutput out = Run(milliseconds{200}, 72.0, 20.0);
    ASSERT_TRUE(out.active);
    EXPECT_LT(out.acceleration_mps2, 0.0);
}

TEST_F(AccControllerTest, IgnoresObstacleBeyondTheDesiredGap)
{
    Engage(72.0);
    controller_.OnDeltaSpeed(18.0, now_);
    const AccOutput out = Run(milliseconds{200}, 72.0, 140.0);
    EXPECT_GT(out.acceleration_mps2, 0.0);
}

TEST_F(AccControllerTest, BrakesHarderWhenClosingIn)
{
    Engage(90.0);
    controller_.OnDeltaSpeed(10.0, now_);
    Run(milliseconds{200}, 90.0, 60.0);
    const double steady = controller_.Step(now_).acceleration_mps2;
    // Gap shrinks by 10 m/s.
    AccOutput out{};
    double distance = 60.0;
    for (int i = 0; i < 10; ++i)
    {
        distance -= 0.2;
        out = Run(kInputPeriod, 90.0, distance);
    }
    EXPECT_LT(out.acceleration_mps2, steady);
}

// --- Set speed persistence ---------------------------------------------------

TEST_F(AccControllerTest, SetSpeedIsSavedWhenItChanges)
{
    Engage(80.0);
    EXPECT_NEAR(store_.value.value_or(0.0), 80.0, 1e-9);
    controller_.OnDeltaSpeed(10.0, now_);
    EXPECT_NEAR(store_.value.value_or(0.0), 90.0, 1e-9);
}

TEST(AccControllerRestartTest, StoredSetSpeedIsRestoredAndUsedOnEngage)
{
    MemoryStore store{};
    store.value = 95.0;
    AccController controller{AccConfig{}, &store};
    ASSERT_TRUE(controller.set_speed_kph().has_value());
    EXPECT_NEAR(*controller.set_speed_kph(), 95.0, 1e-9);
    EXPECT_FALSE(controller.engaged());

    // Engaging resumes the stored set speed instead of taking the current speed.
    const TimePoint t0 = TimePoint{} + std::chrono::hours{1};
    controller.OnClock(1.0, t0);
    controller.OnVelocity(60.0, t0);
    controller.OnObstacleDistance(-1.0, t0);
    controller.OnEngageStatus(true, t0);
    controller.OnEngageRequest(true, t0);
    const AccOutput out = controller.Step(t0);
    EXPECT_TRUE(out.active);
    EXPECT_NEAR(out.target_speed_kph, 95.0, 1e-9);
    EXPECT_GT(out.acceleration_mps2, 0.0);
}

}  // namespace
}  // namespace acc
