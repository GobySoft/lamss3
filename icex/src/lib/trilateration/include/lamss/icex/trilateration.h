// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_TRILATERATION_H
#define LAMSS_ICEX_TRILATERATION_H

#include <optional>
#include <vector>

namespace lamss
{
namespace icex
{
struct RangeCircle
{
    double x;
    double y;
    double range;
};

struct Fix
{
    double x;
    double y;
    double stdev;
};

// The least-squares position nearest `start_x`, `start_y` (a local fit, as with two circles there
// are two). Its stdev is the largest distance from it to any circle, or `two_circle_stdev` when
// there are only two. Needs at least two circles.
std::optional<Fix> trilaterate(const std::vector<RangeCircle>& circles, double start_x,
                               double start_y, double two_circle_stdev);

struct Ellipse
{
    double major_axis;
    double minor_axis;
    // of the major axis from the x axis, radians
    double rotation;
};

// The confidence ellipse of a 2-D Gaussian; 5.99 is the 95 % chi-square for two degrees of freedom
Ellipse error_ellipse(double var_x, double var_y, double cov_xy, double chi_square = 5.99);

} // namespace icex
} // namespace lamss

#endif
