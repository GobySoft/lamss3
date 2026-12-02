// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LAMSS_ICEX_LIAISON_LOAD_H
#define LAMSS_ICEX_LIAISON_LOAD_H

#include <memory>
#include <vector>

#include "goby/zeromq/liaison/liaison_container.h"

extern "C"
{
    std::vector<std::unique_ptr<goby::zeromq::LiaisonContainer>>
    goby3_liaison_load(const goby::apps::zeromq::protobuf::LiaisonConfig& cfg);
}

#endif
