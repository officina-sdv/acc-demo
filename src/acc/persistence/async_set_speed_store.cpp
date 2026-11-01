// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/persistence/async_set_speed_store.h"

namespace acc
{

AsyncSetSpeedStore::AsyncSetSpeedStore(SetSpeedStore& backend)
    : backend_{backend}, latest_{backend.Load()}, worker_{[this] { Run(); }}
{
}

AsyncSetSpeedStore::~AsyncSetSpeedStore()
{
    {
        std::lock_guard<std::mutex> lock{mutex_};
        stop_ = true;
    }
    wake_.notify_all();
    worker_.join();
}

std::optional<double> AsyncSetSpeedStore::Load()
{
    std::lock_guard<std::mutex> lock{mutex_};
    return latest_;
}

bool AsyncSetSpeedStore::Save(double set_speed_kph)
{
    {
        std::lock_guard<std::mutex> lock{mutex_};
        pending_ = set_speed_kph;
        latest_ = set_speed_kph;
        if (failed_)
        {
            return false;
        }
    }
    wake_.notify_one();
    return true;
}

void AsyncSetSpeedStore::WaitIdle()
{
    std::unique_lock<std::mutex> lock{mutex_};
    idle_.wait(lock, [this] { return !pending_.has_value() && !writing_; });
}

void AsyncSetSpeedStore::Run()
{
    std::unique_lock<std::mutex> lock{mutex_};
    while (true)
    {
        wake_.wait(lock, [this] { return stop_ || pending_.has_value(); });
        if (!pending_.has_value())
        {
            break;  // stop requested and nothing left to write
        }
        const double value = *pending_;
        pending_.reset();
        writing_ = true;
        lock.unlock();
        const bool ok = backend_.Save(value);
        lock.lock();
        writing_ = false;
        failed_ = failed_ || !ok;
        if (!pending_.has_value())
        {
            idle_.notify_all();
        }
    }
    idle_.notify_all();
}

}  // namespace acc
