// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <chrono>
#include <stdexcept>

#include "goby/middleware/marshalling/interface.h"

#include "lamss/core/groups.h"
#include "lamss/core/moos_variable.pb.h"

#include "core_converters.h"

namespace lamss::core::log_convert
{
namespace
{
// args: group (default lamss::replay::moos); the replay gateway plugin posts what is on that group
// and on its subgroups, so a subgroup per app lets a replay that re-runs the app withhold it
std::vector<Entry> moos_variable(const Entry& in, const Context& ctx)
{
    if (in.scheme != MOOS_SCHEME)
        throw std::runtime_error("moos_variable converts MOOS variables, not " + in.type + " on " +
                                 in.group);

    lamss::core::MOOSVariable variable;
    variable.set_key(in.type);
    if (in.moos_double)
        variable.set_dvalue(in.moos_double_value);
    else
        variable.set_svalue(in.data);
    if (!in.group.empty())
        variable.set_source(in.group);
    if (!in.node.empty())
        variable.set_community(in.node);
    variable.set_time(std::chrono::duration<double>(in.time.time_since_epoch()).count());

    Entry out;
    out.time = in.time;
    out.scheme = goby::middleware::MarshallingScheme::PROTOBUF;
    auto group = ctx.args.find("group");
    out.group =
        group != ctx.args.end() ? group->second : std::string(lamss::core::groups::replay_moos);
    out.type = lamss::core::MOOSVariable::descriptor()->full_name();
    out.data = variable.SerializeAsString();
    out.node = in.node;
    return {out};
}
} // namespace

void register_moos_converters(Registry& registry) { registry.add("moos_variable", moos_variable); }
} // namespace lamss::core::log_convert
