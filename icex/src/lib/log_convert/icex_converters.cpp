// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "icex_converters.h"

#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>

#include <boost/units/systems/si.hpp>
#include <dccl/option_extensions.pb.h>
#include <google/protobuf/dynamic_message.h>

#include "goby/acomms/protobuf/queue.pb.h"
#include "goby/middleware/marshalling/interface.h"
#include "goby/moos/protobuf/pAcommsHandler_config.pb.h"
#include "goby/util/geodesy.h"
#include "lamss/autonomy/deploy.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/icex/optimizer_data.pb.h"
#include "lamss/sonar/btr.pb.h"
#include "lamss/virtual_ocean/modem_sim.pb.h"

using google::protobuf::Descriptor;
using google::protobuf::FieldDescriptor;
using google::protobuf::Message;
using google::protobuf::Reflection;
using lamss::core::log_convert::Context;
using lamss::core::log_convert::Entry;

namespace
{
// One type from each library that compiles today's types, so that the linker keeps them all and
// their descriptors are in the generated pool
const Descriptor* const current_libraries[] = {
    lamss::core::LAMSS_STATUS::descriptor(), lamss::autonomy::LAMSS_DEPLOY::descriptor(),
    lamss::sonar::BTR::descriptor(), lamss::virtual_ocean::TransmitGroupVelocity::descriptor(),
    lamss::icex::ICEXOptimizerData::descriptor()};

const Descriptor* find_current(const std::string& type)
{
    (void)current_libraries;
    return google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(type);
}

const std::map<std::string, std::string>& type_names()
{
    static const std::map<std::string, std::string> names{
        {"LAMSS_STATUS", "lamss.core.LAMSS_STATUS"},
        {"LAMSS_STATUS_NMEA_BUOY", "lamss.core.LAMSS_STATUS_NMEA_BUOY"},
        {"LAMSS_STATUS_NMEA_SHIP", "lamss.core.LAMSS_STATUS_NMEA_SHIP"},
        {"LAMSS_ENVIRONMENT_UPDATE", "lamss.core.LAMSS_ENVIRONMENT_UPDATE"},
        {"VIEW_POINT", "lamss.core.VIEW_POINT"},
        {"VIEW_POLYGON", "lamss.core.VIEW_POLYGON"},
        {"VIEW_SEGLIST", "lamss.core.VIEW_SEGLIST"},
        {"lamss.protobuf.LegacyNodeReport", "lamss.core.LegacyNodeReport"},
        {"lamss.protobuf.NamedModemTransmission", "lamss.core.NamedModemTransmission"},
        {"lamss.protobuf.NamedModemRaw", "lamss.core.NamedModemRaw"},
        {"lamss.protobuf.ViewCircle", "lamss.core.ViewCircle"},
        {"LAMSS_DEPLOY", "lamss.autonomy.LAMSS_DEPLOY"},
        {"LAMSS_TRANSIT", "lamss.autonomy.LAMSS_TRANSIT"},
        {"LAMSS_STOVEPIPE", "lamss.autonomy.LAMSS_STOVEPIPE"},
        {"LAMSS_PROSECUTE", "lamss.autonomy.LAMSS_PROSECUTE"},
        {"LAMSS_CONTACT", "lamss.sonar.LAMSS_CONTACT"},
        {"LAMSS_TRACK", "lamss.sonar.LAMSS_TRACK"},
        {"LAMSS_PROCESSING", "lamss.sonar.LAMSS_PROCESSING"},
        {"lamss.protobuf.BTR", "lamss.sonar.BTR"},
        {"LAMSS_SIMULATE_TARGET", "lamss.virtual_ocean.LAMSS_SIMULATE_TARGET"},
        {"LAMSS_PINGER_COMMAND", "lamss.virtual_ocean.LAMSS_PINGER_COMMAND"},
        {"TransmitGroupVelocity", "lamss.virtual_ocean.TransmitGroupVelocity"},
        {"ObjFuncRequest", "netsim.protobuf.ObjFuncRequest"},
        {"ObjFuncResponse", "netsim.protobuf.ObjFuncResponse"},
        {"lamss.protobuf.ICEXOptimizerData", "lamss.icex.ICEXOptimizerData"},
        {"lamss.icex.protobuf.TrackingResult", "lamss.icex.TrackingResult"},
        {"lamss.icex.protobuf.TransmitSelection", "lamss.icex.TransmitSelection"},
        {"lamss.icex.protobuf.TransmitChangeNotification", "lamss.icex.TransmitChangeNotification"},
        {"lamss.icex.protobuf.VehicleTransmitSelection", "lamss.icex.VehicleTransmitSelection"},
        {"lamss.icex.protobuf.BeaconDepth", "lamss.icex.BeaconDepth"}};
    return names;
}

// From the (dccl.msg).id options of the descriptors embedded in the 2020 topside logs
const std::map<int, std::string>& recorded_dccl_ids()
{
    static const std::map<int, std::string> ids{
        {18, "LAMSS_DEPLOY"},
        {20, "LAMSS_STATUS"},
        {23, "LAMSS_CONTACT"},
        {55, "VIEW_POINT"},
        {56, "VIEW_POLYGON"},
        {57, "VIEW_SEGLIST"},
        {58, "LAMSS_ENVIRONMENT_UPDATE"},
        {62, "lamss.icex.protobuf.TrackingResult"},
        {5122, "lamss.protobuf.BTR"},
        {5127, "lamss.icex.protobuf.VehicleTransmitSelection"}};
    return ids;
}

struct LocalXY
{
    std::string x, y, lon, lat;
};

// Messages whose local x/y (metres from the datum) are longitude/latitude today
const std::map<std::string, std::vector<LocalXY>>& local_xy_fields()
{
    static const std::map<std::string, std::vector<LocalXY>> fields{
        {"lamss.core.LAMSS_STATUS", {{"nav_x", "nav_y", "nav_long", "nav_lat"}}},
        {"lamss.sonar.LAMSS_CONTACT", {{"nav_x", "nav_y", "nav_long", "nav_lat"}}},
        {"lamss.core.VIEW_POINT", {{"point_x", "point_y", "point_x", "point_y"}}},
        {"lamss.core.VIEW_POLYGON", {{"point_x", "point_y", "point_x", "point_y"}}},
        {"lamss.core.VIEW_SEGLIST", {{"point_x", "point_y", "point_x", "point_y"}}}};
    return fields;
}

struct CopyContext
{
    std::unique_ptr<goby::util::UTMGeodesy> geodesy;
};

void copy_by_name(const Message& src, Message* dst, const CopyContext& cc);

void copy_field(const Message& src, const FieldDescriptor* sf, Message* dst,
                const FieldDescriptor* df, const CopyContext& cc)
{
    const Reflection* sr = src.GetReflection();
    const Reflection* dr = dst->GetReflection();
    const int n = sf->is_repeated() ? sr->FieldSize(src, sf) : 1;
    for (int i = 0; i < n; ++i)
    {
        const bool rep = sf->is_repeated();
        switch (sf->cpp_type())
        {
#define LAMSS_COPY_SCALAR(CPPTYPE, Name)                                           \
    case FieldDescriptor::CPPTYPE:                                                 \
    {                                                                              \
        auto v = rep ? sr->GetRepeated##Name(src, sf, i) : sr->Get##Name(src, sf); \
        if (rep)                                                                   \
            dr->Add##Name(dst, df, v);                                             \
        else                                                                       \
            dr->Set##Name(dst, df, v);                                             \
        break;                                                                     \
    }
            LAMSS_COPY_SCALAR(CPPTYPE_INT32, Int32)
            LAMSS_COPY_SCALAR(CPPTYPE_INT64, Int64)
            LAMSS_COPY_SCALAR(CPPTYPE_UINT32, UInt32)
            LAMSS_COPY_SCALAR(CPPTYPE_UINT64, UInt64)
            LAMSS_COPY_SCALAR(CPPTYPE_DOUBLE, Double)
            LAMSS_COPY_SCALAR(CPPTYPE_FLOAT, Float)
            LAMSS_COPY_SCALAR(CPPTYPE_BOOL, Bool)
            LAMSS_COPY_SCALAR(CPPTYPE_STRING, String)
#undef LAMSS_COPY_SCALAR
            case FieldDescriptor::CPPTYPE_ENUM:
            {
                auto* sv = rep ? sr->GetRepeatedEnum(src, sf, i) : sr->GetEnum(src, sf);
                auto* dv = df->enum_type()->FindValueByName(sv->name());
                if (!dv)
                    dv = df->enum_type()->FindValueByNumber(sv->number());
                if (!dv)
                    break;
                if (rep)
                    dr->AddEnum(dst, df, dv);
                else
                    dr->SetEnum(dst, df, dv);
                break;
            }
            case FieldDescriptor::CPPTYPE_MESSAGE:
            {
                const Message& sm =
                    rep ? sr->GetRepeatedMessage(src, sf, i) : sr->GetMessage(src, sf);
                Message* dm = rep ? dr->AddMessage(dst, df) : dr->MutableMessage(dst, df);
                copy_by_name(sm, dm, cc);
                break;
            }
        }
    }
}

double field_value(const Message& m, const FieldDescriptor* f, int i)
{
    return f->is_repeated() ? m.GetReflection()->GetRepeatedDouble(m, f, i)
                            : m.GetReflection()->GetDouble(m, f);
}

void set_field_value(Message* m, const FieldDescriptor* f, int i, double v)
{
    if (f->is_repeated())
        m->GetReflection()->SetRepeatedDouble(m, f, i, v);
    else
        m->GetReflection()->SetDouble(m, f, v);
}

void local_xy_to_geo(const Message& src, Message* dst, const CopyContext& cc)
{
    auto it = local_xy_fields().find(dst->GetDescriptor()->full_name());
    if (!cc.geodesy || it == local_xy_fields().end())
        return;

    for (const auto& xy : it->second)
    {
        const auto* sx = src.GetDescriptor()->FindFieldByName(xy.x);
        const auto* sy = src.GetDescriptor()->FindFieldByName(xy.y);
        const auto* dlon = dst->GetDescriptor()->FindFieldByName(xy.lon);
        const auto* dlat = dst->GetDescriptor()->FindFieldByName(xy.lat);
        if (!sx || !sy || !dlon || !dlat || sx->cpp_type() != FieldDescriptor::CPPTYPE_DOUBLE ||
            sy->cpp_type() != FieldDescriptor::CPPTYPE_DOUBLE)
            continue;

        const auto* sr = src.GetReflection();
        const auto* dr = dst->GetReflection();
        int n = 1;
        if (sx->is_repeated())
        {
            n = std::min(sr->FieldSize(src, sx), sr->FieldSize(src, sy));
            dr->ClearField(dst, dlon);
            dr->ClearField(dst, dlat);
            for (int i = 0; i < n; ++i)
            {
                dr->AddDouble(dst, dlon, 0);
                dr->AddDouble(dst, dlat, 0);
            }
        }
        else if (!sr->HasField(src, sx) || !sr->HasField(src, sy))
        {
            continue;
        }

        for (int i = 0; i < n; ++i)
        {
            using boost::units::si::meters;
            auto geo = cc.geodesy->convert(goby::util::UTMGeodesy::XYPoint{
                field_value(src, sx, i) * meters, field_value(src, sy, i) * meters});
            set_field_value(dst, dlon, i, geo.lon.value());
            set_field_value(dst, dlat, i, geo.lat.value());
        }
    }
}

void copy_by_name(const Message& src, Message* dst, const CopyContext& cc)
{
    // Goby's own types kept their wire format, and the bytes carry extensions a copy by name would drop
    if (src.GetDescriptor()->full_name() == dst->GetDescriptor()->full_name())
    {
        dst->ParsePartialFromString(src.SerializePartialAsString());
        return;
    }

    std::vector<const FieldDescriptor*> fields;
    src.GetReflection()->ListFields(src, &fields);
    for (const auto* sf : fields)
    {
        if (sf->is_extension())
            continue;
        Message* target = dst;
        const auto* df = dst->GetDescriptor()->FindFieldByName(sf->name());
        // a flat "<Group>_<Name>" field that now lives in a "<Group>" submessage as "<Name>"
        if (const auto split = sf->name().find('_'); !df && split != std::string::npos)
        {
            const auto* group = dst->GetDescriptor()->FindFieldByName(sf->name().substr(0, split));
            if (group && !group->is_repeated() &&
                group->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE)
            {
                df = group->message_type()->FindFieldByName(sf->name().substr(split + 1));
                if (df)
                    target = dst->GetReflection()->MutableMessage(dst, group);
            }
        }
        if (!df || df->is_repeated() != sf->is_repeated() || df->cpp_type() != sf->cpp_type())
            continue;
        copy_field(src, sf, target, df, cc);
    }
    local_xy_to_geo(src, dst, cc);
}

std::unique_ptr<Message> parse_recorded(const Entry& in, const Context& ctx)
{
    if (!ctx.source_pool)
        throw std::runtime_error("no recorded descriptors for " + in.type);
    const Descriptor* desc = ctx.source_pool->FindMessageTypeByName(in.type);
    if (!desc)
        throw std::runtime_error("no recorded descriptor for " + in.type);

    static std::mutex mutex;
    static google::protobuf::DynamicMessageFactory factory;
    std::unique_ptr<Message> msg;
    {
        std::lock_guard<std::mutex> lock(mutex);
        msg.reset(factory.GetPrototype(desc)->New());
    }
    if (!msg->ParsePartialFromString(in.data))
        throw std::runtime_error("cannot parse recorded " + in.type);
    return msg;
}

std::unique_ptr<Message> new_current(const std::string& type)
{
    const Descriptor* desc = find_current(type);
    if (!desc)
        throw std::runtime_error("no compiled type " + type);
    return std::unique_ptr<Message>(
        google::protobuf::MessageFactory::generated_factory()->GetPrototype(desc)->New());
}

std::string arg(const Context& ctx, const std::string& key, const std::string& fallback = "")
{
    auto it = ctx.args.find(key);
    return it == ctx.args.end() ? fallback : it->second;
}

Entry output(const Entry& in, const Message& msg, const std::string& group)
{
    Entry out = in;
    out.scheme = goby::middleware::MarshallingScheme::PROTOBUF;
    out.group = group;
    out.type = msg.GetDescriptor()->full_name();
    out.data = msg.SerializePartialAsString();
    return out;
}

void require_initialized(const Message& msg)
{
    if (!msg.IsInitialized())
        throw std::runtime_error(msg.GetDescriptor()->full_name() +
                                 " is missing required fields: " + msg.InitializationErrorString());
}
} // namespace

