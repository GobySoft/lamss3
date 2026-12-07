// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "alog_input.h"

#include <cmath>
#include <filesystem>
#include <regex>
#include <sstream>
#include <stdexcept>

#include "goby/util/debug_logger.h"

using goby::glog;

namespace lamss::core::log_convert
{
namespace
{
bool is_time(const std::string& token)
{
    static const std::regex fixed3{R"(-?\d+\.\d{3})"};
    return std::regex_match(token, fixed3);
}

bool is_name(const std::string& token)
{
    for (unsigned char c : token)
        if (c <= ' ' || c > '~')
            return false;
    return true;
}

// A left-justified column of at least `width`, then one space; advances `pos` past both
std::optional<std::string> column(const std::string& line, std::size_t& pos, std::size_t width)
{
    auto end = line.find(' ', pos);
    if (end == std::string::npos)
        return std::nullopt;
    auto separator = std::max(end, pos + width);
    if (line.size() <= separator)
        return std::nullopt;
    for (auto i = end; i <= separator; ++i)
        if (line[i] != ' ')
            return std::nullopt;
    std::string token = line.substr(pos, end - pos);
    pos = separator + 1;
    return token;
}

std::string trim(const std::string& s)
{
    auto begin = s.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos)
        return "";
    auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(begin, end - begin + 1);
}

std::optional<double> leading_number(const std::string& s)
{
    std::istringstream in(s);
    double value;
    if (in >> value)
        return value;
    return std::nullopt;
}

goby::time::SystemClock::time_point from_seconds(double seconds)
{
    return goby::time::SystemClock::time_point(
        std::chrono::round<goby::time::SystemClock::duration>(
            std::chrono::duration<double>(seconds)));
}
} // namespace

std::optional<AlogRecord> parse_alog_record(const std::string& line)
{
    std::size_t pos = 0;
    auto time = column(line, pos, 15);
    if (!time || !is_time(*time))
        return std::nullopt;
    auto key = column(line, pos, 20);
    if (!key || key->empty() || !is_name(*key))
        return std::nullopt;
    auto source = column(line, pos, 15);
    if (!source || !is_name(*source))
        return std::nullopt;

    AlogRecord record;
    record.offset = std::stod(*time);
    record.key = *key;
    record.source = *source;
    record.value = pos < line.size() ? line.substr(pos) : "";
    return record;
}

AlogValue parse_alog_value(std::string written)
{
    if (!written.empty() && written.back() == ' ')
        written.pop_back();

    AlogValue value;
    static const std::regex number{R"(-?(\d+(\.\d+)?|nan|inf) *)"};
    // a double is padded to 12; a short string that reads as a number is still a string
    if (written.size() >= 12 && std::regex_match(written, number))
    {
        value.is_double = true;
        value.text = trim(written);
        value.number = std::stod(value.text);
    }
    else
    {
        value.text = std::move(written);
    }
    return value;
}

MoosFile read_moos_file(const std::string& path)
{
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("cannot open MOOS file " + path);

    MoosFile moos;
    std::string line;
    static const std::regex setting{R"(^\s*(\w+)\s*=\s*(.*)$)"};
    // global settings are those outside every ProcessConfig block, wherever they are
    int depth = 0;
    while (std::getline(in, line))
    {
        line = line.substr(0, line.find("//"));
        std::smatch match;
        if (depth == 0 && std::regex_match(line, match, setting))
        {
            const std::string name = match[1];
            const std::string value = match[2];
            if (name == "Community")
                moos.community = trim(value);
            else if (name == "LatOrigin")
                moos.lat_origin = leading_number(value);
            else if (name == "LongOrigin")
                moos.lon_origin = leading_number(value);
        }
        for (char c : line)
        {
            if (c == '{')
                ++depth;
            else if (c == '}' && depth > 0)
                --depth;
        }
    }
    return moos;
}

std::string moos_file_beside(const std::string& alog_path)
{
    std::filesystem::path moos(alog_path);
    moos.replace_extension("._moos");
    return std::filesystem::exists(moos) ? moos.string() : "";
}

