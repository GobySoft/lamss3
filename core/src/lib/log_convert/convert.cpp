// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "convert.h"

#include <ctime>
#include <fstream>
#include <iomanip>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>

#include <google/protobuf/descriptor.pb.h>

#include "goby/middleware/marshalling/interface.h"
#include "goby/util/thirdparty/nlohmann/json.hpp"

#include "descriptor_check.h"
#include "goby_log.h"
#include "plugins.h"
#include "rules.h"

namespace lamss::core::log_convert
{
namespace
{
using goby::middleware::MarshallingScheme;
using google::protobuf::Descriptor;
using google::protobuf::DescriptorPool;
using google::protobuf::FieldDescriptor;
using google::protobuf::FileDescriptor;
using json = nlohmann::json;
using TimePoint = goby::time::SystemClock::time_point;

bool is_protobuf(int scheme)
{
    return scheme == MarshallingScheme::PROTOBUF || scheme == MarshallingScheme::DCCL;
}

std::string iso(TimePoint t)
{
    const auto us =
        std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count();
    std::time_t s = us / 1000000;
    std::tm tm{};
    gmtime_r(&s, &tm);
    std::ostringstream os;
    os << std::put_time(&tm, "%Y-%m-%dT%H:%M:%S") << "." << std::setw(6) << std::setfill('0')
       << us % 1000000 << "Z";
    return os.str();
}

class SilentErrors : public google::protobuf::DescriptorPool::ErrorCollector
{
    void AddError(const std::string&, const std::string&, const google::protobuf::Message*,
                  ErrorLocation, const std::string&) override
    {
    }
};

struct Key
{
    int scheme;
    std::string group;
    std::string type;
    bool operator<(const Key& o) const
    {
        return std::tie(scheme, group, type) < std::tie(o.scheme, o.group, o.type);
    }
};

Key key(const Entry& e) { return {e.scheme, e.group, e.type}; }

json counts(const std::map<Key, long>& m)
{
    json a = json::array();
    for (const auto& [k, n] : m)
        a.push_back({{"scheme", scheme_to_string(k.scheme)},
                     {"group", k.group},
                     {"type", k.type},
                     {"count", n}});
    return a;
}

// A version 3 log with the descriptors of each protobuf type before its first entry, as goby_logger
// writes them: from the generated pool (today's types, and those the plugins bring), else from the
// recording's own.
class OutputLog
{
  public:
    explicit OutputLog(const std::string& path) : writer_(path) {}

    void write(const Entry& e, const DescriptorPool* source)
    {
        if (e.scheme == MOOS_SCHEME)
            throw std::runtime_error("a MOOS variable is written only through a convert rule");
        if (is_protobuf(e.scheme))
            describe(e.type, source, e.time);
        writer_.write(e.scheme, e.group, e.type, e.time, e.data);
    }

    void close() { writer_.close(); }
    const std::set<std::string>& conflicts() const { return conflicts_; }
    const std::set<std::string>& undescribed() const { return undescribed_; }
    const std::set<std::string>& left_out() const { return left_out_; }

  private:
    void describe(const std::string& type, const DescriptorPool* source, TimePoint time)
    {
        if (!described_.insert(type).second)
            return;
        const DescriptorPool* pool = DescriptorPool::generated_pool();
        const Descriptor* d = pool->FindMessageTypeByName(type);
        if (!d && source)
        {
            pool = source;
            d = source->FindMessageTypeByName(type);
        }
        if (!d)
        {
            undescribed_.insert(type);
            return;
        }
        add_type(d, pool, time);
    }

    void add_type(const Descriptor* d, const DescriptorPool* pool, TimePoint time)
    {
        if (!types_.insert(d).second)
            return;
        add_file(d->file(), time);
        std::vector<const FieldDescriptor*> extensions;
        pool->FindAllExtensions(d, &extensions);
        for (const auto* x : extensions) add_file(x->file(), time);
        for (int i = 0; i < d->field_count(); ++i)
            if (d->field(i)->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE)
                add_type(d->field(i)->message_type(), pool, time);
    }

    void add_file(const FileDescriptor* f, TimePoint time)
    {
        if (!files_.insert(f).second)
            return;
        for (int i = 0; i < f->dependency_count(); ++i) add_file(f->dependency(i), time);
        google::protobuf::FileDescriptorProto proto;
        f->CopyTo(&proto);
        const auto bytes = proto.SerializeAsString();
        auto it = written_.find(f->name());
        if (it != written_.end())
        {
            if (it->second != bytes)
                conflicts_.insert(f->name());
            return;
        }
        // a reader loads every descriptor into one pool, so leave out what would not load there
        SilentErrors errors;
        if (!readers_pool_.BuildFileCollectingErrors(proto, &errors))
        {
            left_out_.insert(f->name());
            return;
        }
        written_.emplace(f->name(), bytes);
        writer_.write(MarshallingScheme::PROTOBUF, goby_log::file_descriptor_group,
                      goby_log::file_descriptor_type, time, bytes);
    }

