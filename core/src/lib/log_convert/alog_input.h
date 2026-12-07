// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <cstddef>
#include <fstream>
#include <memory>
#include <optional>
#include <queue>
#include <string>
#include <vector>

#include "input.h"
#include "log_convert.h"

namespace lamss::core::log_convert
{
// What a MOOS mission file (the ._moos copy pLogger writes beside the alog) says about the session
struct MoosFile
{
    std::string community;
    std::optional<double> lat_origin;
    std::optional<double> lon_origin;
};

MoosFile read_moos_file(const std::string& path);

// "<dir>/<stem>._moos" for "<dir>/<stem>.alog" when it exists; empty otherwise
std::string moos_file_beside(const std::string& alog_path);

// Differences between the mission file's datum and the session's, as messages; none when they agree
std::vector<std::string> check_datum(const MoosFile& moos, const Session& session,
                                     double tolerance_deg = 1e-5);

// pLogger's alog line, "<time> <key> <source> <value> " in columns of 15, 20 and 15; nullopt for a
// line that is not one (a continuation of a value with newlines in it)
struct AlogRecord
{
    double offset{0};
    std::string key;
    std::string source;
    std::string value;
};
std::optional<AlogRecord> parse_alog_record(const std::string& line);

// A pLogger .alog. Each entry has scheme MOOS_SCHEME, the variable name as `type`, the posting
// client as `group`, the value as `data` (strings byte for byte, newlines and binary included) and
// the time it was posted. pLogger writes in arrival order, so entries are released in time order
// once the newest seen is `reorder_window` later.
class AlogInput : public Input
{
  public:
    struct Options
    {
        std::string node;
        std::chrono::seconds reorder_window{60};
    };

    AlogInput(const std::string& path, Options options);

    std::optional<Entry> next() override;
    const google::protobuf::DescriptorPool* pool() const override { return nullptr; }

    // LOGSTART: the zero of the alog's time column
    goby::time::SystemClock::time_point start() const { return start_; }
    // entries that arrived more than reorder_window late, released at the last time out
    std::size_t late() const { return late_; }

  private:
    struct Queued
    {
        Entry entry;
        std::size_t index;
        bool operator>(const Queued& other) const
        {
            return entry.time != other.entry.time ? entry.time > other.entry.time
                                                  : index > other.index;
        }
    };

    void read_header();
    bool read_entry();
    void queue(AlogRecord record);

    std::string path_;
    Options options_;
    std::ifstream in_;
    std::optional<AlogRecord> record_;
    goby::time::SystemClock::time_point start_;
    std::priority_queue<Queued, std::vector<Queued>, std::greater<>> queue_;
    std::size_t index_{0};
    goby::time::SystemClock::time_point newest_;
    std::optional<goby::time::SystemClock::time_point> released_;
    std::size_t late_{0};
};

// The value as pLogger wrote it, without its separator: a double is written fixed, padded to 12
struct AlogValue
{
    bool is_double{false};
    double number{0};
    std::string text;
};
AlogValue parse_alog_value(std::string written);

std::unique_ptr<Input> make_alog_input(const InputSpec& spec);
} // namespace lamss::core::log_convert