std::string lamss::icex::log_convert::current_type_name(const std::string& recorded)
{
    auto it = type_names().find(recorded);
    return it == type_names().end() ? std::string() : it->second;
}

int lamss::icex::log_convert::current_dccl_id(int recorded_id)
{
    auto it = recorded_dccl_ids().find(recorded_id);
    if (it == recorded_dccl_ids().end())
        return 0;
    const Descriptor* desc = find_current(current_type_name(it->second));
    return desc ? desc->options().GetExtension(dccl::msg).id() : 0;
}

std::vector<lamss::icex::log_convert::Entry> lamss::icex::log_convert::retype(const Entry& in,
                                                                              const Context& ctx)
{
    const std::string type = arg(ctx, "type");
    if (type.empty())
        throw std::runtime_error("icex_retype needs args.type");

    auto src = parse_recorded(in, ctx);
    auto dst = new_current(type);

    CopyContext cc;
    if (arg(ctx, "local_xy", "geo") != "keep")
    {
        using boost::units::degree::degrees;
        cc.geodesy = std::make_unique<goby::util::UTMGeodesy>(goby::util::UTMGeodesy::LatLonPoint{
            ctx.session.datum_lat * degrees, ctx.session.datum_lon * degrees});
    }
    copy_by_name(*src, dst.get(), cc);
    require_initialized(*dst);
    return {output(in, *dst, arg(ctx, "group", in.group))};
}