    goby_log::Writer writer_;
    std::set<std::string> described_;
    std::set<const Descriptor*> types_;
    std::set<const FileDescriptor*> files_;
    std::map<std::string, std::string> written_;
    google::protobuf::DescriptorPool readers_pool_;
    std::set<std::string> conflicts_;
    std::set<std::string> left_out_;
    std::set<std::string> undescribed_;
};

struct Source
{
    InputSpec spec;
    std::unique_ptr<Input> input;
    std::optional<Entry> next;
    long entries{0};
};

struct Failure
{
    long count{0};
    std::string first;
};

class Conversion
{
  public:
    Conversion(const Options& options, std::ostream& log) : options_(options), log_(log) {}

    Totals run()
    {
        auto& reg = registry();
        load_core_converters(reg);
        std::vector<std::string> plugin_names = options_.plugins;
        const auto dirs =
            options_.rules_dirs.empty() ? std::vector<std::string>{installed_rules_dir()}
                                        : options_.rules_dirs;
        rules_ = RuleSet::load(options_.era, dirs);
        for (const auto& p : rules_.plugins()) plugin_names.push_back(p);
        for (const auto& p : plugin_names)
        {
            const auto loaded = load_plugin(p, reg);
            if (std::find(plugins_.begin(), plugins_.end(), loaded) == plugins_.end())
                plugins_.push_back(loaded);
        }
        rules_.resolve(reg);

        for (auto spec : options_.inputs)
        {
            spec.node = options_.node;
            spec.session = options_.session;
            Source s{spec, open_input(spec), std::nullopt, 0};
            sources_.push_back(std::move(s));
        }
        for (auto& s : sources_) advance(s);

        session_ = options_.session;
        if (!options_.have_start)
        {
            if (auto* first = peek())
                session_.start = first->next->time;
        }

        OutputLog out(options_.output);
        while (auto* s = peek())
        {
            Entry e = std::move(*s->next);
            const DescriptorPool* pool = s->input->pool();
            advance(*s);
            process(e, pool, out);
        }
        out.close();

        if (!options_.summary.empty())
            write_summary(out);
        log_ << "lamss_log_convert: " << options_.output << ": " << totals_.in << " entries in, "
             << totals_.out << " out (" << totals_.dropped << " dropped, " << renamed_
             << " renamed, " << totals_.converted << " converted), " << totals_.failures
             << " failures" << std::endl;
        for (const auto& [k, f] : failures_)
            log_ << "  failed " << f.count << "x " << k.group << " " << k.type << ": " << f.first
                 << std::endl;
        if (!out.undescribed().empty() || !out.left_out().empty())
            log_ << "  no descriptor for " << out.undescribed().size() << " type(s), "
                 << out.left_out().size()
                 << " descriptor file(s) left out as they conflict with today's; see the summary"
                 << std::endl;
        return totals_;
    }

  private:
    void advance(Source& s)
    {
        s.next = s.input->next();
        if (s.next)
            ++s.entries;
    }

    Source* peek()
    {
        Source* best = nullptr;
        for (auto& s : sources_)
            if (s.next && (!best || s.next->time < best->next->time))
                best = &s;
        return best;
    }

    void process(const Entry& e, const DescriptorPool* pool, OutputLog& out)
    {
        ++totals_.in;
        ++in_[key(e)];
        if (!first_ || e.time < *first_)
            first_ = e.time;
        if (!last_ || e.time > *last_)
            last_ = e.time;

        const auto o = rules_.apply(e);
        switch (o.action)
        {
            case Rule::Action::drop:
                ++totals_.dropped;
                ++dropped_[key(e)];
                return;

            case Rule::Action::keep:
            case Rule::Action::rename:
            {
                if (is_protobuf(e.scheme))
                    check_types(e.type, o.type, pool, o.rule);
                Entry renamed = e;
                renamed.type = o.type;
                renamed.group = o.group;
                if (o.action == Rule::Action::rename)
                    ++renamed_;
                emit(e, renamed, pool, out);
                return;
            }

            case Rule::Action::convert:
            {
                Context ctx{session_, pool, o.rule->args};
                std::vector<Entry> converted;
                try
                {
                    converted = (*o.rule->converter)(e, ctx);
                }
                catch (const std::exception& ex)
                {
                    fail(e, o.rule->converter_name + ": " + ex.what());
                    return;
                }
                ++totals_.converted;
                auto& c = converted_[{o.rule->converter_name, e.group, e.type}];
                ++c.first;
                c.second += converted.size();
                for (const auto& x : converted) emit(e, x, nullptr, out);
                return;
            }
        }
    }

