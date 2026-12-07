// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core_converters.h"

extern "C"
{
    void lamss_log_convert_load(lamss::core::log_convert::Registry& registry)
    {
        lamss::core::log_convert::register_map_converters(registry);
        lamss::core::log_convert::register_moos_converters(registry);
    }
}
