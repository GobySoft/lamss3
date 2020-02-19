#include <algorithm>
#include <numeric>

#include "config.pb.h"

#include "goby/middleware/marshalling/protobuf.h"

#include "goby/zeromq/application/multi_thread.h"

#include "lamss/lib_goby3_lamss_gateway/groups.h"
#include "lamss/lib_lamss_protobuf/icex_groups.h"
#include "lamss/lib_lamss_protobuf/icex_tracking_20.pb.h"
#include "lamss/lib_lamss_protobuf/lamss_status.pb.h"
#include "lamss/lib_lamss_protobuf/modem_sim.pb.h"
#include "lamss/lib_lamss_protobuf/node_status.pb.h"

using AppBase = goby::zeromq::MultiThreadApplication<lamss::protobuf::ICEXOptimizerConfig>;

using goby::glog;

namespace lamss
{
class ICEXOptimizer : public AppBase
{
  public:
    ICEXOptimizer() : AppBase(1 * boost::units::si::hertz), automatic_mode_(cfg().start_enabled())
    {
        interprocess()
            .subscribe<lamss::groups::icex_selection_request,
                       lamss::icex::protobuf::TransmitSelection>(
                [this](const lamss::icex::protobuf::TransmitSelection& selection) {
                    automatic_mode_ =
                        (selection.mode() == lamss::icex::protobuf::TRANSMIT_SELECTION_AUTOMATIC);
                    glog.is_verbose() && glog << "Automatic mode: " << std::boolalpha
                                              << automatic_mode_ << std::endl;
                    last_selection_ = selection;
                });

        interprocess()
            .subscribe<lamss::groups::lamss_status_in, LAMSS_STATUS,
                       goby::middleware::MarshallingScheme::PROTOBUF>(
                [this](const LAMSS_STATUS& status) {
                    if (status.node() == cfg().optimize_for_modem_id())
                    {
                        glog.is_debug2() && glog << "Received LAMSS_STATUS: "
                                                 << status.ShortDebugString() << std::endl;

                        if (automatic_mode_ && !request_outstanding_)
                        {
                            // make SNR_REQUEST
                            ObjFuncRequest& request = last_request_;
                            request.Clear();

                            request.set_requestor(requestor_);
                            request.set_contact(cfg().optimize_for_name());

                            for (int i = 0, n = cfg().beacon_depth_size(); i < n; ++i)
                            {
                                double range = std::numeric_limits<double>::quiet_NaN();
                                int beacon_id = i + 1;
                                if (beacon_node_reports_.count(beacon_id))
                                {
                                    const auto& beacon_nr = beacon_node_reports_[beacon_id];
				    
                                    double bx = beacon_nr.x();
                                    double by = beacon_nr.y();

                                    double cx = status.nav_x();
                                    double cy = status.nav_y();

                                    range =
                                        std::sqrt((bx - cx) * (bx - cx) + (by - cy) * (by - cy));
                                }

                                auto& shallow_receiver = *request.add_receiver();
                                shallow_receiver.set_depth(cfg().beacon_depth(i).receive_shallow());
                                shallow_receiver.set_range(range);
				shallow_receiver.set_node(beacon_node_reports_[beacon_id-1].name());
                                auto& deep_receiver = *request.add_receiver();
                                deep_receiver.set_depth(cfg().beacon_depth(i).receive_deep());
                                deep_receiver.set_range(range);
							  deep_receiver.set_node(beacon_node_reports_[beacon_id-1].name());

                                auto& transmitter = *request.add_receiver();
                                transmitter.set_depth(cfg().beacon_depth(i).transmit());
                                transmitter.set_range(range);
				transmitter.set_node(beacon_node_reports_[beacon_id-1].name());
                            }

                            pending_request_ = true;
                            next_request_time_ = goby::time::SystemClock::now() + request_delay_;
                        }
                    }
                });

        interprocess().subscribe<lamss::groups::objfunc_response, ObjFuncResponse>(
            [this](const ObjFuncResponse& response) {
                if (response.requestor() == requestor_)
                {
                    glog.is_debug1() && glog << "ObjFuncResponse: " << response.ShortDebugString()
                                             << std::endl;

                    request_outstanding_ = false;
                    if (response.receiver_size() != last_request_.receiver_size())
                    {
                        glog.is_warn() && glog << "Response missing receivers, ignoring"
                                               << std::endl;
                        return;
                    }

                    // make decision on receive layer based on best SNR for three receivers
                    std::vector<double> snr_shallow;
                    std::vector<double> snr_deep;

                    std::map<int, double> snr_tx;

                    for (int i = 0, n = response.receiver_size(); i < n; ++i)
                    {
                        const auto& receiver = response.receiver(i);
                        if (i % 3 == 0)
                            snr_shallow.push_back(receiver.metric_db());
                        else if (i % 3 == 1)
                            snr_deep.push_back(receiver.metric_db());
                        else
                            snr_tx.insert(std::make_pair(i / 3, receiver.metric_db()));
                    }

                    // sort descending
                    std::sort(snr_shallow.rbegin(), snr_shallow.rend());
                    std::sort(snr_deep.rbegin(), snr_deep.rend());

                    glog.is_debug2() && glog << "SNR shallow: " << to_string(snr_shallow)
                                             << std::endl;
                    glog.is_debug2() && glog << "SNR deep: " << to_string(snr_deep) << std::endl;
                    glog.is_debug2() && glog << "SNR tx: " << to_string(snr_tx) << std::endl;

                    // only consider 3 best beacons
                    const int beacons_to_consider = 3;

                    double shallow_sum = std::accumulate(
                        snr_shallow.begin(), snr_shallow.begin() + beacons_to_consider, 0.0);
                    double deep_sum = std::accumulate(snr_deep.begin(),
                                                      snr_deep.begin() + beacons_to_consider, 0.0);

                    glog.is_debug2() && glog << "Shallow sum: " << shallow_sum << std::endl;
                    glog.is_debug2() && glog << "Deep sum: " << deep_sum << std::endl;

                    // find max snr in transmitter map
                    using pair_type = std::pair<int, double>;
                    auto max_tx = std::max_element(std::begin(snr_tx), std::end(snr_tx),
                                                   [](const pair_type& p1, const pair_type& p2) {
                                                       return p1.second < p2.second;
                                                   });

                    lamss::icex::protobuf::TransmitSelection selection;
                    selection.set_mode(lamss::icex::protobuf::TRANSMIT_SELECTION_AUTOMATIC);
                    selection.set_beacon(static_cast<lamss::icex::protobuf::TransmitBeacon>(
                        max_tx->first + 1)); // add one to skip hydrohole index
                    selection.set_rx_layer(shallow_sum > deep_sum
                                               ? lamss::icex::protobuf::RECEIVE_SHALLOW
                                               : lamss::icex::protobuf::RECEIVE_DEEP);

                    if (selection.SerializeAsString() != last_selection_.SerializeAsString())
                    {
                        interprocess().publish<lamss::groups::icex_selection_request>(selection);
                        last_selection_ = selection;
                    }
                    else
                    {
                        glog.is_debug2() &&
                            glog << "Same selection as last message, not sending command"
                                 << std::endl;
                    }
                }
            });

        interprocess()
            .subscribe<lamss::groups::node_report, lamss::protobuf::LegacyNodeReport,
                       goby::middleware::MarshallingScheme::PROTOBUF>(
                [this](const lamss::protobuf::LegacyNodeReport& nr) {
                    for (int i = 1; i < max_beacon_count; ++i)
                    {
                        if (nr.name() == std::string("h") + std::to_string(i))
                        {
                            beacon_node_reports_[i] = nr;
                            return;
                        }
                    }
                });
    }

