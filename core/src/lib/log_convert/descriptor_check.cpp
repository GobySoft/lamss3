// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "descriptor_check.h"

#include <set>
#include <utility>

namespace lamss::core::log_convert
{
namespace
{
using google::protobuf::Descriptor;
using google::protobuf::EnumDescriptor;
using google::protobuf::FieldDescriptor;

const char* label(const FieldDescriptor* f)
{
    switch (f->label())
    {
        case FieldDescriptor::LABEL_OPTIONAL: return "optional";
        case FieldDescriptor::LABEL_REQUIRED: return "required";
        case FieldDescriptor::LABEL_REPEATED: return "repeated";
    }
    return "?";
}

void compare_enums(const EnumDescriptor* recorded, const EnumDescriptor* current,
                   const std::string& path, std::vector<std::string>& out)
{
    for (int i = 0; i < recorded->value_count(); ++i)
    {
        const auto* v = recorded->value(i);
        if (!current->FindValueByNumber(v->number()))
            out.push_back(path + ": enum value " + v->name() + " = " + std::to_string(v->number()) +
                          " is not in " + current->full_name());
    }
}

void compare(const Descriptor* recorded, const Descriptor* current, const std::string& path,
             std::set<std::pair<const Descriptor*, const Descriptor*>>& seen,
             std::vector<std::string>& out)
{
    if (!seen.insert({recorded, current}).second)
        return;
    for (int i = 0; i < recorded->field_count(); ++i)
    {
        const auto* r = recorded->field(i);
        const std::string field_path =
            path + "." + r->name() + " (" + std::to_string(r->number()) + ")";
        const auto* c = current->FindFieldByNumber(r->number());
        if (!c)
        {
            out.push_back(field_path + ": no field " + std::to_string(r->number()) + " in " +
                          current->full_name());
            continue;
        }
        if (c->type() != r->type())
        {
            out.push_back(field_path + ": " + r->type_name() + " is now " + c->type_name() + " (" +
                          c->name() + ")");
            continue;
        }
        if (c->label() != r->label() && !(r->label() == FieldDescriptor::LABEL_REQUIRED &&
                                          c->label() == FieldDescriptor::LABEL_OPTIONAL))
            out.push_back(field_path + ": " + label(r) + " is now " + label(c));
        if (r->is_packed() != c->is_packed() && r->is_repeated())
            out.push_back(field_path + ": packed encoding changed");
        if (r->type() == FieldDescriptor::TYPE_MESSAGE || r->type() == FieldDescriptor::TYPE_GROUP)
            compare(r->message_type(), c->message_type(), field_path, seen, out);
        else if (r->type() == FieldDescriptor::TYPE_ENUM)
            compare_enums(r->enum_type(), c->enum_type(), field_path, out);
    }
    for (int i = 0; i < current->field_count(); ++i)
    {
        const auto* c = current->field(i);
        if (c->is_required() && !recorded->FindFieldByNumber(c->number()))
            out.push_back(path + "." + c->name() + " (" + std::to_string(c->number()) +
                          "): required now, absent from the recording");
    }
}
} // namespace

std::vector<std::string> wire_differences(const Descriptor* recorded, const Descriptor* current)
{
    std::vector<std::string> out;
    std::set<std::pair<const Descriptor*, const Descriptor*>> seen;
    compare(recorded, current, current->full_name(), seen, out);
    return out;
}
} // namespace lamss::core::log_convert
