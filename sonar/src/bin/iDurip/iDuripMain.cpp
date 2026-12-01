// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include <signal.h>

#include "iDurip.h"

int main(int argc, char* argv[])
{
    // Block all signals for background threads (CMOOSClient, etc.)
    sigset_t new_mask;
    sigfillset(&new_mask);
    pthread_sigmask(SIG_BLOCK, &new_mask, 0);

    return goby::moos::run<CiDurip>(argc, argv);
}
