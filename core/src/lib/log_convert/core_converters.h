// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "log_convert.h"

namespace lamss::core::log_convert
{
void register_map_converters(Registry& registry);
void register_moos_converters(Registry& registry);
} // namespace lamss::core::log_convert
