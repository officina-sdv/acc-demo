// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_PERSISTENCE_ASYNC_SET_SPEED_STORE_H
#define ACC_PERSISTENCE_ASYNC_SET_SPEED_STORE_H

#include "src/acc/core/set_speed_store.h"

#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace acc
{

/// Writes the set speed on a background thread, so that a slow storage write
/// never delays the control cycle. Only the latest value is kept; older
/// pending values are dropped. Pending values are written on destruction.
class AsyncSetSpeedStore final : public SetSpeedStore
{
  public:
    /// \p backend must outlive this object.
    explicit AsyncSetSpeedStore(SetSpeedStore& backend);
    ~AsyncSetSpeedStore() override;

    AsyncSetSpeedStore(const AsyncSetSpeedStore&) = delete;
    AsyncSetSpeedStore& operator=(const AsyncSetSpeedStore&) = delete;

    /// Returns the latest saved value, or the backend's value if none was saved yet.
    std::optional<double> Load() override;
    /// Queues the value and returns at once. Returns false only after a
    /// backend write has failed.
    bool Save(double set_speed_kph) override;

    /// Blocks until every queued value has been written.
    void WaitIdle();

  private:
    void Run();

    SetSpeedStore& backend_;
    std::mutex mutex_{};
    std::condition_variable wake_{};
    std::condition_variable idle_{};
    std::optional<double> pending_{};
    std::optional<double> latest_{};
    bool writing_{false};
    bool failed_{false};
    bool stop_{false};
    std::thread worker_;
};

}  // namespace acc

#endif  // ACC_PERSISTENCE_ASYNC_SET_SPEED_STORE_H
