// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 The Officina SDV Authors
#include "src/acc/persistence/kvs_set_speed_store.h"

#include "kvsbuilder.hpp"

#include <utility>
#include <variant>

namespace acc
{
namespace
{

constexpr std::string_view kSetSpeedKey{"set_speed_kph"};

}  // namespace

struct KvsSetSpeedStore::Impl
{
    explicit Impl(score::mw::per::kvs::Kvs&& store) : kvs{std::move(store)} {}
    score::mw::per::kvs::Kvs kvs;
};

std::unique_ptr<KvsSetSpeedStore> KvsSetSpeedStore::Open(const std::string& directory)
{
    auto result = score::mw::per::kvs::KvsBuilder{score::mw::per::kvs::InstanceId{0}}
                      .need_defaults_flag(false)
                      .need_kvs_flag(false)
                      .dir(std::string{directory})
                      .build();
    if (!result.has_value())
    {
        return nullptr;
    }
    return std::unique_ptr<KvsSetSpeedStore>{
        new KvsSetSpeedStore{std::make_unique<Impl>(std::move(result).value())}};
}

KvsSetSpeedStore::KvsSetSpeedStore(std::unique_ptr<Impl> impl) : impl_{std::move(impl)} {}

KvsSetSpeedStore::~KvsSetSpeedStore() = default;

std::optional<double> KvsSetSpeedStore::Load()
{
    auto exists = impl_->kvs.key_exists(kSetSpeedKey);
    if (!exists.has_value() || !exists.value())
    {
        return std::nullopt;
    }
    auto value = impl_->kvs.get_value(kSetSpeedKey);
    if (!value.has_value() || value.value().getType() != score::mw::per::kvs::KvsValue::Type::f64)
    {
        return std::nullopt;
    }
    return std::get<double>(value.value().getValue());
}

bool KvsSetSpeedStore::Save(double set_speed_kph)
{
    if (!impl_->kvs.set_value(kSetSpeedKey, score::mw::per::kvs::KvsValue{set_speed_kph}).has_value())
    {
        return false;
    }
    return impl_->kvs.flush().has_value();
}

}  // namespace acc
