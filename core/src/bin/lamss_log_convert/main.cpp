// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <regex>
#include <sstream>
#include <stdexcept>

#include "convert.h"
#include "plugins.h"

namespace
{
using lamss::core::log_convert::InputSpec;
using lamss::core::log_convert::Options;

const char* usage =
    "usage: lamss_log_convert --era <era> --node <name> --session <id> --datum-lat <deg> "
    "--datum-lon <deg>\n"
    "                         [--start <ISO 8601 time>]\n"
    "                         --input <file> [--index <goby_logger_*.txt>] [--input <file> ...]\n"
    "                         --output <file.goby> [--summary <file.json>]\n"
    "                         [--rules-dir <dir> ...] [--plugin <lib.so> ...]\n"
    "       lamss_log_convert --list-inputs [--plugin <lib.so> ...]\n"
    "\n"
    "Converts one node's recorded logs (.goby version 2 with its goby_logger index, .goby version\n"
    "3+, and whatever inputs plugins add) into one timed .goby log of today's types and groups,\n"
    "following the era's rules (<dir>/<era>/*.yml; default: the installed rules). --index belongs\n"
    "to the --input before it. Plugins also come from $LAMSS_LOG_CONVERT_PLUGINS (colon "
    "separated)\n"
    "and from each rule file's plugins list.\n";

double number(const std::string& option, const std::string& value)
{
    try
    {
        std::size_t used = 0;
        const double d = std::stod(value, &used);
        if (used == value.size())
            return d;
    }
    catch (const std::exception&)
    {
    }
    throw std::runtime_error(option + " needs a number, not '" + value + "'");
}

goby::time::SystemClock::time_point parse_time(const std::string& s)
{
    static const std::regex iso(
        R"(^(\d{4})-(\d{2})-(\d{2})[T ](\d{2}):(\d{2}):(\d{2})(\.\d{1,6})?(Z|[+-]\d{2}:?\d{2})?$)");
    std::smatch m;
    if (!std::regex_match(s, m, iso))
        throw std::runtime_error("--start needs a time like 2020-03-10T23:26:49+00:00, not '" + s +
                                 "'");
    std::tm tm{};
    tm.tm_year = std::stoi(m[1]) - 1900;
    tm.tm_mon = std::stoi(m[2]) - 1;
    tm.tm_mday = std::stoi(m[3]);
    tm.tm_hour = std::stoi(m[4]);
    tm.tm_min = std::stoi(m[5]);
    tm.tm_sec = std::stoi(m[6]);
    long long seconds = timegm(&tm);
    long micros = 0;
    if (m[7].matched)
    {
        std::string frac = m[7].str().substr(1);
        frac.resize(6, '0');
        micros = std::stol(frac);
    }
    if (m[8].matched && m[8] != "Z")
    {
        std::string z = m[8];
        z.erase(std::remove(z.begin(), z.end(), ':'), z.end());
        const int offset = std::stoi(z.substr(1, 2)) * 3600 + std::stoi(z.substr(3, 2)) * 60;
        seconds += z[0] == '+' ? -offset : offset;
    }
    return goby::time::SystemClock::time_point(std::chrono::seconds(seconds)) +
           std::chrono::microseconds(micros);
}

void add_env_plugins(Options& o);

Options parse(int argc, char* argv[])
{
    Options o;
    bool have_lat = false, have_lon = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help")
        {
            std::cout << usage;
            std::exit(0);
        }
        if (arg == "--list-inputs")
        {
            o.list_inputs = true;
            continue;
        }
        if (i + 1 >= argc)
            throw std::runtime_error(arg + " needs a value (or is not an option)");
        const std::string value = argv[++i];
        if (arg == "--era")
            o.era = value;
        else if (arg == "--node")
            o.node = value;
        else if (arg == "--session")
            o.session.id = value;
        else if (arg == "--datum-lat")
            o.session.datum_lat = number(arg, value), have_lat = true;
        else if (arg == "--datum-lon")
            o.session.datum_lon = number(arg, value), have_lon = true;
        else if (arg == "--start")
            o.session.start = parse_time(value), o.have_start = true;
        else if (arg == "--input")
            o.inputs.push_back(InputSpec{value, "", "", {}});
        else if (arg == "--index")
        {
            if (o.inputs.empty() || !o.inputs.back().index.empty())
                throw std::runtime_error("--index " + value +
                                         " must follow the --input it indexes");
            o.inputs.back().index = value;
        }
        else if (arg == "--output")
            o.output = value;
        else if (arg == "--summary")
            o.summary = value;
        else if (arg == "--rules-dir")
            o.rules_dirs.push_back(value);
        else if (arg == "--plugin")
            o.plugins.push_back(value);
        else
            throw std::runtime_error("unknown option " + arg);
    }
    if (o.list_inputs)
    {
        add_env_plugins(o);
        return o;
    }
    std::string missing;
    if (o.era.empty())
        missing += " --era";
    if (o.node.empty())
        missing += " --node";
    if (o.session.id.empty())
        missing += " --session";
    if (!have_lat)
        missing += " --datum-lat";
    if (!have_lon)
        missing += " --datum-lon";
    if (o.inputs.empty())
        missing += " --input";
    if (o.output.empty())
        missing += " --output";
    if (!missing.empty())
        throw std::runtime_error("missing" + missing);

    add_env_plugins(o);
    return o;
}

void add_env_plugins(Options& o)
{
    if (const char* env = std::getenv("LAMSS_LOG_CONVERT_PLUGINS"))
    {
        std::stringstream ss(env);
        std::string p;
        while (std::getline(ss, p, ':'))
            if (!p.empty())
                o.plugins.push_back(p);
    }
}
} // namespace

int main(int argc, char* argv[])
{
    Options options;
    try
    {
        options = parse(argc, argv);
    }
    catch (const std::exception& e)
    {
        std::cerr << "lamss_log_convert: " << e.what() << "\n\n" << usage;
        return 2;
    }
    try
    {
        if (options.list_inputs)
        {
            for (const auto& p : options.plugins)
                lamss::core::log_convert::load_plugin(p, lamss::core::log_convert::registry());
            for (const auto& e : lamss::core::log_convert::input_extensions())
                std::cout << e << "\n";
            return 0;
        }
        lamss::core::log_convert::convert(options, std::cerr);
    }
    catch (const std::exception& e)
    {
        std::cerr << "lamss_log_convert: " << e.what() << std::endl;
        std::remove(options.output.c_str());
        return 1;
    }
    return 0;
}
