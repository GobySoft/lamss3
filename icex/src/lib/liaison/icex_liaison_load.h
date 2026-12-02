// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef MOOSLIAISONLOAD20200303H
#define MOOSLIAISONLOAD20200303H

#include <vector>

#include "goby/zeromq/liaison/liaison_container.h"

extern "C"
{
    std::vector<goby::zeromq::LiaisonContainer*>
    goby3_liaison_load(const goby::apps::zeromq::protobuf::LiaisonConfig& cfg);
}

#endif