std::vector<std::string> check_datum(const MoosFile& moos, const Session& session,
                                     double tolerance_deg)
{
    std::vector<std::string> differences;
    auto check = [&](const char* name, const std::optional<double>& recorded, double expected)
    {
        if (!recorded)
            differences.push_back(std::string(name) + " is not in the MOOS file");
        else if (std::abs(*recorded - expected) > tolerance_deg)
            differences.push_back(std::string(name) + " is " + std::to_string(*recorded) +
                                  " in the MOOS file, " + std::to_string(expected) +
                                  " in the session");
    };
    check("LatOrigin", moos.lat_origin, session.datum_lat);
    check("LongOrigin", moos.lon_origin, session.datum_lon);
    return differences;
}

AlogInput::AlogInput(const std::string& path, Options options)
    : path_(path), options_(std::move(options)), in_(path, std::ios::binary)
{
    if (!in_)
        throw std::runtime_error("cannot open alog " + path);
    read_header();
}

void AlogInput::read_header()
{
    std::string line;
    std::optional<double> logstart;
    while (std::getline(in_, line))
    {
        if (line.rfind("%%", 0) == 0)
        {
            static const std::regex start{R"(^%%\s*LOGSTART\s+(\S+))"};
            std::smatch match;
            if (std::regex_search(line, match, start))
                logstart = leading_number(match[1]);
            continue;
        }
        if (auto record = parse_alog_record(line))
        {
            record_ = std::move(record);
            break;
        }
    }
    if (!logstart)
        throw std::runtime_error(path_ + ": no LOGSTART in the alog header");
    start_ = from_seconds(*logstart);
    newest_ = start_;
}

bool AlogInput::read_entry()
{
    if (!record_)
        return false;
    std::string line;
    while (std::getline(in_, line))
    {
        if (auto next = parse_alog_record(line))
        {
            queue(std::move(*record_));
            record_ = std::move(next);
            return true;
        }
        record_->value += '\n';
        record_->value += line;
    }
    queue(std::move(*record_));
    record_.reset();
    return true;
}

void AlogInput::queue(AlogRecord record)
{
    auto value = parse_alog_value(std::move(record.value));
    Entry entry;
    entry.time = start_ + std::chrono::round<goby::time::SystemClock::duration>(
                              std::chrono::duration<double>(record.offset));
    entry.scheme = MOOS_SCHEME;
    entry.type = std::move(record.key);
    entry.group = std::move(record.source);
    entry.data = std::move(value.text);
    entry.moos_double = value.is_double;
    entry.moos_double_value = value.number;
    entry.node = options_.node;

    newest_ = std::max(newest_, entry.time);
    queue_.push({std::move(entry), index_++});
}

std::optional<Entry> AlogInput::next()
{
    while (queue_.empty() || queue_.top().entry.time + options_.reorder_window > newest_)
    {
        if (!read_entry())
            break;
    }
    if (queue_.empty())
        return std::nullopt;

    Entry entry = queue_.top().entry;
    queue_.pop();
    if (released_ && entry.time < *released_)
    {
        if (late_++ == 0)
            glog.is_warn() && glog << path_ << ": " << entry.type
                                   << " arrived more than the reorder window late; released at "
                                      "the time of the entry before it"
                                   << std::endl;
        entry.time = *released_;
    }
    released_ = entry.time;
    return entry;
}

static InputRegistration alog{".alog", make_alog_input};

std::unique_ptr<Input> make_alog_input(const InputSpec& spec)
{
    if (auto moos_path = moos_file_beside(spec.path); !moos_path.empty())
    {
        auto moos = read_moos_file(moos_path);
        auto differences = check_datum(moos, spec.session);
        if (!differences.empty())
        {
            std::string message = spec.path + ": the MOOS file disagrees with the session datum:";
            for (const auto& d : differences) message += "\n  " + d;
            throw std::runtime_error(message);
        }
        glog.is_verbose() && glog << spec.path << ": community " << moos.community
                                  << ", datum agrees with the session" << std::endl;
    }
    AlogInput::Options options;
    options.node = spec.node;
    return std::make_unique<AlogInput>(spec.path, options);
}
} // namespace lamss::core::log_convert
