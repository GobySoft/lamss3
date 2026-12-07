// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include "plugins.h"

#include <dlfcn.h>

#include <filesystem>
#include <set>
#include <stdexcept>

namespace fs = std::filesystem;

namespace lamss::core::log_convert
{
namespace
{
using LoadFunction = void (*)(Registry&);

std::set<LoadFunction>& called()
{
    static std::set<LoadFunction> c;
    return c;
}

fs::path this_library_dir()
{
    Dl_info info{};
    if (dladdr(reinterpret_cast<void*>(&installed_rules_dir), &info) == 0 || !info.dli_fname)
        return {};
    return fs::absolute(info.dli_fname).parent_path();
}
} // namespace

std::string load_plugin(const std::string& name, Registry& registry)
{
    // RTLD_NODELETE: descriptors in the generated pool point into the library until exit
    const int flags = RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE;
    void* handle = dlopen(name.c_str(), flags);
    std::string error = handle ? "" : dlerror();
    std::string loaded = name;
    if (!handle && name.find('/') == std::string::npos)
    {
        const auto beside = (this_library_dir() / name).string();
        handle = dlopen(beside.c_str(), flags);
        if (handle)
            loaded = beside;
    }
    if (!handle)
        throw std::runtime_error("cannot load plugin " + name + ": " + error);

    // a library that only brings types finds a dependency's entry point here, hence `called`
    if (auto load = reinterpret_cast<LoadFunction>(dlsym(handle, "lamss_log_convert_load")))
    {
        if (called().insert(load).second)
            load(registry);
    }
    return loaded;
}

void load_core_converters(Registry& registry)
{
    if (called().insert(&lamss_log_convert_load).second)
        lamss_log_convert_load(registry);
}

std::string installed_rules_dir()
{
    return (this_library_dir().parent_path() / "share" / "lamss" / "log_convert").string();
}
} // namespace lamss::core::log_convert
