// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <map>
#include <stdexcept>

#include "input.h"

namespace lamss::core::log_convert
{
namespace
{
std::map<std::string, InputMaker>& makers()
{
    static std::map<std::string, InputMaker> m{{".goby", make_goby_input}};
    return m;
}
} // namespace

void register_input(const std::string& extension, InputMaker maker)
{
    makers()[extension] = std::move(maker);
}

std::vector<std::string> input_extensions()
{
    std::vector<std::string> out;
    for (const auto& kv : makers()) out.push_back(kv.first);
    return out;
}

std::unique_ptr<Input> open_input(const InputSpec& spec)
{
    const auto dot = spec.path.rfind('.');
    const auto slash = spec.path.rfind('/');
    const std::string extension =
        (dot == std::string::npos || (slash != std::string::npos && dot < slash))
            ? ""
            : spec.path.substr(dot);
    auto it = makers().find(extension);
    if (it == makers().end())
        throw std::runtime_error(spec.path + ": no input reads '" + extension + "' files");
    return it->second(spec);
}
} // namespace lamss::core::log_convert
