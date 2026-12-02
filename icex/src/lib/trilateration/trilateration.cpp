// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <cmath>

#include "lamss/icex/trilateration.h"

namespace
{
struct Normal
{
    double jtj_xx{0}, jtj_xy{0}, jtj_yy{0}, jtr_x{0}, jtr_y{0}, cost{0};
};

// residual r_i = |p - c_i| - range_i
Normal normal_equations(const std::vector<lamss::icex::RangeCircle>& circles, double x, double y)
{
    Normal n;
    for (const auto& c : circles)
    {
        double dx = x - c.x, dy = y - c.y;
        double d = std::max(std::hypot(dx, dy), 1e-9);
        double r = d - c.range;
        double jx = dx / d, jy = dy / d;
        n.jtj_xx += jx * jx;
        n.jtj_xy += jx * jy;
        n.jtj_yy += jy * jy;
        n.jtr_x += jx * r;
        n.jtr_y += jy * r;
        n.cost += r * r;
    }
    return n;
}

double cost(const std::vector<lamss::icex::RangeCircle>& circles, double x, double y)
{
    double sum = 0;
    for (const auto& c : circles)
    {
        double r = std::hypot(x - c.x, y - c.y) - c.range;
        sum += r * r;
    }
    return sum;
}
} // namespace

std::optional<lamss::icex::Fix> lamss::icex::trilaterate(const std::vector<RangeCircle>& circles,
                                                         double start_x, double start_y,
                                                         double two_circle_stdev)
{
    if (circles.size() < 2 || !std::isfinite(start_x) || !std::isfinite(start_y))
        return std::nullopt;

    // Levenberg-Marquardt, to scipy.optimize.least_squares' default tolerances
    double x = start_x, y = start_y, lambda = 1e-3;
    for (int iteration = 0; iteration < 200; ++iteration)
    {
        Normal n = normal_equations(circles, x, y);
        if (std::max(std::abs(n.jtr_x), std::abs(n.jtr_y)) < 1e-8)
            break;

        bool improved = false;
        while (lambda < 1e12)
        {
            double a = n.jtj_xx * (1 + lambda), b = n.jtj_xy, c = n.jtj_yy * (1 + lambda);
            double det = a * c - b * b;
            if (det > 0)
            {
                double step_x = -(c * n.jtr_x - b * n.jtr_y) / det;
                double step_y = -(a * n.jtr_y - b * n.jtr_x) / det;
                double next = cost(circles, x + step_x, y + step_y);
                if (next < n.cost)
                {
                    x += step_x;
                    y += step_y;
                    lambda = std::max(lambda / 10, 1e-12);
                    improved = (n.cost - next) > 1e-8 * n.cost &&
                               std::hypot(step_x, step_y) > 1e-8 * (1e-8 + std::hypot(x, y));
                    break;
                }
            }
            lambda *= 10;
        }
        if (!improved)
            break;
    }

    if (!std::isfinite(x) || !std::isfinite(y))
        return std::nullopt;

    double stdev = two_circle_stdev;
    if (circles.size() > 2)
    {
        stdev = 0;
        for (const auto& c : circles)
            stdev = std::max(stdev, std::abs(std::hypot(x - c.x, y - c.y) - c.range));
    }
    return Fix{x, y, stdev};
}

lamss::icex::Ellipse lamss::icex::error_ellipse(double var_x, double var_y, double cov_xy,
                                                double chi_square)
{
    double mean = (var_x + var_y) / 2;
    double spread = std::hypot((var_x - var_y) / 2, cov_xy);
    double major_variance = mean + spread, minor_variance = std::max(mean - spread, 0.0);
    return Ellipse{2 * std::sqrt(chi_square * major_variance),
                   2 * std::sqrt(chi_square * minor_variance),
                   0.5 * std::atan2(2 * cov_xy, var_x - var_y)};
}
