// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>

#include "goby/time/system_clock.h"

// Not goby::middleware::log::LogEntry: its version and index tables are process-wide, so it cannot
// read a version 2 log while writing a version 3 one.
namespace lamss::core::log_convert::goby_log
{
constexpr int current_version{3};
constexpr const char* file_descriptor_group{"goby::log::ProtobufFileDescriptor"};
constexpr const char* file_descriptor_type{"google.protobuf.FileDescriptorProto"};

struct Record
{
    int scheme{0};
    std::string group;
    std::string type;
    // only in version 3 and later
    std::optional<goby::time::SystemClock::time_point> time;
    std::string data;
    // byte offset of the record in the file
    std::uint64_t offset{0};
};

class Reader
{
  public:
    explicit Reader(const std::string& path);
    int version() const { return version_; }
    // the next data record (index records are consumed here); nullopt at the end of the file
    std::optional<Record> next();

  private:
    std::string path_;
    std::ifstream in_;
    int version_{0};
    std::map<int, std::map<std::uint16_t, std::string>> groups_;
    std::map<int, std::map<std::uint16_t, std::string>> types_;
};

class Writer
{
  public:
    explicit Writer(const std::string& path);
    void write(int scheme, const std::string& group, const std::string& type,
               goby::time::SystemClock::time_point time, const std::string& data);
    void close();

  private:
    void write_record(std::uint16_t scheme, std::uint16_t group_index, std::uint16_t type_index,
                      goby::time::SystemClock::time_point time, const std::string& data);
    std::uint16_t index(std::map<int, std::map<std::string, std::uint16_t>>& table,
                        std::uint16_t& next, bool is_group, int scheme, const std::string& name,
                        goby::time::SystemClock::time_point time);

    std::string path_;
    std::ofstream out_;
    std::map<int, std::map<std::string, std::uint16_t>> groups_;
    std::map<int, std::map<std::string, std::uint16_t>> types_;
    std::uint16_t next_group_{1};
    std::uint16_t next_type_{1};
};

} // namespace lamss::core::log_convert::goby_log
