// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include <google/protobuf/descriptor.h>

namespace lamss::core::log_convert
{
// Where bytes written with `recorded` would not parse as the same values with `current`: a recorded
// field that is missing or has another type or label, a recorded enum value that is gone, or a
// required field the recording lacks. Field names may differ, as they do not reach the wire.
std::vector<std::string> wire_differences(const google::protobuf::Descriptor* recorded,
                                          const google::protobuf::Descriptor* current);
} // namespace lamss::core::log_convert
