// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

#include "input.h"

namespace lamss::core::log_convert
{
struct Options
{
    std::string era;
    std::string node;
    Session session;
    // without it the session starts at its first entry
    bool have_start{false};
    // each input's node and session are filled in from the above
    std::vector<InputSpec> inputs;
    std::string output;
    std::string summary;
    // empty: the installed rules
    std::vector<std::string> rules_dirs;
    std::vector<std::string> plugins;
    bool list_inputs{false};
};

struct Totals
{
    long in{0};
    long out{0};
    long dropped{0};
    long converted{0};
    long failures{0};
};

// Throws on what makes the output wrong (an index that does not pair, a rename whose types differ,
// an unknown converter); a converter that throws on one entry is counted as a failure instead.
Totals convert(const Options& options, std::ostream& log);
} // namespace lamss::core::log_convert
