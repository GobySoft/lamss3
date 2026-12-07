// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <google/protobuf/descriptor.h>

#include "goby/time/system_clock.h"

namespace lamss::core::log_convert
{
// Entry::scheme of a MOOS variable read from an alog; not a Goby marshalling scheme. Rules call it MOOS.
constexpr int MOOS_SCHEME{-10};

// One recorded message: a Goby log entry, or a MOOS variable read from an alog (scheme MOOS).
struct Entry
{
    goby::time::SystemClock::time_point time;
    int scheme{0}; // goby::middleware::MarshallingScheme
    std::string group;
    // protobuf full name; the variable name for scheme MOOS
    std::string type;
    // serialized message; for scheme MOOS, the value as text
    std::string data;
    // MOOS only: true when the value is a double
    bool moos_double{false};
    double moos_double_value{0};
    // the node (community) the entry was recorded on, after renaming
    std::string node;
};

class Input
{
  public:
    virtual ~Input() = default;
    // entries in time order; nullopt at the end
    virtual std::optional<Entry> next() = 0;
    // descriptors for the recorded types (the log's embedded ones); nullptr for MOOS inputs
    virtual const google::protobuf::DescriptorPool* pool() const = 0;
};

struct Session
{
    std::string id;
    double datum_lat{0};
    double datum_lon{0};
    goby::time::SystemClock::time_point start;
};

struct Context
{
    Session session;
    // the source pool of the input the entry came from (nullptr for MOOS inputs)
    const google::protobuf::DescriptorPool* source_pool{nullptr};
    // rule arguments from the rule set (`args:` mapping), as text
    std::map<std::string, std::string> args;
};

// Returns the converted entries (none drops the input). Output types must be compiled into a
// library the converter has loaded, so their descriptors are in the generated pool.
using Converter = std::function<std::vector<Entry>(const Entry& in, const Context& ctx)>;

class Registry
{
  public:
    void add(const std::string& name, Converter converter);
    const Converter* find(const std::string& name) const;

  private:
    std::map<std::string, Converter> converters_;
};

Registry& registry();
} // namespace lamss::core::log_convert

// Each converter plugin library exports this; lamss_log_convert dlopens the libraries named by
// --plugin (and LAMSS_LOG_CONVERT_PLUGINS, colon separated) and calls it once.
extern "C"
{
    void lamss_log_convert_load(lamss::core::log_convert::Registry& registry);
}
