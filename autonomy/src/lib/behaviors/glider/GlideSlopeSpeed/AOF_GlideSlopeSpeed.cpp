// Copyright 2022-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "AOF_GlideSlopeSpeed.h"
#include "lamss/core/henrik_util/str_num.h"

using namespace std;
using lamss::core::str2dbl_vec;

namespace lamss
{
namespace autonomy
{

//----------------------------------------------------------------
// Procedure: setParam

bool AOF_GlideSlopeSpeed::setParam(const std::string& param, std::string dbl_str)
{
    if (param == "glideslopes")
        num_slopes = str2dbl_vec(dbl_str, glideslopes);
    else if (param == "glidespeeds")
        num_speeds = str2dbl_vec(dbl_str, glidespeeds);
    else if (param == "utilities")
        num_utilities = str2dbl_vec(dbl_str, utilities);
    else if (param == "sigma_slope")
    {
        sigma_slope = atof(dbl_str.c_str());
        slope_fac = 1.0 / sigma_slope;
    }
    else if (param == "sigma_speed")
    {
        sigma_speed = atof(dbl_str.c_str());
        speed_fac = 1.0 / sigma_speed;
    }
    else if (param == "allowed_direction")
        allowed_direction = (int)atof(dbl_str.c_str());
    else
        return (false);

    return (true);
}

//----------------------------------------------------------------
// Procedure: evalBox

double AOF_GlideSlopeSpeed::evalBox(const IvPBox* ptbox) const
{
    double speed_val = extract("speed", ptbox);
    double slope_val = extract("glideslope", ptbox);

    double val = 0;

    for (unsigned int i = 0; i < num_slopes; i++)
    {
        if (allowed_direction * glideslopes[i] > 0)
            val += utilities[i] * exp(-(speed_fac * fabs(speed_val - glidespeeds[i]) +
                                        slope_fac * fabs(slope_val - glideslopes[i])));
    }
    return (val);
}

} // namespace autonomy
} // namespace lamss
