// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "icex_converters.h"

extern "C"
{
    void lamss_log_convert_load(lamss::core::log_convert::Registry& registry)
    {
        using namespace lamss::icex::log_convert;
        registry.add("icex_retype", retype);
        registry.add("icex_acomms_config", acomms_config);
        registry.add("icex_queue_size", queue_size);
    }
}
