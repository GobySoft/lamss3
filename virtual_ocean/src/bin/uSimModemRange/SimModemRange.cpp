// copyright 2017 H. Schmidt henrik@mit.edu
//
// this file is part of lamss-shared-shared, a collection of MOOS
// processes for underwater acoustic simulation
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This software is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this software.  If not, see <http://www.gnu.org/licenses/>.

#include "SimModemRange.h"
#include <cstring>
#include <sstream>

#include "lamss/lib_lamss_protobuf/modem_sim.pb.h"

#include "goby/version.h"
#if GOBY_VERSION_MAJOR >= 2
#include "goby/moos/moos_string.h"
using goby::moos::val_from_string;
#else
#include "goby/util/string.h"
using goby::util::val_from_string;
#endif

//#include "goby/util/time.h"

using namespace std;

using namespace goby::util::logger;
using namespace goby::util::logger_lock;
namespace gpb = goby::moos::protobuf;
//using goby::common::goby_time;
using goby::glog;

const double pi = 3.14159;

boost::shared_ptr<SimModemRangeConfig> master_config;
SimModemRange* SimModemRange::inst_ = 0;
void* SimModemRange::driver_library_handle_ = 0;

int main(int argc, char* argv[]) { return goby::moos::run<SimModemRange>(argc, argv); }

SimModemRange* SimModemRange::get_instance()
{
    if (!inst_)
    {
        master_config.reset(new SimModemRangeConfig);
        inst_ = new SimModemRange(*master_config);
    }
    return inst_;
}

SimModemRange::SimModemRange(SimModemRangeConfig& cfg)
    : goby::moos::GobyMOOSApp(&cfg), cfg_(cfg), transmit_count(0)
{
    set_ignore_stale(false);

    // set up subscriptions before starting separate thread

    subscribe("IMPULSE_RESPONSE", &SimModemRange::handle_impulse_response, this);

    //
    glog.is(VERBOSE) && glog << cfg_.DebugString() << std::endl;
    //
    // Initialize
    //

    //  Create all modem transmissions
    //
    for (int i = 0; i < cfg_.mobile_nodes_size(); i++)
        for (int j = 0; j < cfg_.modem_moorings_size(); j++)
            createAcousticTransmission(cfg_.mobile_nodes(i), cfg_.modem_moorings(j));

    slow_loop_period = 10;
}

void SimModemRange::handle_impulse_response(const CMOOSMsg& msg)
{
    netsim::protobuf::ImpulseResponse impulse_response;
    std::string serialized_impulse_response = msg.GetString();
    parse_for_moos(serialized_impulse_response, &impulse_response);
    for (int i = 0; i < transmission.size(); i++)
    {
        if (MOOSStrCmp(transmission[i].source, impulse_response.source()) &&
            MOOSStrCmp(transmission[i].receiver, impulse_response.receiver()))
        {
            /*
	  glog.is(DEBUG2) && glog << "Updating impulse response, source: "
				  << impulse_response.source()
				  << ", receiver: "
				  << impulse_response.receiver()
				  << ", i: "
				  << i
				  << " rays: "
				  << impulse_response.raytrace_size()
				  << endl;
	  */
            int num_elem = impulse_response.number_array_elements();
            if (impulse_response.raytrace_size() > 0)
            {
                if (num_elem != impulse_response.raytrace(0).element_size())
                {
                    glog << "number_array_elements: " << num_elem << ", raytrace(0).element_size: "
                         << impulse_response.raytrace(0).element_size() << endl;
                    throw(std::runtime_error("number_array_elements inconsistency in "
                                             "netsim::protobuf::ImpulseResponse"));
                }

                transmission[i].timestamp = impulse_response.request_time();
                double range = transmission[i].impulse_response.range();
                double delay, delay_std;
                if (travel_time(transmission[i].impulse_response, delay, delay_std))
                {
                    transmission[i].group_velocity = range / delay;
                    double stdev = range / (delay - delay_std) - transmission[i].group_velocity;
                    transmission[i].group_velocity_std =
                        sqrt(pow(stdev, 2) + pow(cfg_.sound_speed_std(), 2));
                }
                else
                {
                    transmission[i].group_velocity = cfg_.default_group_speed();
                    transmission[i].group_velocity_std = cfg_.sound_speed_std();
                }

                glog.is(DEBUG2) &&
                    glog << "received impulse response, source: " << transmission[i].source
                         << ", receiver: " << transmission[i].receiver << ", range = " << range
                         << ", group velocity: " << transmission[i].group_velocity << endl;

                TransmitGroupVelocity msg;
                msg.set_timestamp(goby::time::SystemClock::now<goby::time::SITime>() /
                                  boost::units::si::seconds);
                msg.set_source(transmission[i].source);
                msg.set_receiver(transmission[i].receiver);
                msg.set_range(range);
                msg.set_delay(delay);
                msg.set_group_velocity(transmission[i].group_velocity);
                msg.set_group_velocity_std(transmission[i].group_velocity_std);
                std::string serialized;
                serialize_for_moos(&serialized, msg);
                publish("TRANSMISSION_GRP_VEL", serialized);
            }
            transmission[i].impulse_response = impulse_response;
            transmission[i].ready_impulse_response = true;
        }
    }
}

