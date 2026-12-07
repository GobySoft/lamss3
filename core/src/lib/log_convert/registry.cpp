// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "log_convert.h"

namespace lamss::core::log_convert
{
void Registry::add(const std::string& name, Converter converter)
{
    converters_[name] = std::move(converter);
}

const Converter* Registry::find(const std::string& name) const
{
    auto it = converters_.find(name);
    return it == converters_.end() ? nullptr : &it->second;
}

Registry& registry()
{
    static Registry r;
    return r;
}
} // namespace lamss::core::log_convert
