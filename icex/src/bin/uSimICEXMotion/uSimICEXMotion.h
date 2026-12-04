// Copyright 2019-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef uSimICEXMotion20190927H
#define uSimICEXMotion20190927H

#include "goby/moos/goby_moos_app.h"

#include "uSimICEXMotion_config.pb.h"

using lamss::icex::SimICEXMotionConfig;

class SimICEXMotion : public goby::moos::GobyMOOSApp
{
  public:
    static SimICEXMotion* get_instance();
    static void delete_instance();

  private:
    SimICEXMotion(SimICEXMotionConfig& cfg);
    ~SimICEXMotion();

    void loop();

    void write_camp_line();

    std::pair<boost::units::quantity<boost::units::si::length>,
              boost::units::quantity<boost::units::si::length>>
    rotate(std::pair<boost::units::quantity<boost::units::si::length>,
                     boost::units::quantity<boost::units::si::length>>
               xy,
           boost::units::quantity<boost::units::si::plane_angle> th);

  private:
    SimICEXMotionConfig& cfg_;
    static SimICEXMotion* inst_;

    goby::moos::CMOOSGeodesy geodesy_;

    // on the MOOS XY grid
    double camp_x_, camp_y_, camp_azimuth_;
    double camp_lat_, camp_lon_;

    std::vector<double> hp_x_, hp_y_;

    double last_camp_line_t_;
    enum
    {
        CAMP_LINE_PERIOD = 10
    };
};

#endif