    void loop()
    {
        auto now = goby::time::SystemClock::now();

        if (pending_request_ && now > next_request_time_)
        {
            glog.is_debug1() && glog << "ObjFuncRequest: " << last_request_.ShortDebugString()
                                     << std::endl;

            interprocess().publish<lamss::groups::objfunc_request>(last_request_);
            pending_request_ = false;
            request_outstanding_ = true;
            last_request_time_ = goby::time::SystemClock::now();
        }

        if (request_outstanding_ && now > last_request_time_ + request_timeout_)
        {
            glog.is_warn() && glog << "Timeout on SNR request" << std::endl;
            request_outstanding_ = false;
        }
    }

  private:
    std::string to_string(std::vector<double> s)
    {
        std::stringstream ss;
        for (auto d : s) ss << d << ",";
        return ss.str();
    }
    std::string to_string(std::map<int, double> m)
    {
        std::stringstream ss;
        for (auto p : m) ss << p.first << "->" << p.second << ",";
        return ss.str();
    }

  private:
    bool automatic_mode_;

    bool pending_request_{false};
    goby::time::SystemClock::time_point next_request_time_{std::chrono::seconds(0)};

    bool request_outstanding_{false};
    goby::time::SystemClock::time_point last_request_time_{std::chrono::seconds(0)};
    goby::time::SystemClock::duration request_timeout_{
        goby::time::convert_duration<goby::time::SystemClock::duration>(
            cfg().request_timeout_with_units())};
    goby::time::SystemClock::duration request_delay_{
        goby::time::convert_duration<goby::time::SystemClock::duration>(
            cfg().request_delay_with_units())};
    
    std::map<int, lamss::protobuf::LegacyNodeReport> beacon_node_reports_;
    static constexpr int max_beacon_count{5};
    const std::string requestor_{"icex_optimizer"};
    ObjFuncRequest last_request_;

    lamss::icex::protobuf::TransmitSelection last_selection_;

}; // namespace lamss
} // namespace lamss

int main(int argc, char* argv[]) { return goby::run<lamss::ICEXOptimizer>(argc, argv); }
