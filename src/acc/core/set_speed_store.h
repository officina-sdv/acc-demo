// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#ifndef ACC_CORE_SET_SPEED_STORE_H
#define ACC_CORE_SET_SPEED_STORE_H

#include <optional>

namespace acc
{

/// Persistent storage of the driver's set speed.
class SetSpeedStore
{
  public:
    virtual ~SetSpeedStore() = default;

    /// Returns the stored set speed in km/h, if there is one.
    virtual std::optional<double> Load() = 0;

    /// Stores the set speed in km/h durably. Returns false on failure.
    virtual bool Save(double set_speed_kph) = 0;
};

}  // namespace acc

#endif  // ACC_CORE_SET_SPEED_STORE_H
