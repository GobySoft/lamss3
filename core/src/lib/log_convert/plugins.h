// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "log_convert.h"

namespace lamss::core::log_convert
{
// Loads a converter plugin, or a library that only brings protobuf types, by path or by name on the
// library path (then beside this library), and calls its lamss_log_convert_load once. Returns the
// path it was loaded from.
std::string load_plugin(const std::string& name, Registry& registry);

// this library's own converters (map, MOOS)
void load_core_converters(Registry& registry);

// <prefix>/share/lamss/log_convert, for the prefix this library is installed in
std::string installed_rules_dir();
} // namespace lamss::core::log_convert
