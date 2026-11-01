// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/persistence/async_set_speed_store.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

namespace acc
{
namespace
{

using std::chrono::milliseconds;

/// A store whose writes take a long time, like a flash write with fsync.
class SlowStore final : public SetSpeedStore
{
  public:
    std::optional<double> Load() override
    {
        std::lock_guard<std::mutex> lock{mutex};
        return written.empty() ? initial : std::optional<double>{written.back()};
    }
    bool Save(double value) override
    {
        std::this_thread::sleep_for(write_time);
        std::lock_guard<std::mutex> lock{mutex};
        written.push_back(value);
        return succeed;
    }
    std::vector<double> Written()
    {
        std::lock_guard<std::mutex> lock{mutex};
        return written;
    }

    milliseconds write_time{100};
    std::optional<double> initial{};
    bool succeed{true};
    std::mutex mutex{};
    std::vector<double> written{};
};

TEST(AsyncSetSpeedStoreTest, SaveDoesNotWaitForTheBackend)
{
    SlowStore backend{};
    AsyncSetSpeedStore store{backend};
    const auto start = std::chrono::steady_clock::now();
    EXPECT_TRUE(store.Save(80.0));
    EXPECT_LT(std::chrono::steady_clock::now() - start, milliseconds{20});
    store.WaitIdle();
    EXPECT_EQ(backend.Written(), std::vector<double>{80.0});
}

TEST(AsyncSetSpeedStoreTest, LoadReturnsTheLatestValueBeforeItIsWritten)
{
    SlowStore backend{};
    backend.initial = 60.0;
    AsyncSetSpeedStore store{backend};
    EXPECT_DOUBLE_EQ(store.Load().value_or(0.0), 60.0);
    store.Save(90.0);
    EXPECT_DOUBLE_EQ(store.Load().value_or(0.0), 90.0);
}

TEST(AsyncSetSpeedStoreTest, OnlyTheLatestPendingValueIsWritten)
{
    SlowStore backend{};
    AsyncSetSpeedStore store{backend};
    store.Save(70.0);
    std::this_thread::sleep_for(milliseconds{10});  // 70 is being written
    store.Save(75.0);
    store.Save(80.0);
    store.Save(85.0);
    store.WaitIdle();
    const std::vector<double> written = backend.Written();
    ASSERT_FALSE(written.empty());
    EXPECT_DOUBLE_EQ(written.back(), 85.0);
    EXPECT_LE(written.size(), 2U);
}

TEST(AsyncSetSpeedStoreTest, PendingValueIsWrittenOnDestruction)
{
    SlowStore backend{};
    {
        AsyncSetSpeedStore store{backend};
        store.Save(100.0);
    }
    EXPECT_EQ(backend.Written(), std::vector<double>{100.0});
}

TEST(AsyncSetSpeedStoreTest, ReportsAFailedWrite)
{
    SlowStore backend{};
    backend.write_time = milliseconds{1};
    backend.succeed = false;
    AsyncSetSpeedStore store{backend};
    store.Save(50.0);
    store.WaitIdle();
    EXPECT_FALSE(store.Save(55.0));
}

}  // namespace
}  // namespace acc
