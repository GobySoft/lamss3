// Copyright 2022-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef AOF_GLIDESLOPESPEED_HEADER
#define AOF_GLIDESLOPESPEED_HEADER

#include "AOF.h"
#include <math.h>
#include <string>
#include <vector>

namespace lamss
{
namespace autonomy
{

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

} // namespace autonomy
} // namespace lamss

#endif