    void emit(const Entry& from, const Entry& e, const DescriptorPool* pool, OutputLog& out)
    {
        try
        {
            out.write(e, pool);
        }
        catch (const std::exception& ex)
        {
            fail(from, ex.what());
            return;
        }
        ++totals_.out;
        ++out_[key(e)];
    }

    void fail(const Entry& e, const std::string& what)
    {
        ++totals_.failures;
        auto& f = failures_[key(e)];
        if (f.count++ == 0)
            f.first = what;
    }

    // bytes are written unchanged under `current`, so they must parse the same as with `recorded`
    void check_types(const std::string& recorded, const std::string& current,
                     const DescriptorPool* pool, const Rule* rule)
    {
        if (!checked_.insert({recorded, current}).second)
            return;
        const auto* now = DescriptorPool::generated_pool()->FindMessageTypeByName(current);
        const auto* then = pool ? pool->FindMessageTypeByName(recorded) : nullptr;
        const bool renamed = recorded != current;
        const std::string where = rule ? rule->where + ": " : "";
        if (!now)
        {
            if (renamed)
                throw std::runtime_error(where + recorded + " -> " + current + ": " + current +
                                         " is not in any loaded library (add it with --plugin)");
            return;
        }
        if (!then)
        {
            if (renamed)
                throw std::runtime_error(where + recorded + " -> " + current + ": the recording has no descriptor for " + recorded);
            return;
        }
        const auto diffs = wire_differences(then, now);
        if (diffs.empty())
            return;
        std::string msg = where + (renamed ? recorded + " -> " + current
                                           : recorded + " (kept, and compiled in today with another definition)") +
                          ": the recorded bytes would not parse as today's type:";
        for (const auto& d : diffs) msg += "\n  " + d;
        throw std::runtime_error(msg);
    }

    void write_summary(const OutputLog& out)
    {
        json j;
        j["era"] = options_.era;
        j["node"] = options_.node;
        j["session"] = options_.session.id;
        j["datum"] = {{"lat", options_.session.datum_lat}, {"lon", options_.session.datum_lon}};
        j["start"] = iso(session_.start);
        j["output"] = options_.output;
        j["rules"] = rules_.files();
        j["plugins"] = plugins_;
        j["inputs"] = json::array();
        for (const auto& s : sources_)
            j["inputs"].push_back({{"path", s.spec.path},
                                   {"index", s.spec.index},
                                   {"entries", s.entries}});
        if (first_)
        {
            j["first"] = iso(*first_);
            j["last"] = iso(*last_);
        }
        j["totals"] = {{"in", totals_.in},
                       {"out", totals_.out},
                       {"dropped", totals_.dropped},
                       {"renamed", renamed_},
                       {"converted", totals_.converted},
                       {"failures", totals_.failures}};
        j["in"] = counts(in_);
        j["out"] = counts(out_);
        j["dropped"] = counts(dropped_);
        j["converted"] = json::array();
        for (const auto& [k, n] : converted_)
            j["converted"].push_back({{"converter", std::get<0>(k)},
                                      {"group", std::get<1>(k)},
                                      {"type", std::get<2>(k)},
                                      {"in", n.first},
                                      {"out", n.second}});
        j["failures"] = json::array();
        for (const auto& [k, f] : failures_)
            j["failures"].push_back({{"scheme", scheme_to_string(k.scheme)},
                                     {"group", k.group},
                                     {"type", k.type},
                                     {"count", f.count},
                                     {"first_error", f.first}});
        j["descriptor_conflicts"] = out.conflicts();
        j["undescribed_types"] = out.undescribed();
        j["descriptors_left_out"] = out.left_out();

        std::ofstream f(options_.summary);
        f << j.dump(2) << "\n";
        if (!f)
            throw std::runtime_error(options_.summary + ": write failed");
    }

    const Options& options_;
    std::ostream& log_;
    RuleSet rules_;
    std::vector<std::string> plugins_;
    std::vector<Source> sources_;
    Session session_;
    Totals totals_;
    long renamed_{0};
    std::optional<TimePoint> first_, last_;
    std::map<Key, long> in_, out_, dropped_;
    std::map<std::tuple<std::string, std::string, std::string>, std::pair<long, long>> converted_;
    std::map<Key, Failure> failures_;
    std::set<std::pair<std::string, std::string>> checked_;
};
} // namespace

Totals convert(const Options& options, std::ostream& log)
{
    return Conversion(options, log).run();
}
} // namespace lamss::core::log_convert
