// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Reads an excerpt of a 2020 topside alog (sea_dragon, 20200310T232646: its first 500 records but
// ACOMMS_CONFIG and LOGGER_DIRECTORY, then the ones around the first acoustic reception) and checks
// what AlogInput makes of it: the LOGSTART zero, time order, doubles and strings told apart, and
// values with newlines and binary bytes kept byte for byte. Then the ._moos datum check, the reorder
// window, and the moos_variable converter on entries from the excerpt.

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>

#include "goby/middleware/marshalling/interface.h"

#include "lamss/core/moos_variable.pb.h"

#include "alog_input.h"
#include "core_converters.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

using namespace lamss::core::log_convert;

namespace
{
double seconds(goby::time::SystemClock::time_point t)
{
    return std::chrono::duration<double>(t.time_since_epoch()).count();
}

Session session(double lat, double lon)
{
    Session s;
    s.id = "20200310T232646";
    s.datum_lat = lat;
    s.datum_lon = lon;
    return s;
}

int test_records()
{
    auto record = parse_alog_record(
        "0.575           DB_TIME              MOOSDB_sea_dragon 1583882810.48619 ");
    CHECK(record);
    CHECK(record->offset == 0.575);
    CHECK(record->key == "DB_TIME");
    CHECK(record->source == "MOOSDB_sea_dragon");
    CHECK(record->value == "1583882810.48619 ");

    // a value may start with spaces; the columns are fixed
    record = parse_alog_record("1.000           A                    src               x ");
    CHECK(record);
    CHECK(record->value == "  x ");

    // continuation lines of a value
    CHECK(!parse_alog_record(" "));
    CHECK(!parse_alog_record("r-(.J\x0b"));
    CHECK(!parse_alog_record("1.5             KEY                  src             value"));
    CHECK(!parse_alog_record("1.500 KEY src value"));

    auto value = parse_alog_value("30.00000     ");
    CHECK(value.is_double && value.number == 30 && value.text == "30.00000");
    value = parse_alog_value("1583882810.48619 ");
    CHECK(value.is_double && value.number == 1583882810.48619);
    value = parse_alog_value("-0.50000     ");
    CHECK(value.is_double && value.number == -0.5);
    // a string is written as it is, with no padding
    value = parse_alog_value("30 ");
    CHECK(!value.is_double && value.text == "30");
    value = parse_alog_value("x=1,y=2 ");
    CHECK(!value.is_double && value.text == "x=1,y=2");
    value = parse_alog_value(" ");
    CHECK(!value.is_double && value.text.empty());
    return 0;
}

int test_excerpt(const std::string& path)
{
    AlogInput input(path, {"sea_dragon"});
    CHECK(input.pool() == nullptr);
    CHECK(std::abs(seconds(input.start()) - 1583882809.91) < 1e-6);

    std::vector<Entry> entries;
    while (auto entry = input.next()) entries.push_back(*entry);
    CHECK(entries.size() == 500);
    CHECK(input.late() == 0);
    for (std::size_t i = 1; i < entries.size(); ++i) CHECK(entries[i - 1].time <= entries[i].time);
    CHECK(std::abs(seconds(entries.front().time) - (1583882809.91 - 5.427)) < 1e-6);
    CHECK(std::abs(seconds(entries.back().time) - (1583882809.91 + 120.177)) < 1e-6);

    std::map<std::string, const Entry*> first;
    for (const auto& e : entries)
    {
        CHECK(e.scheme == MOOS_SCHEME);
        CHECK(e.node == "sea_dragon");
        if (!first.count(e.type) &&
            (e.type != "ACOMMS_NMEA_IN" || e.data.find('\n') != std::string::npos))
            first[e.type] = &e;
    }

    const auto& antler = *first.at("ANTLER_START_LIST");
    CHECK(antler.group == "pCoroner/sea_dragon");
    CHECK(antler.data.rfind(",btr_plot_topside,iBellhop,", 0) == 0);
    CHECK(!antler.moos_double);

    const auto& depth = *first.at("ICEX_HYDROPHONE_RX_DEPTH_H1");
    CHECK(depth.moos_double && depth.moos_double_value == 30);
    CHECK(depth.group == "goby::moos::Translator::139804381529856");

    const auto& db_time = *first.at("DB_TIME");
    CHECK(db_time.moos_double && db_time.moos_double_value == 1583882810.48619);

    const auto& translator_time = *first.at("GOBY_MOOS_TRANSLATOR_TIME");
    CHECK(translator_time.data == "moostime=1583882810.00008,gobytime=1583882810.00009\n");

    // a serialized protobuf in a MOOS string, newlines in it
    const auto& nmea = *first.at("ACOMMS_NMEA_IN");
    CHECK(nmea.group == "pAcommsHandler");
    CHECK(nmea.data.size() == 213);
    CHECK(nmea.data.rfind(std::string("\x08\x04\x10\x01\x18\xf3", 6), 0) == 0);
    CHECK(!nmea.moos_double);

    CHECK(first.count("ICEX20_TRACKING_VEHICLE_POS_IN"));
    return 0;
}

int test_moos_file(const std::string& alog)
{
    auto moos_path = moos_file_beside(alog);
    CHECK(!moos_path.empty());
    auto moos = read_moos_file(moos_path);
    CHECK(moos.community == "sea_dragon");
    CHECK(moos.lat_origin && *moos.lat_origin == 71.17911);
    CHECK(moos.lon_origin && *moos.lon_origin == -142.40474);
    CHECK(check_datum(moos, session(71.17911, -142.40474)).empty());
    CHECK(check_datum(moos, session(71.2, -142.40474)).size() == 1);

    InputSpec spec;
    spec.path = alog;
    spec.node = "sea_dragon";
    spec.session = session(71.17911, -142.40474);
    CHECK(make_alog_input(spec)->next());

    spec.session = session(71.17911, -142.5);
    bool threw = false;
    try
    {
        make_alog_input(spec);
    }
    catch (const std::runtime_error& e)
    {
        threw = std::string(e.what()).find("LongOrigin") != std::string::npos;
    }
    CHECK(threw);
    return 0;
}

int test_reorder(const std::string& dir)
{
    auto path = dir + "/reorder.alog";
    {
        std::ofstream out(path);
        out << "%% LOGSTART               1000.5\n"
               "0.000           A                    src             1 \n"
               "100.000         B                    src             2 \n"
               "200.000         C                    src             3 \n"
               "190.000         X                    src             4 \n"
               "50.000          D                    src             5 \n"
               "300.000         E                    src             6 \n";
    }
    AlogInput input(path, {"node", std::chrono::seconds(60)});
    std::string order;
    std::vector<double> times;
    while (auto entry = input.next())
    {
        order += entry->type;
        times.push_back(seconds(entry->time));
    }
    std::filesystem::remove(path);
    // X is within the window and sorted into place; D arrives after B was released, so it is late
    CHECK(order == "ABDXCE");
    CHECK(input.late() == 1);
    CHECK(times == (std::vector<double>{1000.5, 1100.5, 1100.5, 1190.5, 1200.5, 1300.5}));
    return 0;
}

int test_converter(const std::string& alog)
{
    Registry registry;
    register_moos_converters(registry);
    const auto* convert = registry.find("moos_variable");
    CHECK(convert);

    AlogInput input(alog, {"sea_dragon"});
    std::optional<Entry> text, number;
    while (auto entry = input.next())
    {
        if (!text && entry->type == "ACOMMS_NMEA_IN" && entry->data.find('\n') != std::string::npos)
            text = entry;
        if (!number && entry->type == "ICEX_HYDROPHONE_RX_DEPTH_H2")
            number = entry;
    }
    CHECK(text && number);

    Context ctx;
    auto out = (*convert)(*text, ctx);
    CHECK(out.size() == 1);
    CHECK(out[0].scheme == goby::middleware::MarshallingScheme::PROTOBUF);
    CHECK(out[0].group == "lamss::replay::moos");
    CHECK(out[0].type == "lamss.core.MOOSVariable");
    CHECK(out[0].time == text->time);
    CHECK(out[0].node == "sea_dragon");
    lamss::core::MOOSVariable variable;
    CHECK(variable.ParseFromString(out[0].data));
    CHECK(variable.key() == "ACOMMS_NMEA_IN");
    CHECK(variable.has_svalue() && variable.svalue() == text->data);
    CHECK(variable.source() == "pAcommsHandler");
    CHECK(variable.community() == "sea_dragon");
    CHECK(std::abs(variable.time() - seconds(text->time)) < 1e-6);

    ctx.args["group"] = "lamss::replay::moos::hydroman";
    out = (*convert)(*number, ctx);
    CHECK(out.size() == 1 && out[0].group == "lamss::replay::moos::hydroman");
    CHECK(variable.ParseFromString(out[0].data));
    CHECK(variable.has_dvalue() && variable.dvalue() == 20);

    Entry goby_entry;
    goby_entry.scheme = goby::middleware::MarshallingScheme::PROTOBUF;
    bool threw = false;
    try
    {
        (*convert)(goby_entry, ctx);
    }
    catch (const std::runtime_error&)
    {
        threw = true;
    }
    CHECK(threw);
    return 0;
}
} // namespace

int main()
{
    const std::string alog = LAMSS_ALOG_EXCERPT;
    if (int failed = test_records())
        return failed;
    if (int failed = test_excerpt(alog))
        return failed;
    if (int failed = test_moos_file(alog))
        return failed;
    if (int failed = test_reorder(LAMSS_TEST_SCRATCH))
        return failed;
    if (int failed = test_converter(alog))
        return failed;
    std::cout << "alog input tests passed" << std::endl;
    return 0;
}
