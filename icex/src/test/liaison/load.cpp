// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Opens the plugin the way goby_liaison does (dlopen from GOBY_LIAISON_PLUGINS, then dlsym of
// goby3_liaison_load) and checks that loading it registers the [lamss.icex.acomms_config]
// extension of LiaisonConfig, which goby_liaison needs before it reads its configuration file.
// Calling goby3_liaison_load needs a Wt session and gobyd, so the mission test covers that.

#include <dlfcn.h>
#include <iostream>

#include <google/protobuf/descriptor.h>

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

int main()
{
    void* handle = dlopen(LAMSS_LIAISON_PLUGIN, RTLD_LAZY | RTLD_NODELETE);
    if (!handle)
        std::cerr << dlerror() << std::endl;
    CHECK(handle);
    CHECK(dlsym(handle, "goby3_liaison_load"));

    const auto* extension = google::protobuf::DescriptorPool::generated_pool()->FindExtensionByName(
        "lamss.icex.acomms_config");
    CHECK(extension);
    CHECK(extension->containing_type()->full_name() == "goby.apps.zeromq.protobuf.LiaisonConfig");
    CHECK(extension->number() == 1013);
    CHECK(extension->message_type()->full_name() == "lamss.icex.ICEXAcommsConfig");

    std::cout << "loaded " << LAMSS_LIAISON_PLUGIN << std::endl;
    return 0;
}
