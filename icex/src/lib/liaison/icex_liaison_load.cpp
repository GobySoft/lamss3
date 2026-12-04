// Copyright 2020-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "liaison_icex.h"

#include "icex_liaison_load.h"

extern "C"
{
    std::vector<std::unique_ptr<goby::zeromq::LiaisonContainer>>
    goby3_liaison_load(const goby::apps::zeromq::protobuf::LiaisonConfig& cfg)
    {
        std::vector<std::unique_ptr<goby::zeromq::LiaisonContainer>> containers;
        containers.push_back(std::make_unique<lamss::icex::LiaisonICEXAcomms>(cfg));
        return containers;
    }
}
