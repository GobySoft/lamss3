/*****************************************************************/
/*    NAME: Henrik Schmidt                                       */
/*    ORGN: Dept of Mechanical Eng, MIT Cambridge MA             */
/*    FILE: AOF_GlideslopeSpeed.h                                */
/*    DATE: Aug. 3rd, 2022                                       */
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

#ifndef AOF_GLIDESLOPESPEED_HEADER
#define AOF_GLIDESLOPESPEED_HEADER

#include "AOF.h"
#include <math.h>
#include <string>
#include <vector>
class AOF_GlideSlopeSpeed : public AOF
{
  public:
    AOF_GlideSlopeSpeed(IvPDomain domain) : AOF(domain)
    {
        num_speeds = 0;
        num_slopes = 0;
        num_utilities = 0;
        sigma_slope = 0.1;
        sigma_speed = 0.1;
        allowed_direction = -1;
        glidespeeds.assign(2, 1.3);
        glideslopes.assign(2, 15.0);
        glideslopes[0] = -15.0;
        utilities.assign(2, 100);
    }
    ~AOF_GlideSlopeSpeed() {}

  public:
    double evalBox(const IvPBox*) const;
    bool setParam(const std::string& param, std::string dbl_str);

  private:
    unsigned int num_speeds;
    unsigned int num_slopes;
    unsigned int num_utilities;
    double sigma_slope;
    double sigma_speed;
    double speed_fac, slope_fac;
    std::vector<double> glidespeeds;
    std::vector<double> glideslopes;
    std::vector<double> utilities;
    int allowed_direction;
};

#endif
