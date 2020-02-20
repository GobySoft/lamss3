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
    ICEXOptimizer()
        : AppBase(1 * boost::units::si::hertz), last_selection_(cfg().initial_selection())
    {
        handle_selection(cfg().initial_selection());

        for (int i = 1; i < max_beacon_count; ++i)
            beacon_id_to_name_.left.insert(std::make_pair(i, std::string("h") + std::to_string(i)));

        interprocess()
            .subscribe<lamss::groups::icex_selection_request,
                       lamss::icex::protobuf::TransmitSelection>(
                [this](const lamss::icex::protobuf::TransmitSelection& selection) {
                    handle_selection(selection);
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
                                std::string beacon_name = "h" + std::to_string(beacon_id);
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
                                else
                                {
                                    continue;
                                }

                                auto& shallow_receiver = *request.add_receiver();
                                shallow_receiver.set_depth(cfg().beacon_depth(i).receive_shallow());
                                shallow_receiver.set_range(range);
                                shallow_receiver.set_node(beacon_name);
                                auto& deep_receiver = *request.add_receiver();
                                deep_receiver.set_depth(cfg().beacon_depth(i).receive_deep());
                                deep_receiver.set_range(range);
                                deep_receiver.set_node(beacon_name);

                                auto& transmitter = *request.add_receiver();
                                transmitter.set_depth(cfg().beacon_depth(i).transmit());
                                transmitter.set_range(range);
                                transmitter.set_node(beacon_name);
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

                    // make decision on receive layer based on best metric for three receivers
                    std::map<lamss::icex::protobuf::OptimizeMetric, std::vector<double>>
                        perf_shallow_all;
                    std::map<lamss::icex::protobuf::OptimizeMetric, std::vector<double>>
                        perf_deep_all;

                    std::map<lamss::icex::protobuf::OptimizeMetric, std::map<int, double>>
                        perf_tx_all;

                    int current_id = 0;

                    for (int i = 0, n = response.receiver_size(); i < n; ++i)
                    {
                        const auto& receiver = response.receiver(i);
                        auto it = beacon_id_to_name_.right.find(receiver.node());
                        if (it == beacon_id_to_name_.right.end())
                        {
                            glog.is_warn() && glog << "Message invalid due to invalid node: "
                                                   << receiver.node() << std::endl;
                            return;
                        }
                        int beacon_id = it->second;

                        if (i % 3 == 0)
                        {
                            current_id = beacon_id;
                            perf_shallow_all[lamss::icex::protobuf::OPTIMIZE_MAE].push_back(
                                receiver.metric_db());
                            perf_shallow_all[lamss::icex::protobuf::OPTIMIZE_MPP].push_back(
                                receiver.mpp());
                            perf_shallow_all[lamss::icex::protobuf::OPTIMIZE_SNR].push_back(
                                receiver.snr());
                        }
                        else if (i % 3 == 1)
                        {
                            if (beacon_id != current_id)
                            {
                                glog.is_warn() &&
                                    glog << "Message invalid: Expected id: " << current_id
                                         << ", got: " << beacon_id << std::endl;
                                return;
                            }

                            perf_deep_all[lamss::icex::protobuf::OPTIMIZE_MAE].push_back(
                                receiver.metric_db());
                            perf_deep_all[lamss::icex::protobuf::OPTIMIZE_MPP].push_back(
                                receiver.mpp());
                            perf_deep_all[lamss::icex::protobuf::OPTIMIZE_SNR].push_back(
                                receiver.snr());
                        }
                        else
                        {
                            if (beacon_id != current_id)
                            {
                                glog.is_warn() &&
                                    glog << "Message invalid: Expected id: " << current_id
                                         << ", got: " << beacon_id << std::endl;
                                return;
                            }

                            perf_tx_all[lamss::icex::protobuf::OPTIMIZE_MAE].insert(
                                std::make_pair(beacon_id, receiver.metric_db()));
                            perf_tx_all[lamss::icex::protobuf::OPTIMIZE_MPP].insert(
                                std::make_pair(beacon_id, receiver.mpp()));
                            perf_tx_all[lamss::icex::protobuf::OPTIMIZE_SNR].insert(
                                std::make_pair(beacon_id, receiver.snr()));
                        }
                    }

                    for (auto metric : std::vector<lamss::icex::protobuf::OptimizeMetric>(
                             {lamss::icex::protobuf::OPTIMIZE_MAE,
                              lamss::icex::protobuf::OPTIMIZE_MPP,
                              lamss::icex::protobuf::OPTIMIZE_SNR}))
                    {
                        std::string metric_str = lamss::icex::protobuf::OptimizeMetric_Name(metric);
                        auto& perf_shallow = perf_shallow_all[metric];
                        auto& perf_deep = perf_deep_all[metric];
                        auto& perf_tx = perf_tx_all[metric];

                        // sort descending
                        std::sort(perf_shallow.rbegin(), perf_shallow.rend());
                        std::sort(perf_deep.rbegin(), perf_deep.rend());

                        glog.is_debug2() && glog << metric_str
                                                 << " shallow: " << to_string(perf_shallow)
                                                 << std::endl;
                        glog.is_debug2() && glog << metric_str << " deep: " << to_string(perf_deep)
                                                 << std::endl;
                        glog.is_debug2() && glog << metric_str << " tx: " << to_string(perf_tx)
                                                 << std::endl;

                        // only consider 3 best beacons
                        const int beacons_to_consider = 3;

                        double shallow_sum = std::accumulate(
                            perf_shallow.begin(), perf_shallow.begin() + beacons_to_consider, 0.0);
                        double deep_sum = std::accumulate(
                            perf_deep.begin(), perf_deep.begin() + beacons_to_consider, 0.0);

                        glog.is_debug2() && glog << metric_str << ": Shallow sum: " << shallow_sum
                                                 << std::endl;
                        glog.is_debug2() && glog << metric_str << ": Deep sum: " << deep_sum
                                                 << std::endl;

                        // find max perf in transmitter map
                        using pair_type = std::pair<int, double>;
                        auto max_tx =
                            std::max_element(std::begin(perf_tx), std::end(perf_tx),
                                             [](const pair_type& p1, const pair_type& p2) {
                                                 return p1.second < p2.second;
                                             });

                        glog.is_debug2() &&
                            glog << metric_str << ": Choose "
                                 << (shallow_sum > deep_sum ? "shallow" : "deep") << ", "
                                 << lamss::icex::protobuf::TransmitBeacon_Name(
                                        static_cast<lamss::icex::protobuf::TransmitBeacon>(
                                            max_tx->first))
                                 << std::endl;

                        if (metric == last_selection_.metric())
                        {
                            glog.is_debug2() && glog << "Metric is: " << metric_str << std::endl;

                            lamss::icex::protobuf::TransmitSelection selection;
                            selection.set_mode(lamss::icex::protobuf::TRANSMIT_SELECTION_AUTOMATIC);
                            selection.set_beacon(
                                static_cast<lamss::icex::protobuf::TransmitBeacon>(max_tx->first));
                            selection.set_rx_layer(shallow_sum > deep_sum
                                                       ? lamss::icex::protobuf::RECEIVE_SHALLOW
                                                       : lamss::icex::protobuf::RECEIVE_DEEP);
                            selection.set_metric(metric);
                            glog.is_debug2() && glog << "Automatic selection is: "
                                                     << selection.ShortDebugString() << std::endl;

                            if (selection.SerializeAsString() !=
                                last_selection_.SerializeAsString())
                            {
                                interprocess().publish<lamss::groups::icex_selection_request>(
                                    selection);
                                last_selection_ = selection;
                            }
                            else
                            {
                                glog.is_debug2() &&
                                    glog << "Same selection as last message, not sending command"
                                         << std::endl;
                            }
                        }
                    }
                }
            });

        interprocess()
            .subscribe<lamss::groups::node_report, lamss::protobuf::LegacyNodeReport,
                       goby::middleware::MarshallingScheme::PROTOBUF>(
                [this](const lamss::protobuf::LegacyNodeReport& nr) {
                    auto it = beacon_id_to_name_.right.find(nr.name());
                    if (it != beacon_id_to_name_.right.end())
                        beacon_node_reports_[it->second] = nr;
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
            glog.is_warn() && glog << "Timeout on performance request" << std::endl;
            request_outstanding_ = false;
        }
    }

  private:
    void handle_selection(const lamss::icex::protobuf::TransmitSelection& selection)
    {
        automatic_mode_ = (selection.mode() == lamss::icex::protobuf::TRANSMIT_SELECTION_AUTOMATIC);
        glog.is_verbose() && glog << "Automatic mode: " << std::boolalpha << automatic_mode_
                                  << std::endl;
        last_selection_ = selection;
    }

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
    bool automatic_mode_{false};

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

    boost::bimap<int, std::string> beacon_id_to_name_;

}; // namespace lamss
} // namespace lamss

int main(int argc, char* argv[]) { return goby::run<lamss::ICEXOptimizer>(argc, argv); }
