// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <ctime>
#include <fstream>
#include <regex>
#include <set>
#include <stdexcept>

#include <google/protobuf/descriptor.pb.h>
#include <google/protobuf/descriptor_database.h>

#include "goby_log.h"
#include "input.h"

namespace lamss::core::log_convert
{
namespace
{
struct IndexLine
{
    goby::time::SystemClock::time_point time;
    int scheme{0};
    std::string type;
    std::string group;
    std::size_t size{0};
    long line{0};
};

// goby_logger's debug log: one "Received" line per entry, written in the order of the entries
class LoggerIndex
{
  public:
    explicit LoggerIndex(const std::string& path) : path_(path), in_(path)
    {
        if (!in_)
            throw std::runtime_error(path + ": cannot open");
    }

    std::optional<IndexLine> next()
    {
        static const std::regex received(
            R"(^\[ (\d{4})-(\w{3})-(\d{2}) (\d{2}):(\d{2}):(\d{2})\.(\d{1,6}) \]: D: Received (\d+) bytes to log to \[scheme, type, group\] = \[(-?\d+), ([^,]*), (.*)\]\s*$)");
        std::string text;
        while (std::getline(in_, text))
        {
            ++line_;
            if (text.find("bytes to log to") == std::string::npos)
                continue;
            std::smatch m;
            if (!std::regex_match(text, m, received))
                throw std::runtime_error(path_ + ":" + std::to_string(line_) +
                                         ": unrecognized index line");
            IndexLine l;
            l.line = line_;
            l.time = parse_time(m);
            l.size = std::stoul(m[8]);
            l.scheme = std::stoi(m[9]);
            l.type = m[10];
            l.group = m[11];
            return l;
        }
        return std::nullopt;
    }

    const std::string& path() const { return path_; }

  private:
    goby::time::SystemClock::time_point parse_time(const std::smatch& m)
    {
        static const std::vector<std::string> months{"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        std::tm tm{};
        tm.tm_year = std::stoi(m[1]) - 1900;
        tm.tm_mon = -1;
        for (std::size_t i = 0; i < months.size(); ++i)
            if (m[2] == months[i])
                tm.tm_mon = i;
        if (tm.tm_mon < 0)
            throw std::runtime_error(path_ + ":" + std::to_string(line_) + ": bad month");
        tm.tm_mday = std::stoi(m[3]);
        tm.tm_hour = std::stoi(m[4]);
        tm.tm_min = std::stoi(m[5]);
        tm.tm_sec = std::stoi(m[6]);
        std::string frac = m[7];
        frac.resize(6, '0');
        return goby::time::SystemClock::time_point(std::chrono::seconds(timegm(&tm))) +
               std::chrono::microseconds(std::stol(frac));
    }

    std::string path_;
    std::ifstream in_;
    long line_{0};
};

class GobyInput : public Input
{
  public:
    explicit GobyInput(const InputSpec& spec) : spec_(spec), reader_(spec.path), pool_(&database_)
    {
        if (reader_.version() == 2)
        {
            if (spec.index.empty())
                throw std::runtime_error(spec.path +
                                         ": a version 2 .goby log needs its goby_logger "
                                         "text log (--index), which holds the entry times");
            index_.emplace(spec.index);
        }
        else if (!spec.index.empty())
        {
            throw std::runtime_error(spec.path +
                                     ": --index is only for version 2 logs; this is version " +
                                     std::to_string(reader_.version()));
        }
    }

    std::optional<Entry> next() override
    {
        for (;;)
        {
            auto record = reader_.next();
            if (!record)
            {
                if (index_)
                {
                    if (auto extra = index_->next())
                        throw std::runtime_error(spec_.path + " has " + std::to_string(entries_) +
                                                 " entries but " + index_->path() +
                                                 " has more index lines, the first at line " +
                                                 std::to_string(extra->line));
                }
                return std::nullopt;
            }
            if (record->group == goby_log::file_descriptor_group &&
                record->type == goby_log::file_descriptor_type)
            {
                add_file(*record);
                continue;
            }

            Entry e;
            e.scheme = record->scheme;
            e.group = record->group;
            e.type = record->type;
            e.node = spec_.node;
            if (index_)
                e.time = pair(*record);
            else
                e.time = *record->time;
            e.data = std::move(record->data);
            ++entries_;
            return e;
        }
    }

    const google::protobuf::DescriptorPool* pool() const override { return &pool_; }

  private:
    void add_file(const goby_log::Record& record)
    {
        google::protobuf::FileDescriptorProto file;
        if (!file.ParseFromString(record.data))
            throw std::runtime_error(spec_.path + " at byte " + std::to_string(record.offset) +
                                     ": unreadable file descriptor");
        if (files_.insert(file.name()).second)
            database_.Add(file);
    }

    goby::time::SystemClock::time_point pair(const goby_log::Record& record)
    {
        auto l = index_->next();
        const std::string entry = "entry " + std::to_string(entries_) + " (byte " +
                                  std::to_string(record.offset) + ") of " + spec_.path;
        if (!l)
            throw std::runtime_error(entry + " has no line in " + index_->path() + ", which has " +
                                     std::to_string(entries_) + " entry lines");
        if (l->scheme != record.scheme || l->type != record.type || l->group != record.group ||
            l->size != record.data.size())
        {
            auto describe =
                [](int scheme, const std::string& type, const std::string& group, std::size_t size)
            {
                return "[" + std::to_string(scheme) + ", " + type + ", " + group + ", " +
                       std::to_string(size) + " bytes]";
            };
            throw std::runtime_error(
                entry + " is " +
                describe(record.scheme, record.type, record.group, record.data.size()) + " but " +
                index_->path() + ":" + std::to_string(l->line) + " is " +
                describe(l->scheme, l->type, l->group, l->size));
        }
        return l->time;
    }

    InputSpec spec_;
    goby_log::Reader reader_;
    google::protobuf::SimpleDescriptorDatabase database_;
    google::protobuf::DescriptorPool pool_;
    std::set<std::string> files_;
    std::optional<LoggerIndex> index_;
    long entries_{0};
};

} // namespace

std::unique_ptr<Input> make_goby_input(const InputSpec& spec)
{
    return std::make_unique<GobyInput>(spec);
}
} // namespace lamss::core::log_convert
