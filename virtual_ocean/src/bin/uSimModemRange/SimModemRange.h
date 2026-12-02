// Copyright 2017-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SIMMODEMRANGE_HEADER
#define SIMMODEMRANGE_HEADER

#include "MBUtils.h"
#include "MOOS/libMOOS/MOOSLib.h"
#include "MOOS/libMOOS/Utils/MOOSUtils.h"
#include "SimModemRange_config.pb.h"
#include "goby/moos/goby_moos_app.h"
#include "goby/moos/moos_protobuf_helpers.h"
#include "lamss/lib_newmat10D/newmatap.h"
#include "netsim/acousticstoolbox/iBellhop_messages.pb.h"
#include "netsim/messages/netsim.pb.h"
#include <math.h>
#include <string>
#include <vector>

class CAcousticTransmission
{
  public:
    std::string source;
    std::string receiver;
    bool new_estimate;
    bool ready_impulse_response;
    double timestamp;
    netsim::protobuf::ImpulseResponse impulse_response;
    double group_velocity;
    double group_velocity_std;
};

class SimModemRange : public goby::moos::GobyMOOSApp
{
  public:
    static void* driver_library_handle_;
    static SimModemRange* get_instance();

  private:
    SimModemRange(SimModemRangeConfig& cfg);
    ~SimModemRange() {}

    // synchronous event
    void loop();
    void slow_loop(double curr_time);
    double slow_loop_period;

    // mail handlers

    void handle_impulse_response(const CMOOSMsg& msg);

    SimModemRangeConfig& cfg_;
    double last_slow_loop_t_;

    static SimModemRange* inst_;

  protected:
    bool createAcousticTransmission(std::string source, std::string receiver);

    void request_impulse_response(int i);
    bool travel_time(netsim::protobuf::ImpulseResponse impulse_response, double& mean_delay,
                     double& std_delay);
    int transmit_count;
    std::vector<CAcousticTransmission> transmission;
};

#endif
