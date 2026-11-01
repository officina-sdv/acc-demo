// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_PERSISTENCE_KVS_SET_SPEED_STORE_H
#define ACC_PERSISTENCE_KVS_SET_SPEED_STORE_H

#include "src/acc/core/set_speed_store.h"

#include <memory>
#include <optional>
#include <string>

namespace acc
{

/// Set speed storage on the Eclipse S-CORE persistency key-value store.
class KvsSetSpeedStore final : public SetSpeedStore
{
  public:
    /// Opens (or creates) the store in \p directory.
    static std::unique_ptr<KvsSetSpeedStore> Open(const std::string& directory);

    ~KvsSetSpeedStore() override;

    std::optional<double> Load() override;
    bool Save(double set_speed_kph) override;

  private:
    struct Impl;
    explicit KvsSetSpeedStore(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace acc

#endif  // ACC_PERSISTENCE_KVS_SET_SPEED_STORE_H
