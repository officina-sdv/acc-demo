// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/persistence/kvs_set_speed_store.h"

#include "src/acc/core/acc_controller.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace acc
{
namespace
{

std::string FreshDirectory(const std::string& name)
{
    const char* tmp = std::getenv("TEST_TMPDIR");
    std::filesystem::path dir = std::filesystem::path{tmp != nullptr ? tmp : "/tmp"} / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir.string() + "/";
}

TEST(KvsSetSpeedStoreTest, EmptyStoreHasNoSetSpeed)
{
    auto store = KvsSetSpeedStore::Open(FreshDirectory("empty"));
    ASSERT_NE(store, nullptr);
    EXPECT_FALSE(store->Load().has_value());
}

TEST(KvsSetSpeedStoreTest, SetSpeedSurvivesReopening)
{
    const std::string dir = FreshDirectory("reopen");
    {
        auto store = KvsSetSpeedStore::Open(dir);
        ASSERT_NE(store, nullptr);
        ASSERT_TRUE(store->Save(87.0));
    }
    auto reopened = KvsSetSpeedStore::Open(dir);
    ASSERT_NE(reopened, nullptr);
    ASSERT_TRUE(reopened->Load().has_value());
    EXPECT_DOUBLE_EQ(*reopened->Load(), 87.0);
}

TEST(KvsSetSpeedStoreTest, LatestValueWins)
{
    const std::string dir = FreshDirectory("latest");
    {
        auto store = KvsSetSpeedStore::Open(dir);
        ASSERT_TRUE(store->Save(60.0));
        ASSERT_TRUE(store->Save(75.0));
    }
    EXPECT_DOUBLE_EQ(KvsSetSpeedStore::Open(dir)->Load().value_or(0.0), 75.0);
}

TEST(KvsSetSpeedStoreTest, ControllerSetSpeedSurvivesARestart)
{
    const std::string dir = FreshDirectory("restart");
    const TimePoint t0 = TimePoint{} + std::chrono::hours{1};
    {
        auto store = KvsSetSpeedStore::Open(dir);
        AccController controller{AccConfig{}, store.get()};
        controller.OnClock(1.0, t0);
        controller.OnVelocity(80.0, t0);
        controller.OnObstacleDistance(-1.0, t0);
        controller.OnEngageStatus(true, t0);
        controller.OnEngageRequest(true, t0);
        controller.OnDeltaSpeed(10.0, t0);
        ASSERT_NEAR(controller.set_speed_kph().value_or(0.0), 90.0, 1e-9);
    }
    // New process: new store instance and new controller on the same directory.
    auto store = KvsSetSpeedStore::Open(dir);
    AccController restarted{AccConfig{}, store.get()};
    ASSERT_TRUE(restarted.set_speed_kph().has_value());
    EXPECT_NEAR(*restarted.set_speed_kph(), 90.0, 1e-9);
    EXPECT_FALSE(restarted.engaged());
}

}  // namespace
}  // namespace acc
