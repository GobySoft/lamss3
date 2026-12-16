// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Tests the ICEX converters and the 2019-2020-hybrid rules against the ICEX 2020 topside logs.
//
// Fixtures (written by make_fixtures.py from the six topside .goby files of 10-11 March 2020):
// - icex20_descriptors.txt: the protobuf descriptors embedded in 20200311T230306, the session that
//   recorded the most types; the six sessions' descriptors are identical where they overlap.
// - icex20_samples.txt: real messages (group, type, text format), parsed here with those
//   descriptors and serialized, so each converter sees the recorded bytes.
// - icex20_inventory.txt: every (scheme, group, type) of the six sessions with its counts.
//
// The rule check reimplements first-match on the rule file (match keys scheme, group, group_regex,
// type, type_regex) to show that every recorded pair has a rule or a compatible compiled type, and
// that each plain rename names a type whose fields are identical to the recorded ones.

#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include <boost/units/systems/si.hpp>
#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/dynamic_message.h>
#include <google/protobuf/text_format.h>
#include <yaml-cpp/yaml.h>

#include "goby/acomms/protobuf/mm_driver.pb.h"
#include "goby/acomms/protobuf/queue.pb.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/util/geodesy.h"
#include "lamss/autonomy/deploy.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/core/view_point.pb.h"
#include "lamss/core/view_polygon.pb.h"
#include "lamss/core/view_seglist.pb.h"
#include "lamss/icex/optimizer_data.pb.h"
#include "lamss/sonar/contact.pb.h"
#include "netsim/messages/netsim.pb.h"

#include "icex_converters.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

namespace lc = lamss::icex::log_convert;
using google::protobuf::Descriptor;
using google::protobuf::FieldDescriptor;

