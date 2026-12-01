// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_SONAR_DURIP_UTIL_H
#define LAMSS_SONAR_DURIP_UTIL_H

#include <algorithm>
#include <cmath>
#include <deque>

namespace lamss
{
namespace sonar
{
namespace durip
{

inline constexpr double pi = 3.14159265358979323846;

// takes median of container
template <typename T, class Container> T median(Container c)
{
    typedef typename Container::iterator iterator;

    iterator begin = c.begin();
    iterator end = c.end();

    std::size_t size = c.size();
    std::size_t middle_index = size / 2;
    iterator target = begin + middle_index;
    std::nth_element(begin, target, end);

    if (size % 2 != 0) // odd
    {
        return *target;
    }
    else // even
    {
        T a = *target;
        iterator targetNeighbor = target - 1;
        std::nth_element(begin, targetNeighbor, end);
        return (a + *targetNeighbor) / 2.0;
    }
}

// takes median of a container of radian angles
template <typename T, class Container> T median_angle(Container c)
{
    T& first = *c.begin();

    typedef typename Container::iterator iterator;
    for (iterator it = c.begin(), n = c.end(); it != n; ++it)
    {
        T& current = *it;

        // sign to bring *current* closer to *first*
        int sign = (first > current) ? 1 : -1;

        if (std::abs(current - first) > pi)
            current += sign * 2 * pi;
    }

    return median<T>(c);
}

// wraps to [0, 2pi)
template <typename T> T wrap_angle_0_2pi(T angle)
{
    while (angle < 0) angle += 2 * pi;
    while (angle >= 2 * pi) angle -= 2 * pi;
    return angle;
}

// wraps to [-pi, pi)
template <typename T> T wrap_angle_npi_pi(T angle)
{
    while (angle < -pi) angle += 2 * pi;
    while (angle >= pi) angle -= 2 * pi;
    return angle;
}

// computes average heading and pitch from both sensors, and
// offset of array center from vehicle
// all angles in radians!
void compute_average_nas_values(const std::deque<double>& hdg_fore_history,
                                const std::deque<double>& hdg_aft_history,
                                const std::deque<double>& pitch_fore_history,
                                const std::deque<double>& pitch_aft_history,
                                const double& inline_array_offset, const double& vehicle_heading,
                                double* avg_heading, double* avg_pitch, double* x_offset,
                                double* y_offset);

} // namespace durip
} // namespace sonar
} // namespace lamss

#endif
