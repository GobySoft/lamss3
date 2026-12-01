// Copyright 2021-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef COORDINATE_TRANSFORMATION_LAMSS_H
#define COORDINATE_TRANSFORMATION_LAMSS_H

#include <cmath>

namespace lamss
{
namespace core
{

inline void Body2NED(double& ned_xdot, double& ned_ydot, double& ned_ddot, double body_u,
                     double body_v, double body_w, double roll, double pitch, double heading)
{
    // coverting from body to NED frame (i.e. u,v,w to xdot,ydot,zdot)
    ned_ydot =
        body_u * cos(heading * M_PI / 180) * cos(pitch * M_PI / 180) +
        body_v * (cos(heading * M_PI / 180) * sin(pitch * M_PI / 180) * sin(roll * M_PI / 180) -
                  sin(heading * M_PI / 180) * cos(roll * M_PI / 180)) +
        body_w * (sin(heading * M_PI / 180) * sin(roll * M_PI / 180) +
                  cos(heading * M_PI / 180) * cos(roll * M_PI / 180) * sin(pitch * M_PI / 180));

    ned_xdot =
        body_u * sin(heading * M_PI / 180) * cos(pitch * M_PI / 180) +
        body_v * (cos(heading * M_PI / 180) * cos(roll * M_PI / 180) +
                  sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180)) +
        body_w * (sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) * cos(roll * M_PI / 180) -
                  cos(heading * M_PI / 180) * sin(roll * M_PI / 180));

    ned_ddot = body_u * -1 * sin(pitch * M_PI / 180) +
               body_v * cos(pitch * M_PI / 180) * sin(roll * M_PI / 180) +
               body_w * cos(pitch * M_PI / 180) * cos(roll * M_PI / 180);
}

inline void NED2Body(double& body_u, double& body_v, double& body_w, double ned_xdot,
                     double ned_ydot, double ned_ddot, double roll, double pitch, double heading)
{
    body_u = ned_ydot * cos(pitch * M_PI / 180) * cos(heading * M_PI / 180) +
             ned_xdot * cos(pitch * M_PI / 180) * sin(heading * M_PI / 180) -
             ned_ddot * sin(pitch * M_PI / 180);

    body_v =
        ned_ydot * (sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * cos(heading * M_PI / 180) -
                    cos(roll * M_PI / 180) * sin(heading * M_PI / 180)) +
        ned_xdot * (sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) +
                    cos(roll * M_PI / 180) * cos(heading * M_PI / 180)) +
        ned_ddot * sin(roll * M_PI / 180) * cos(pitch * M_PI / 180);

    body_w =
        ned_ydot * (cos(roll * M_PI / 180) * sin(pitch * M_PI / 180) * cos(heading * M_PI / 180) +
                    sin(roll * M_PI / 180) * sin(heading * M_PI / 180)) +
        ned_xdot * (cos(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) -
                    sin(roll * M_PI / 180) * cos(heading * M_PI / 180)) +
        ned_ddot * cos(roll * M_PI / 180) * cos(pitch * M_PI / 180);
}

} // namespace core
} // namespace lamss

#endif
