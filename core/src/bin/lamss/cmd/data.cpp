// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdlib>

#include "command.h"
#include "process.h"
#include "repo.h"

namespace
{
using namespace lamss::tool;

int run_data(const Args& args)
{
    Repo repo(find_root());
    setenv("LAMSS_ROOT", repo.root().c_str(), 1);
    setenv("LAMSS_PREFIX", repo.prefix().c_str(), 1);
    // the checkout's own sources, so this works without `lamss build`
    const auto python = (repo.root() / "core" / "src" / "python").string();
    const char* current = std::getenv("PYTHONPATH");
    setenv("PYTHONPATH", (current && *current ? python + ":" + current : python).c_str(), 1);
    setenv("PYTHONPYCACHEPREFIX", (repo.build_dir() / "pycache").c_str(), 0);

    Argv command{"python3", "-m", "lamss.data"};
    for (const auto& arg : args.values("args")) command.push_back(arg);
    exec_process(command);
}
} // namespace

lamss::tool::Command lamss::tool::data_command()
{
    Command data{"data",
                 {},
                 "Scrub, verify and publish cruise logs to the lamss-cruise-data bucket (`lamss data --help`)",
                 {},
                 {{"args", "Passed to python3 -m lamss.data", false, true}},
                 {},
                 run_data};
    data.passthrough = true;
    return data;
}
