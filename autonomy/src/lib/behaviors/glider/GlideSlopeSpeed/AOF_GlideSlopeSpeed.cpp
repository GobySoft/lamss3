/*****************************************************************/
/*    NAME: Henrik Schmidt                                       */
/*    ORGN: Dept of Mechanical Eng, MIT Cambridge MA             */
/*    FILE: AOF_GlideSlopeSpeed.cpp                              */
/*    DATE: Aug 3rd, 2022                                        */
/*                                                               */
/* This file is part of IvP Helm Core Libs                       */
/*                                                               */
/* IvP Helm Core Libs is free software: you can redistribute it  */
/* and/or modify it under the terms of the Lesser GNU General    */
/* Public License as published by the Free Software Foundation,  */
/* either version 3 of the License, or (at your option) any      */
/* later version.                                                */
/*                                                               */
/* IvP Helm Core Libs is distributed in the hope that it will    */
/* be useful but WITHOUT ANY WARRANTY; without even the implied  */
/* warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR       */
/* PURPOSE. See the Lesser GNU General Public License for more   */
/* details.                                                      */
/*                                                               */
/* You should have received a copy of the Lesser GNU General     */
/* Public License along with MOOS-IvP.  If not, see              */
/* <http://www.gnu.org/licenses/>.                               */
/*****************************************************************/

#include "AOF_GlideSlopeSpeed.h"
#include <lamss/lib_henrik_util/str_num.h>

using namespace std;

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
