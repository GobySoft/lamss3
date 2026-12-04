// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Checks lamss_icex_trilateration on synthetic ICEX-like geometry (four buoys about 1.5 km from the
// camp and a vehicle near it), then against every fix lamss_icex_tracker made in two ICEX20 topside
// logs when it still trilaterated in Python with scipy (icex20_fixes.txt): the C++ must reproduce
// each fix and its error to within 1 cm.

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "lamss/icex/trilateration.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

using lamss::icex::RangeCircle;

namespace
{
RangeCircle circle(double x, double y, double true_x, double true_y, double error = 0)
{
    return {x, y, std::hypot(true_x - x, true_y - y) + error};
}
} // namespace

int main()
{
    const double vx = -56, vy = 84;
    const RangeCircle h1 = circle(1405, -507, vx, vy), h2 = circle(463, 1424, vx, vy),
                      h3 = circle(-1376, 1123, vx, vy), h4 = circle(-314, -1618, vx, vy);

    // exact ranges: the fix is the vehicle, with no spread, from a start 60 m away
    auto fix = lamss::icex::trilaterate({h1, h2, h3, h4}, vx + 40, vy - 45, 50);
    CHECK(fix);
    CHECK(std::hypot(fix->x - vx, fix->y - vy) < 1e-3);
    CHECK(fix->stdev < 1e-3);

    // one range 6 m long: the fix moves less than that and the stdev is the largest miss
    fix = lamss::icex::trilaterate({h1, h2, circle(-1376, 1123, vx, vy, 6)}, vx, vy, 50);
    CHECK(fix);
    CHECK(std::hypot(fix->x - vx, fix->y - vy) < 6);
    CHECK(fix->stdev > 0.5 && fix->stdev < 6);

    // two circles cross twice: the fix is the crossing nearer the start, with the fixed stdev
    fix = lamss::icex::trilaterate({h1, h2}, vx + 20, vy + 20, 50);
    CHECK(fix);
    CHECK(std::hypot(fix->x - vx, fix->y - vy) < 1e-3);
    CHECK(fix->stdev == 50);

    // one circle, or no start, gives no fix
    CHECK(!lamss::icex::trilaterate({h1}, vx, vy, 50));
    CHECK(!lamss::icex::trilaterate({h1, h2, h3}, std::nan(""), vy, 50));

    // a circular error: equal axes of 2 sqrt(5.99 var)
    auto ellipse = lamss::icex::error_ellipse(25, 25, 0);
    CHECK(std::abs(ellipse.major_axis - 2 * std::sqrt(5.99 * 25)) < 1e-9);
    CHECK(std::abs(ellipse.minor_axis - ellipse.major_axis) < 1e-9);

    // correlated x and y: the major axis lies along x = y
    ellipse = lamss::icex::error_ellipse(25, 25, 15);
    CHECK(std::abs(ellipse.rotation - M_PI / 4) < 1e-9);
    CHECK(std::abs(ellipse.major_axis - 2 * std::sqrt(5.99 * 40)) < 1e-9);
    CHECK(std::abs(ellipse.minor_axis - 2 * std::sqrt(5.99 * 10)) < 1e-9);

    std::ifstream fixes(LAMSS_ICEX20_FIXES);
    CHECK(fixes.is_open());
    int count = 0;
    for (std::string line; std::getline(fixes, line);)
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream in(line);
        int n;
        double start_x, start_y, fix_x, fix_y, stdev;
        in >> n >> start_x >> start_y >> fix_x >> fix_y >> stdev;
        std::vector<RangeCircle> circles(n);
        for (auto& c : circles) in >> c.x >> c.y >> c.range;
        CHECK(in);

        // the tracker's two_modem_stdev and min_lbl_stdev in ICEX20
        auto logged = lamss::icex::trilaterate(circles, start_x, start_y, 50);
        CHECK(logged);
        CHECK(std::hypot(logged->x - fix_x, logged->y - fix_y) < 0.01);
        CHECK(std::abs(std::max(logged->stdev, 5.0) - stdev) < 0.01);
        ++count;
    }
    CHECK(count == 90);

    std::cout << "trilateration: all checks passed, " << count << " ICEX20 fixes reproduced"
              << std::endl;
    return 0;
}