bool SimModemRange::travel_time(netsim::protobuf::ImpulseResponse impulse_response,
                                double& mean_delay, double& std_delay)
{
    // returns delay for strongest direct ray
    double max_power = 0;
    int max_indx = -1;
    mean_delay = 0;
    std_delay = 0;
    if (impulse_response.raytrace_size() < 1)
        return (false);
    int try_bounces = 0;
    while (max_indx < 0)
    {
        double power_sum = 0;
        double delay_sum = 0;
        int count = 0;
        // first search for non-bounce arrivals
        for (int i = 0; i < impulse_response.raytrace_size(); i++)
        {
            int bounces = impulse_response.raytrace(i).surface_bounces() +
                          impulse_response.raytrace(i).bottom_bounces();
            if (bounces == try_bounces)
            {
                double power = pow(impulse_response.raytrace(i).amplitude(), 2);
                double delay = impulse_response.raytrace(i).element(0).delay();
                if (power > max_power)
                {
                    max_power = power;
                    max_indx = i;
                }
                power_sum += power;
                delay_sum += delay;
                count++;
            }
        }
        if (max_indx >= 0)
        {
            mean_delay = delay_sum / count;
            // now find standard deviation for bounce cluster
            double var_sum = 0;
            int count = 0;
            for (int i = 0; i < impulse_response.raytrace_size(); i++)
            {
                int bounces = impulse_response.raytrace(i).surface_bounces() +
                              impulse_response.raytrace(i).bottom_bounces();
                if (bounces == try_bounces)
                {
                    double power = pow(impulse_response.raytrace(i).amplitude(), 2);
                    double delay = impulse_response.raytrace(i).element(0).delay();
                    var_sum += power * pow(delay - mean_delay, 2);
                }
                count++;
            }
            std_delay = sqrt(var_sum / (count * power_sum));
        }
        try_bounces++;
    }
    glog.is(DEBUG2) && glog << "range: " << impulse_response.range() << ", travel_time: max_indx "
                            << max_indx << ", bounces " << try_bounces - 1 << ", mean_delay "
                            << mean_delay << ", std_delay " << std_delay << endl;
    return (true);
}

void SimModemRange::loop()
{
    double curr_time = MOOSTime();

    // request new impulse response, one every Apptick
    if (transmit_count >= transmission.size())
        transmit_count = 0;
    request_impulse_response(transmit_count);
    transmit_count++;

    // process some events at a slower rate
    //const int slow_loop_period = 10;

    if (curr_time > last_slow_loop_t_ + slow_loop_period)
        slow_loop(curr_time);
}

void SimModemRange::slow_loop(double curr_time)
{
    // Here we should add slow loop actions.

    last_slow_loop_t_ = curr_time;
}

bool SimModemRange::createAcousticTransmission(std::string source, std::string receiver)
{
    for (int i = 0; i < transmission.size(); i++)
    {
        if (MOOSStrCmp(transmission[i].source, source) &&
            MOOSStrCmp(transmission[i].receiver, receiver))
        {
            transmission[i].new_estimate = false;
            transmission[i].ready_impulse_response = false;

            return (true);
        }
    }
    // make new contact
    CAcousticTransmission new_transmission;
    new_transmission.source = source;
    new_transmission.receiver = receiver;
    new_transmission.new_estimate = false;
    new_transmission.ready_impulse_response = false;
    transmission.push_back(new_transmission);
    glog.is(DEBUG1) && glog << "Transmission" << " created " << endl;
    glog.is(DEBUG1) && glog << "source: " << source << endl;
    glog.is(DEBUG1) && glog << "receiver: " << receiver << endl;
    return (true);
}

void SimModemRange::request_impulse_response(int i)
{
    // request Impulse Funtion
    netsim::protobuf::ImpulseRequest impulse_request;
    std::string serialized_impulse_request;
    impulse_request.set_source(transmission[i].source);
    impulse_request.set_receiver(transmission[i].receiver);
    impulse_request.set_request_time(MOOSTime());
    serialize_for_moos(&serialized_impulse_request, impulse_request);
    publish("IMPULSE_REQUEST", serialized_impulse_request);
    transmission[i].ready_impulse_response = false;
    /*
  glog.is(DEBUG1) && glog
    << "requesting impulse response, source: "
    << transmission[i].source
    << ", receiver: "
    << transmission[i].receiver
    << endl;
  */
}