std::vector<lamss::icex::log_convert::Entry>
lamss::icex::log_convert::acomms_config(const Entry& in, const Context& ctx)
{
    goby::apps::moos::protobuf::pAcommsHandlerConfig cfg;
    if (!cfg.ParsePartialFromString(in.data))
        throw std::runtime_error("cannot parse recorded " + in.type);

    auto rename = [](std::string* name)
    {
        auto current = current_type_name(*name);
        if (!current.empty())
            *name = current;
    };
    for (auto& entry : *cfg.mutable_queue_cfg()->mutable_message_entry())
        rename(entry.mutable_protobuf_name());
    for (auto& entry : *cfg.mutable_translator_entry()) rename(entry.mutable_protobuf_name());

    return {output(in, cfg, arg(ctx, "group", in.group))};
}

std::vector<lamss::icex::log_convert::Entry>
lamss::icex::log_convert::queue_size(const Entry& in, const Context& ctx)
{
    goby::acomms::protobuf::QueueSize size;
    if (!size.ParsePartialFromString(in.data))
        throw std::runtime_error("cannot parse recorded " + in.type);

    int id = current_dccl_id(size.dccl_id());
    if (id == 0)
        return {};
    size.set_dccl_id(id);
    return {output(in, size, arg(ctx, "group", in.group))};
}
