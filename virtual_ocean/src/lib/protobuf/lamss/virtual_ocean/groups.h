// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef LAMSS_VIRTUAL_OCEAN_GROUPS_H
#define LAMSS_VIRTUAL_OCEAN_GROUPS_H

#include "goby/middleware/group.h"

namespace lamss
{
namespace virtual_ocean
{
namespace groups
{
constexpr goby::middleware::Group transmission_grp_vel{"lamss::moos::TRANSMISSION_GRP_VEL"};
constexpr goby::middleware::Group objfunc_request{"lamss::objfunc_request"};
constexpr goby::middleware::Group objfunc_response{"lamss::objfunc_response"};
} // namespace groups
} // namespace virtual_ocean
} // namespace lamss

#endif
