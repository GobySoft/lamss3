// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "rules.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <stdexcept>

#include <yaml-cpp/yaml.h>

#include "goby/middleware/marshalling/interface.h"

namespace fs = std::filesystem;

namespace lamss::core::log_convert
{
namespace
{
using goby::middleware::MarshallingScheme;

Pattern pattern(const std::string& text, const std::string& where)
{
    try
    {
        return {text, std::regex(text)};
    }
    catch (const std::regex_error& e)
    {
        throw std::runtime_error(where + ": bad regular expression '" + text + "': " + e.what());
    }
}

// \1..\9 from `m`
std::string expand(const std::string& replacement, const std::smatch* m)
{
    std::string out;
    for (std::size_t i = 0; i < replacement.size(); ++i)
    {
        const char c = replacement[i];
        if (c == '\\' && i + 1 < replacement.size() && std::isdigit(replacement[i + 1]))
        {
            const auto n = static_cast<std::size_t>(replacement[++i] - '0');
            if (m && n < m->size())
                out += (*m)[n].str();
        }
        else
        {
            out += c;
        }
    }
    return out;
}

bool keep_value(const YAML::Node& n, const std::string& where)
{
    const auto v = n.as<std::string>();
    if (v == "keep")
        return true;
    if (v == "drop")
        return false;
    throw std::runtime_error(where + ": default must be keep or drop, not '" + v + "'");
}

std::string as_text(const YAML::Node& n)
{
    if (n.IsScalar())
        return n.as<std::string>();
    YAML::Emitter e;
    e << YAML::Flow << n;
    return e.c_str();
}
} // namespace

int scheme_from_string(const std::string& s)
{
    if (s == "MOOS")
        return MOOS_SCHEME;
    if (s == "PROTOBUF")
        return MarshallingScheme::PROTOBUF;
    if (s == "DCCL")
        return MarshallingScheme::DCCL;
    if (s == "CSTR")
        return MarshallingScheme::CSTR;
    try
    {
        std::size_t used = 0;
        const int n = std::stoi(s, &used);
        if (used == s.size())
            return n;
    }
    catch (const std::exception&)
    {
    }
    throw std::runtime_error("unknown scheme '" + s + "' (PROTOBUF, DCCL, CSTR, MOOS, any)");
}

std::string scheme_to_string(int scheme)
{
    if (scheme == MOOS_SCHEME)
        return "MOOS";
    return MarshallingScheme::to_string(scheme);
}

RuleSet RuleSet::load(const std::string& era, const std::vector<std::string>& dirs)
{
    std::map<std::string, std::string> by_name;
    for (const auto& dir : dirs)
    {
        const fs::path era_dir = fs::path(dir) / era;
        if (!fs::is_directory(era_dir))
            continue;
        for (const auto& f : fs::directory_iterator(era_dir))
        {
            if (f.path().extension() == ".yml" && !by_name.count(f.path().filename()))
                by_name[f.path().filename()] = f.path().string();
        }
    }
    if (by_name.empty())
    {
        std::string searched;
        for (const auto& d : dirs) searched += " " + d;
        throw std::runtime_error("no rules for era '" + era + "' (looked for <dir>/" + era +
                                 "/*.yml in:" + searched + ")");
    }

    std::vector<std::string> order;
    if (by_name.count("core.yml"))
        order.push_back(by_name["core.yml"]);
    for (const auto& [name, path] : by_name)
        if (name != "core.yml")
            order.push_back(path);

    RuleSet set;
    for (const auto& path : order) set.add_file(path, era);
    return set;
}

void RuleSet::add_file(const std::string& path, const std::string& era)
{
    YAML::Node doc;
    try
    {
        doc = YAML::LoadFile(path);
    }
    catch (const YAML::Exception& e)
    {
        throw std::runtime_error(path + ": " + e.what());
    }
    files_.push_back(path);

    static const std::set<std::string> top_keys{"era", "plugins", "rules", "default"};
    for (const auto& kv : doc)
        if (!top_keys.count(kv.first.as<std::string>()))
            throw std::runtime_error(path + ": unknown key '" + kv.first.as<std::string>() + "'");

    if (!doc["era"] || doc["era"].as<std::string>() != era)
        throw std::runtime_error(path + ": era must be '" + era + "'");

    for (const auto& p : doc["plugins"])
    {
        const auto name = p.as<std::string>();
        if (std::find(plugins_.begin(), plugins_.end(), name) == plugins_.end())
            plugins_.push_back(name);
    }

    if (const auto d = doc["default"])
    {
        for (const auto& kv : d)
        {
            const auto key = kv.first.as<std::string>();
            const auto where = path + ": default";
            if (key == "goby")
            {
                if (!keep_goby_)
                    keep_goby_ = keep_value(kv.second, where);
            }
            else if (key == "moos")
            {
                if (!keep_moos_)
                    keep_moos_ = keep_value(kv.second, where);
            }
            else
            {
                throw std::runtime_error(where + ": unknown key '" + key + "' (goby, moos)");
            }
        }
    }

    int number = 0;
    for (const auto& r : doc["rules"])
    {
        Rule rule;
        rule.where = path + ": rule " + std::to_string(++number);
        static const std::set<std::string> rule_keys{"match", "drop",    "keep", "type",
                                                     "group", "convert", "args"};
        for (const auto& kv : r)
            if (!rule_keys.count(kv.first.as<std::string>()))
                throw std::runtime_error(rule.where + ": unknown key '" +
                                         kv.first.as<std::string>() + "'");

        const auto match = r["match"];
        if (!match || !match.IsMap() || match.size() == 0)
            throw std::runtime_error(rule.where + ": needs a match mapping");
        for (const auto& kv : match)
        {
            const auto key = kv.first.as<std::string>();
            const auto value = kv.second.as<std::string>();
            if (key == "scheme")
            {
                if (value != "any")
                {
                    try
                    {
                        rule.scheme = scheme_from_string(value);
                    }
                    catch (const std::exception& e)
                    {
                        throw std::runtime_error(rule.where + ": " + e.what());
                    }
                }
            }
            else if (key == "type")
                rule.type = value;
            else if (key == "type_regex")
                rule.type_regex = pattern(value, rule.where);
            else if (key == "group")
                rule.group = value;
            else if (key == "group_regex")
                rule.group_regex = pattern(value, rule.where);
            else
                throw std::runtime_error(rule.where + ": unknown match key '" + key +
                                         "' (scheme, type, type_regex, group, group_regex)");
        }

        const bool drop = r["drop"] && r["drop"].as<bool>();
        const bool keep = r["keep"] && r["keep"].as<bool>();
        const bool convert = static_cast<bool>(r["convert"]);
        const bool rename = r["type"] || r["group"];
        if (drop + keep + convert + rename != 1)
            throw std::runtime_error(rule.where +
                                     ": needs exactly one of drop, keep, convert, or a type and/or "
                                     "group rename");
        if (r["args"] && !convert)
            throw std::runtime_error(rule.where + ": args are only for convert");

        if (drop)
            rule.action = Rule::Action::drop;
        else if (keep)
            rule.action = Rule::Action::keep;
        else if (convert)
        {
            rule.action = Rule::Action::convert;
            rule.converter_name = r["convert"].as<std::string>();
            for (const auto& kv : r["args"])
                rule.args[kv.first.as<std::string>()] = as_text(kv.second);
        }
        else
        {
            rule.action = Rule::Action::rename;
            if (r["type"])
                rule.new_type = r["type"].as<std::string>();
            if (r["group"])
                rule.new_group = r["group"].as<std::string>();
        }
        rules_.push_back(std::move(rule));
    }
}

void RuleSet::resolve(const Registry& registry)
{
    std::string missing;
    for (auto& rule : rules_)
    {
        if (rule.action != Rule::Action::convert)
            continue;
        rule.converter = registry.find(rule.converter_name);
        if (!rule.converter)
            missing += "\n  " + rule.where + ": " + rule.converter_name;
    }
    if (!missing.empty())
        throw std::runtime_error("converters not registered by any loaded plugin:" + missing);
}

Outcome RuleSet::apply(const Entry& entry) const
{
    for (const auto& rule : rules_)
    {
        if (rule.scheme && *rule.scheme != entry.scheme)
            continue;
        if (rule.type && *rule.type != entry.type)
            continue;
        if (rule.group && *rule.group != entry.group)
            continue;
        std::smatch type_match, group_match;
        if (rule.type_regex && !std::regex_match(entry.type, type_match, rule.type_regex->regex))
            continue;
        if (rule.group_regex &&
            !std::regex_match(entry.group, group_match, rule.group_regex->regex))
            continue;

        Outcome o{&rule, rule.action, entry.type, entry.group};
        if (rule.new_type)
            o.type = expand(*rule.new_type, rule.type_regex ? &type_match : nullptr);
        if (rule.new_group)
            o.group = expand(*rule.new_group, rule.group_regex ? &group_match : nullptr);
        return o;
    }

    const bool keep =
        entry.scheme == MOOS_SCHEME ? keep_moos_.value_or(false) : keep_goby_.value_or(true);
    return {nullptr, keep ? Rule::Action::keep : Rule::Action::drop, entry.type, entry.group};
}
} // namespace lamss::core::log_convert
