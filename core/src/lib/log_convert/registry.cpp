// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "log_convert.h"

void lamss::core::log_convert::Registry::add(const std::string& name, Converter converter)
{
    converters_[name] = std::move(converter);
}

const lamss::core::log_convert::Converter*
lamss::core::log_convert::Registry::find(const std::string& name) const
{
    auto it = converters_.find(name);
    return it == converters_.end() ? nullptr : &it->second;
}

lamss::core::log_convert::Registry& lamss::core::log_convert::registry()
{
    static Registry registry;
    return registry;
}
