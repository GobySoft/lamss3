// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "log_convert.h"

namespace lamss::icex::log_convert
{
using lamss::core::log_convert::Context;
using lamss::core::log_convert::Entry;

// Today's full name of a type the 2019-2020 logs name; empty when there is none.
std::string current_type_name(const std::string& recorded);

// Today's DCCL id of the type a 2020 queue used `recorded_id` for; 0 when unknown.
int current_dccl_id(int recorded_id);

// Parses the entry with its recorded descriptor and copies it, field by field name, into
// args["type"] (on args["group"] if given). Local x/y fields that are longitude/latitude today are
// converted with the session datum unless args["local_xy"] is "keep".
std::vector<Entry> retype(const Entry& in, const Context& ctx);

// pAcommsHandlerConfig: queue and translator entries renamed to today's types.
std::vector<Entry> acomms_config(const Entry& in, const Context& ctx);

// QueueSize: the 2020 DCCL id replaced by today's; dropped when the type has no current id.
std::vector<Entry> queue_size(const Entry& in, const Context& ctx);
} // namespace lamss::icex::log_convert
