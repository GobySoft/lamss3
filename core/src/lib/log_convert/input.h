// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "log_convert.h"

namespace lamss::core::log_convert
{
struct InputSpec
{
    std::string path;
    // goby_logger_<start>.txt for a version 2 .goby log; empty otherwise
    std::string index;
    std::string node;
    Session session;
};

using InputMaker = std::function<std::unique_ptr<Input>(const InputSpec&)>;

// by file extension, with the dot: ".goby"
void register_input(const std::string& extension, InputMaker maker);
std::unique_ptr<Input> open_input(const InputSpec& spec);
std::vector<std::string> input_extensions();

// Registers at load time: `static InputRegistration alog{".alog", make_alog_input};`
struct InputRegistration
{
    InputRegistration(const std::string& extension, InputMaker maker)
    {
        register_input(extension, std::move(maker));
    }
};

std::unique_ptr<Input> make_goby_input(const InputSpec& spec);
} // namespace lamss::core::log_convert