namespace
{
// 20200311T230306's datum (manifest.yml)
constexpr double datum_lat = 71.17733, datum_lon = -142.40413;

google::protobuf::DescriptorPool recorded_pool;
google::protobuf::DynamicMessageFactory recorded_factory(&recorded_pool);
std::multimap<std::string, lc::Entry> samples; // by type

void load_descriptors()
{
    std::ifstream in(LAMSS_ICEX20_FIXTURES "/icex20_descriptors.txt");
    std::stringstream ss;
    ss << in.rdbuf();
    google::protobuf::FileDescriptorSet set;
    if (!google::protobuf::TextFormat::ParseFromString(ss.str(), &set))
        throw std::runtime_error("cannot parse icex20_descriptors.txt");
    for (const auto& file : set.file())
        if (!recorded_pool.BuildFile(file))
            throw std::runtime_error("cannot build " + file.name());
}

void load_samples()
{
    std::ifstream in(LAMSS_ICEX20_FIXTURES "/icex20_samples.txt");
    std::string line;
    while (std::getline(in, line))
    {
        auto t1 = line.find('\t'), t2 = line.find('\t', t1 + 1);
        lc::Entry entry;
        entry.scheme = 1;
        entry.group = line.substr(0, t1);
        entry.type = line.substr(t1 + 1, t2 - t1 - 1);
        entry.node = "sea_dragon";
        std::unique_ptr<google::protobuf::Message> msg(
            recorded_factory.GetPrototype(recorded_pool.FindMessageTypeByName(entry.type))->New());
        if (!google::protobuf::TextFormat::ParseFromString(line.substr(t2 + 1), msg.get()))
            throw std::runtime_error("cannot parse sample of " + entry.type);
        entry.data = msg->SerializeAsString();
        samples.insert({entry.type, entry});
    }
}

std::unique_ptr<google::protobuf::Message> recorded(const lc::Entry& entry)
{
    std::unique_ptr<google::protobuf::Message> msg(
        recorded_factory.GetPrototype(recorded_pool.FindMessageTypeByName(entry.type))->New());
    msg->ParseFromString(entry.data);
    return msg;
}

double get(const google::protobuf::Message& m, const std::string& field, int i = -1)
{
    const auto* f = m.GetDescriptor()->FindFieldByName(field);
    return i < 0 ? m.GetReflection()->GetDouble(m, f)
                 : m.GetReflection()->GetRepeatedDouble(m, f, i);
}

lc::Context context(const std::map<std::string, std::string>& args)
{
    lc::Context ctx;
    ctx.session.id = "20200311T230306";
    ctx.session.datum_lat = datum_lat;
    ctx.session.datum_lon = datum_lon;
    ctx.source_pool = &recorded_pool;
    ctx.args = args;
    return ctx;
}

const goby::util::UTMGeodesy& geodesy()
{
    using boost::units::degree::degrees;
    static goby::util::UTMGeodesy g({datum_lat * degrees, datum_lon * degrees});
    return g;
}

bool near_local(double lat, double lon, double x, double y, double tolerance)
{
    using boost::units::degree::degrees;
    auto xy = geodesy().convert(goby::util::UTMGeodesy::LatLonPoint{lat * degrees, lon * degrees});
    return std::abs(xy.x.value() - x) < tolerance && std::abs(xy.y.value() - y) < tolerance;
}

template <typename Current>
Current convert_one(const lc::Entry& in, const std::map<std::string, std::string>& args,
                    const std::string& group = "")
{
    auto out = lc::retype(in, context(args));
    if (out.size() != 1 || out[0].type != Current::descriptor()->full_name() ||
        out[0].group != (group.empty() ? in.group : group) || out[0].time != in.time ||
        out[0].node != in.node)
        throw std::runtime_error("unexpected output entry for " + in.type);
    Current current;
    if (!current.ParseFromString(out[0].data))
        throw std::runtime_error("cannot parse output of " + in.type);
    return current;
}

// Differences between a recorded and a compiled message, by field number: name, type, label and
// enum values must agree for the bytes to keep their meaning.
void compare(const Descriptor* a, const Descriptor* b, std::set<std::string>* seen,
             std::vector<std::string>* diffs)
{
    if (!seen->insert(a->full_name() + "|" + b->full_name()).second)
        return;
    for (int i = 0; i < a->field_count(); ++i)
    {
        const auto* fa = a->field(i);
        const auto* fb = b->FindFieldByNumber(fa->number());
        std::string where = b->full_name() + "." + fa->name();
        if (!fb)
        {
            diffs->push_back(where + ": no field " + std::to_string(fa->number()));
            continue;
        }
        if (fa->name() != fb->name() || fa->type() != fb->type() || fa->label() != fb->label())
            diffs->push_back(where + ": differs from " + fb->name());
        else if (fa->type() == FieldDescriptor::TYPE_MESSAGE)
            compare(fa->message_type(), fb->message_type(), seen, diffs);
        else if (fa->type() == FieldDescriptor::TYPE_ENUM)
            for (int j = 0; j < fa->enum_type()->value_count(); ++j)
            {
                const auto* va = fa->enum_type()->value(j);
                const auto* vb = fb->enum_type()->FindValueByNumber(va->number());
                if (!vb || vb->name() != va->name())
                    diffs->push_back(where + ": enum value " + va->name());
            }
    }
}

std::vector<std::string> differences(const std::string& recorded_type, const std::string& current)
{
    const auto* a = recorded_pool.FindMessageTypeByName(recorded_type);
    const auto* b =
        google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(current);
    if (!a)
        return {"no recorded descriptor " + recorded_type};
    if (!b)
        return {"no compiled type " + current};
    std::set<std::string> seen;
    std::vector<std::string> diffs;
    compare(a, b, &seen, &diffs);
    return diffs;
}

std::string substitute(const std::string& replacement, const std::smatch& m)
{
    if (m.empty())
        return replacement;
    return m.format(std::regex_replace(replacement, std::regex(R"(\\(\d))"), "$$$1"));
}

int scheme_number(const std::string& name)
{
    if (name == "PROTOBUF")
        return 1;
    if (name == "DCCL")
        return 2;
    return -1;
}

int test_lamss_status()
{
    int n = 0;
    for (auto [it, end] = samples.equal_range("LAMSS_STATUS"); it != end; ++it, ++n)
    {
        auto old = recorded(it->second);
        auto status = convert_one<lamss::core::LAMSS_STATUS>(it->second,
                                                             {{"type", "lamss.core.LAMSS_STATUS"}});
        CHECK(status.has_nav_lat() && status.has_nav_long());
        CHECK(near_local(status.nav_lat(), status.nav_long(), get(*old, "nav_x"),
                         get(*old, "nav_y"), 0.01));
        CHECK(status.heading() == get(*old, "heading"));
        CHECK(status.timestamp() == get(*old, "timestamp"));
        CHECK(status.homing_x() == get(*old, "homing_x"));
        CHECK(status.mission_state() == lamss::core::MISSION_STATE_DEPLOY);
        CHECK(status.depth_mode() == lamss::core::LAMSS_STATUS::DEPTH_MODE_ADAPTIVE_ACOMMS);
        CHECK(status.node() == 4);
    }
    CHECK(n == 3);
    return 0;
}

// Each 2020 NODE_REPORT carries x/y beside the lat/lon they came from: converting its x/y with the
// session datum must land on its lat/lon, or the datum or the projection differs from 2020's.
int test_datum_against_node_reports()
{
    int n = 0;
    for (auto [it, end] = samples.equal_range("lamss.protobuf.LegacyNodeReport"); it != end;
         ++it, ++n)
    {
        auto report = recorded(it->second);
        auto* status =
            recorded_factory.GetPrototype(recorded_pool.FindMessageTypeByName("LAMSS_STATUS"))
                ->New();
        status->GetReflection()->SetDouble(
            status, status->GetDescriptor()->FindFieldByName("nav_x"), get(*report, "x"));
        status->GetReflection()->SetDouble(
            status, status->GetDescriptor()->FindFieldByName("nav_y"), get(*report, "y"));
        lc::Entry entry;
        entry.scheme = 1;
        entry.group = "lamss::moos::LAMSS_STATUS_IN";
        entry.type = "LAMSS_STATUS";
        entry.data = status->SerializeAsString();
        delete status;
        auto current =
            convert_one<lamss::core::LAMSS_STATUS>(entry, {{"type", "lamss.core.LAMSS_STATUS"}});
        using boost::units::degree::degrees;
        auto a = geodesy().convert(goby::util::UTMGeodesy::LatLonPoint{
            current.nav_lat() * degrees, current.nav_long() * degrees});
        auto b = geodesy().convert(goby::util::UTMGeodesy::LatLonPoint{
            get(*report, "lat") * degrees, get(*report, "lon") * degrees});
        double miss = std::hypot(a.x.value() - b.x.value(), a.y.value() - b.y.value());
        if (miss > 1.0)
        {
            std::cerr << "NODE_REPORT x/y and lat/lon disagree by " << miss
                      << " m: " << report->ShortDebugString() << std::endl;
            return 1;
        }
    }
    CHECK(n == 20);
    return 0;
}

int test_contact()
{
    int n = 0;
    for (auto [it, end] = samples.equal_range("LAMSS_CONTACT"); it != end; ++it, ++n)
    {
        auto old = recorded(it->second);
        auto contact = convert_one<lamss::sonar::LAMSS_CONTACT>(
            it->second, {{"type", "lamss.sonar.LAMSS_CONTACT"}});
        CHECK(near_local(contact.nav_lat(), contact.nav_long(), get(*old, "nav_x"),
                         get(*old, "nav_y"), 0.01));
        CHECK(contact.ael_x() == get(*old, "ael_x"));
        CHECK(contact.bearing() == get(*old, "bearing"));
        CHECK(contact.messagetype() == "LAMSS_CONTACT");
    }
    CHECK(n == 2);
    return 0;
}

template <typename View> int check_view()
{
    auto [it, end] = samples.equal_range(View::descriptor()->name());
    CHECK(it != end);
    auto old = recorded(it->second);
    auto view = convert_one<View>(it->second, {{"type", View::descriptor()->full_name()}});
    const int n =
        old->GetReflection()->FieldSize(*old, old->GetDescriptor()->FindFieldByName("point_x"));
    CHECK(n > 0 && view.point_x_size() == n && view.point_y_size() == n);
    for (int i = 0; i < n; ++i)
        CHECK(near_local(view.point_y(i), view.point_x(i), get(*old, "point_x", i),
                         get(*old, "point_y", i), 0.01));
    CHECK(view.vehicle_name() == 4 && view.active());

    auto kept = convert_one<View>(
        it->second, {{"type", View::descriptor()->full_name()}, {"local_xy", "keep"}});
    for (int i = 0; i < n; ++i) CHECK(kept.point_x(i) == get(*old, "point_x", i));
    return 0;
}

int test_view_point()
{
    auto [it, end] = samples.equal_range("VIEW_POINT");
    CHECK(it != end);
    auto old = recorded(it->second);
    auto view =
        convert_one<lamss::core::VIEW_POINT>(it->second, {{"type", "lamss.core.VIEW_POINT"}});
    CHECK(near_local(view.point_y(), view.point_x(), get(*old, "point_x"), get(*old, "point_y"),
                     0.01));
    return 0;
}

int test_objfunc()
{
    auto [rq, rq_end] = samples.equal_range("ObjFuncRequest");
    CHECK(rq != rq_end);
    auto request = convert_one<netsim::protobuf::ObjFuncRequest>(
        rq->second, {{"type", "netsim.protobuf.ObjFuncRequest"}});
    auto old_request = recorded(rq->second);
    // field numbers did not change, so the recorded bytes parse as today's type
    netsim::protobuf::ObjFuncRequest direct;
    CHECK(direct.ParseFromString(rq->second.data));
    CHECK(direct.SerializeAsString() == request.SerializeAsString());
    CHECK(request.contact() == "macrura" && request.receiver_size() > 0);

    auto [rs, rs_end] = samples.equal_range("ObjFuncResponse");
    CHECK(rs != rs_end);
    auto old = recorded(rs->second);
    auto response = convert_one<netsim::protobuf::ObjFuncResponse>(
        rs->second, {{"type", "netsim.protobuf.ObjFuncResponse"}});
    const auto* receivers = old->GetDescriptor()->FindFieldByName("receiver");
    CHECK(response.receiver_size() == old->GetReflection()->FieldSize(*old, receivers));
    for (int i = 0; i < response.receiver_size(); ++i)
    {
        const auto& r = old->GetReflection()->GetRepeatedMessage(*old, receivers, i);
        CHECK(response.receiver(i).node() ==
              r.GetReflection()->GetString(r, r.GetDescriptor()->FindFieldByName("node")));
        CHECK(response.receiver(i).depth() == get(r, "depth"));
        CHECK(response.receiver(i).metric_db() == get(r, "metric_db"));
        CHECK(response.receiver(i).snr() == get(r, "snr"));
        CHECK(response.receiver(i).mpp() == get(r, "mpp"));
        CHECK(!response.receiver(i).has_delay());
    }
    // read as today's type, the recorded depth would land in delay: why this is not a rename
    netsim::protobuf::ObjFuncResponse misread;
    misread.ParsePartialFromString(rs->second.data);
    CHECK(misread.receiver(0).delay() == response.receiver(0).depth());
    return 0;
}

int test_optimizer_data()
{
    int n = 0;
    for (auto [it, end] = samples.equal_range("lamss.protobuf.ICEXOptimizerData"); it != end;
         ++it, ++n)
    {
        auto old = recorded(it->second);
        auto data = convert_one<lamss::icex::ICEXOptimizerData>(
            it->second, {{"type", "lamss.icex.ICEXOptimizerData"}});
        const auto& old_status =
            old->GetReflection()->GetMessage(*old, old->GetDescriptor()->FindFieldByName("status"));
        CHECK(data.status().has_nav_lat());
        CHECK(near_local(data.status().nav_lat(), data.status().nav_long(),
                         get(old_status, "nav_x"), get(old_status, "nav_y"), 0.01));
        const auto& old_predicted = old->GetReflection()->GetMessage(
            *old, old->GetDescriptor()->FindFieldByName("predicted_performance"));
        const auto& old_receiver = old_predicted.GetReflection()->GetRepeatedMessage(
            old_predicted, old_predicted.GetDescriptor()->FindFieldByName("receiver"), 0);
        CHECK(data.predicted_performance().receiver(0).depth() == get(old_receiver, "depth"));
        CHECK(data.predicted_performance().receiver(0).metric_db() ==
              get(old_receiver, "metric_db"));
        CHECK(data.has_actual_selection() && data.automatic_size() == 3);
        CHECK(data.automatic(0).selection().has_beacon());
        CHECK(data.actual_rx_size() > 0);
        bool any_extension = false;
        for (const auto& rx : data.actual_rx())
            any_extension = any_extension ||
                            rx.msg().HasExtension(goby::acomms::micromodem::protobuf::transmission);
        CHECK(any_extension);
        CHECK(data.time() ==
              old->GetReflection()->GetUInt64(*old, old->GetDescriptor()->FindFieldByName("time")));
    }
    CHECK(n == 3);
    return 0;
}

int test_deploy()
{
    auto [it, end] = samples.equal_range("LAMSS_DEPLOY");
    CHECK(it != end);
    auto deploy = convert_one<lamss::autonomy::LAMSS_DEPLOY>(
        it->second, {{"type", "lamss.autonomy.LAMSS_DEPLOY"}});
    CHECK(deploy.has_deploy_x() && deploy.deploy_x() == 0);
    CHECK(deploy.collaborator() == lamss::autonomy::LAMSS_DEPLOY::h1);
    CHECK(deploy.loiter().radius() == 200 && deploy.loiter().segments() == 6 &&
          deploy.deploy_duration() == 3600);
    CHECK(deploy.sonar().has_process() &&
          deploy.sonar().process() ==
              lamss::autonomy::LAMSS_DEPLOY::SonarParams::SONAR_PROCESS_OFF);
    CHECK(!deploy.has_survey());
    return 0;
}

int test_queue_size()
{
    std::map<int, int> converted; // recorded id -> current id, 0 for dropped
    for (auto [it, end] = samples.equal_range("goby.acomms.protobuf.QueueSize"); it != end; ++it)
    {
        goby::acomms::protobuf::QueueSize recorded_size;
        recorded_size.ParseFromString(it->second.data);
        auto out = lc::queue_size(it->second, context({}));
        if (out.empty())
        {
            converted[recorded_size.dccl_id()] = 0;
            continue;
        }
        CHECK(out.size() == 1 && out[0].group == it->second.group);
        goby::acomms::protobuf::QueueSize size;
        size.ParseFromString(out[0].data);
        CHECK(size.size() == recorded_size.size());
        converted[recorded_size.dccl_id()] = size.dccl_id();
    }
    CHECK(converted.size() == 30);
    CHECK(converted[20] == 20);     // LAMSS_STATUS
    CHECK(converted[62] == 5128);   // TrackingResult
    CHECK(converted[5127] == 5134); // VehicleTransmitSelection
    CHECK(converted[57] == 5122);   // VIEW_SEGLIST
    CHECK(converted[5122] == 5130); // BTR, whose 2020 id is VIEW_SEGLIST's today
    CHECK(converted[18] == 5124);   // LAMSS_DEPLOY
    CHECK(converted[58] == 5123);   // LAMSS_ENVIRONMENT_UPDATE
    CHECK(converted[28] == 0);      // LAMSS_STATUS_FILL_IN
    CHECK(converted[5124] == 0);    // unknown 2020 type, today LAMSS_DEPLOY's id
    int kept = 0;
    for (auto [from, to] : converted) kept += to != 0;
    CHECK(kept == 10);
    return 0;
}

int test_acomms_config()
{
    auto [it, end] = samples.equal_range("goby.apps.moos.protobuf.pAcommsHandlerConfig");
    CHECK(it != end);
    auto out = lc::acomms_config(it->second, context({}));
    CHECK(out.size() == 1);
    goby::apps::moos::protobuf::pAcommsHandlerConfig cfg;
    CHECK(cfg.ParsePartialFromString(out[0].data));
    std::set<std::string> names;
    for (const auto& e : cfg.queue_cfg().message_entry()) names.insert(e.protobuf_name());
    CHECK(names.count("lamss.core.LAMSS_STATUS") && !names.count("LAMSS_STATUS"));
    CHECK(names.count("lamss.icex.TrackingResult"));
    CHECK(names.count("lamss.sonar.BTR"));
    CHECK(names.count("goby.acomms.protobuf.MACUpdate"));
    CHECK(names.count("LAMSS_STATUS_FILL_IN"));
    int resolved = 0;
    for (const auto& name : names)
    {
        bool found =
            google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(name);
        resolved += found;
        if (!found)
            std::cout << "  not compiled: " << name << std::endl;
    }
    std::cout << "acomms config: " << resolved << " of " << names.size()
              << " queue types resolve to compiled types" << std::endl;
    CHECK(resolved == 18);
    for (const auto& e : cfg.translator_entry())
        CHECK(e.protobuf_name() != "LAMSS_STATUS" && e.protobuf_name() != "VIEW_SEGLIST");
    return 0;
}

int test_errors()
{
    auto [it, end] = samples.equal_range("LAMSS_STATUS");
    bool threw = false;
    try
    {
        lc::retype(it->second, context({}));
    }
    catch (const std::runtime_error&)
    {
        threw = true;
    }
    CHECK(threw);
    threw = false;
    try
    {
        auto ctx = context({{"type", "lamss.core.LAMSS_STATUS"}});
        ctx.source_pool = nullptr;
        lc::retype(it->second, ctx);
    }
    catch (const std::runtime_error&)
    {
        threw = true;
    }
    CHECK(threw);
    return 0;
}

int test_rules()
{
    YAML::Node rules = YAML::LoadFile(LAMSS_ICEX_RULES);
    CHECK(rules["era"].as<std::string>() == "2019-2020-hybrid");
    std::set<std::string> converters{"icex_retype", "icex_acomms_config", "icex_queue_size"};

    std::ifstream in(LAMSS_ICEX20_FIXTURES "/icex20_inventory.txt");
    std::string line;
    int failures = 0;
    std::map<std::string, std::vector<long>> totals;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
            continue;
        std::vector<std::string> cols;
        std::stringstream ls(line);
        for (std::string c; std::getline(ls, c, '\t');) cols.push_back(c);
        const int scheme = std::stoi(cols[0]);
        const std::string &group = cols[1], &type = cols[2];
        std::vector<long> counts;
        for (std::size_t i = 3; i < cols.size(); ++i) counts.push_back(std::stol(cols[i]));

        std::string outcome = "kept";
        std::string out_type = type, out_group = group;
        for (const auto& rule : rules["rules"])
        {
            const auto& m = rule["match"];
            std::smatch type_match, group_match;
            if (m["scheme"] && m["scheme"].as<std::string>() != "any" &&
                scheme_number(m["scheme"].as<std::string>()) != scheme)
                continue;
            if (m["group"] && m["group"].as<std::string>() != group)
                continue;
            if (m["type"] && m["type"].as<std::string>() != type)
                continue;
            if (m["group_regex"] &&
                !std::regex_match(group, group_match,
                                  std::regex(m["group_regex"].as<std::string>())))
                continue;
            if (m["type_regex"] &&
                !std::regex_match(type, type_match, std::regex(m["type_regex"].as<std::string>())))
                continue;

            if (rule["drop"] && rule["drop"].as<bool>())
                outcome = "dropped";
            else if (rule["convert"])
            {
                outcome = "converted";
                if (!converters.count(rule["convert"].as<std::string>()))
                {
                    std::cerr << "unknown converter " << rule["convert"] << std::endl;
                    ++failures;
                }
                if (rule["args"] && rule["args"]["type"])
                    out_type = rule["args"]["type"].as<std::string>();
            }
            else
            {
                outcome = "renamed";
                if (rule["type"])
                    out_type = substitute(rule["type"].as<std::string>(), type_match);
                if (rule["group"])
                    out_group = substitute(rule["group"].as<std::string>(), group_match);
            }
            break;
        }

        if (scheme == 1 && outcome != "dropped")
        {
            if (!google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(
                    out_type))
            {
                std::cerr << group << " " << type << ": no compiled " << out_type << std::endl;
                ++failures;
            }
            else if (outcome == "renamed" || outcome == "kept")
            {
                auto diffs = differences(type, out_type);
                // Goby's own types gained fields since 2020; only recorded fields must agree
                for (const auto& d : diffs)
                {
                    std::cerr << group << " " << type << " -> " << out_type << ": " << d
                              << std::endl;
                    ++failures;
                }
            }
        }
        else if (scheme != 1 && outcome != "dropped")
        {
            std::cerr << group << " " << type << ": scheme " << scheme << " not handled"
                      << std::endl;
            ++failures;
        }

        auto& total = totals[outcome];
        total.resize(counts.size());
        for (std::size_t i = 0; i < counts.size(); ++i) total[i] += counts[i];
        std::cout << outcome << "\t" << group << "\t" << type << "\t-> " << out_group << "\t"
                  << out_type << std::endl;
    }
    for (const auto& [outcome, total] : totals)
    {
        std::cout << outcome << ":";
        for (auto t : total) std::cout << " " << t;
        std::cout << std::endl;
    }
    CHECK(failures == 0);
    return 0;
}
} // namespace

int main()
{
    load_descriptors();
    load_samples();

    for (auto test : {test_lamss_status, test_datum_against_node_reports, test_contact,
                      check_view<lamss::core::VIEW_POLYGON>, check_view<lamss::core::VIEW_SEGLIST>,
                      test_view_point, test_objfunc, test_optimizer_data, test_deploy,
                      test_queue_size, test_acomms_config, test_errors, test_rules})
    {
        if (test() != 0)
            return 1;
    }
    std::cout << "all passed" << std::endl;
    return 0;
}
