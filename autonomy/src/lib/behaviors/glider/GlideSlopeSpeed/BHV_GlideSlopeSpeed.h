// Copyright 2022-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef BHV_GLIDESLOPESPEED_HEADER
#define BHV_GLIDESLOPESPEED_HEADER

#include "IvPBehavior.h"
#include <string>

namespace lamss
{
namespace autonomy
{

class BHV_GlideSlopeSpeed : public IvPBehavior
{
  public:
    BHV_GlideSlopeSpeed(IvPDomain);
    ~BHV_GlideSlopeSpeed(){};

    IvPFunction* onRunState();
    bool setParam(std::string, std::string);

  protected:
    double upper, lower, alt_min, current_alt;

    bool upper_set, lower_set, alt_set, glideslope_set;

    // AOF variables passed as strings
    std::string glideslopes;
    std::string glidespeeds;
    std::string utilities;
    std::string sigma_speed;
    std::string sigma_slope;
    std::string current_direc;
};

} // namespace autonomy
} // namespace lamss

#endif
