// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <map>
#include <optional>
#include <regex>
#include <string>
#include <vector>

#include "log_convert.h"

namespace lamss::core::log_convert
{
struct Pattern
{
    std::string text;
    std::regex regex;
};

struct Rule
{
    // file:rule number, for messages
    std::string where;

    std::optional<int> scheme;
    std::optional<std::string> type;
    std::optional<Pattern> type_regex;
    std::optional<std::string> group;
    std::optional<Pattern> group_regex;

    enum class Action
    {
        keep,
        drop,
        rename,
        convert
    } action{Action::keep};
    // rename targets; may hold \1.. from type_regex / group_regex
    std::optional<std::string> new_type;
    std::optional<std::string> new_group;
    std::string converter_name;
    const Converter* converter{nullptr};
    std::map<std::string, std::string> args;
};

struct Outcome
{
    // nullptr: no rule matched, so the era's default applied
    const Rule* rule{nullptr};
    Rule::Action action{Rule::Action::keep};
    std::string type;
    std::string group;
};

class RuleSet
{
  public:
    // Loads <dir>/<era>/*.yml from each directory: core.yml first, then the others by name; a file
    // name found in more than one directory is taken from the first.
    static RuleSet load(const std::string& era, const std::vector<std::string>& dirs);

    const std::vector<std::string>& files() const { return files_; }
    const std::vector<std::string>& plugins() const { return plugins_; }
    const std::vector<Rule>& rules() const { return rules_; }

    // looks up each `convert:` name; throws naming the rules whose converter is not registered
    void resolve(const Registry& registry);

    Outcome apply(const Entry& entry) const;

  private:
    void add_file(const std::string& path, const std::string& era);

    std::vector<std::string> files_;
    std::vector<std::string> plugins_;
    std::vector<Rule> rules_;
    std::optional<bool> keep_goby_;
    std::optional<bool> keep_moos_;
};

int scheme_from_string(const std::string& s);
std::string scheme_to_string(int scheme);
} // namespace lamss::core::log_convert
