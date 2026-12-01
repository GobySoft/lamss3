// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests lib_durip's non-acoustic sensor (NAS) helpers, which need no DM7820 board: angle wrapping,
// the median of angles that straddle north, and the averaging of the array's fore and aft
// compasses that iDurip publishes as the array's heading and pitch. All angles are radians.

#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>

#include "lamss/sonar/durip/util.h"

using namespace lamss::sonar::durip;

namespace
{
int failures = 0;

constexpr double deg = pi / 180;

void check_near(double actual, double expected, const char* what, double tolerance = 1e-9)
{
    if (std::abs(actual - expected) > tolerance)
    {
        std::cerr << "FAIL: " << what << ": " << actual << " != " << expected << std::endl;
        ++failures;
    }
}

void test_wrap()
{
    check_near(wrap_angle_0_2pi(-pi / 2), 3 * pi / 2, "wrap_angle_0_2pi(-pi/2)");
    check_near(wrap_angle_0_2pi(2 * pi), 0, "wrap_angle_0_2pi(2pi) is in [0, 2pi)");
    check_near(wrap_angle_0_2pi(5 * pi), pi, "wrap_angle_0_2pi(5pi)");
    check_near(wrap_angle_npi_pi(pi), -pi, "wrap_angle_npi_pi(pi) is in [-pi, pi)");
    check_near(wrap_angle_npi_pi(-3 * pi / 2), pi / 2, "wrap_angle_npi_pi(-3pi/2)");
}

void test_median_angle()
{
    // 359, 1 and 3 degrees: the median is 1 degree, not 3 as a plain median of [0, 360) would give
    std::deque<double> hdg{359 * deg, 1 * deg, 3 * deg};
    check_near(wrap_angle_0_2pi(median_angle<double>(hdg)), 1 * deg, "median across north");

    std::deque<double> even{10 * deg, 20 * deg, 30 * deg, 40 * deg};
    check_near(median_angle<double>(even), 25 * deg, "median of an even count");
}

void test_average_heading_and_pitch()
{
    // fore compass 350, aft 10 degrees: the array points north, not south
    double heading, pitch, x_offset, y_offset;
    compute_average_nas_values({350 * deg}, {10 * deg}, {2 * deg}, {4 * deg}, -38.5, 0, &heading,
                               &pitch, &x_offset, &y_offset);
    check_near(wrap_angle_npi_pi(heading), 0, "average heading across north");
    check_near(pitch, 3 * deg, "average pitch");

    compute_average_nas_values({80 * deg, 90 * deg, 100 * deg}, {85 * deg, 95 * deg, 90 * deg},
                               {0, 0, 0}, {0, 0, 0}, -38.5, 90 * deg, &heading, &pitch, &x_offset,
                               &y_offset);
    check_near(heading, 90 * deg, "average of the medians");
}

} // namespace

int main()
{
    test_wrap();
    test_median_angle();
    test_average_heading_and_pitch();
    if (failures)
        std::cerr << failures << " check(s) failed" << std::endl;
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
