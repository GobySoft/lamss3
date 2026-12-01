// Copyright 2021-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "HydroMAN_LAMSS_Info.h"
#include "ColorParse.h"
#include "ReleaseInfo.h"
#include <cstdlib>
#include <iostream>

using namespace std;

//----------------------------------------------------------------
// Procedure: showSynopsis

void showSynopsis()
{
    blk("SYNOPSIS:                                                       ");
    blk("------------------------------------                            ");
    blk("  The iHydroMAN_LAMSS application connects the vehicle's MOOS   ");
    blk("  community to HydroMAN 3 through iHydroMAN_Gateway (TCP). It   ");
    blk("  sends the Bluefin frontseat's attitude, depth, altitude, GPS, ");
    blk("  DVL and propeller RPM, and track updates, and publishes       ");
    blk("  HydroMAN's navigation solution as HYDROMAN_NAV_DATA.          ");
}

//----------------------------------------------------------------
// Procedure: showHelpAndExit

void showHelpAndExit()
{
    blk("                                                                ");
    blu("=============================================================== ");
    blu("Usage: iHydroMAN_LAMSS file.moos [OPTIONS]                   ");
    blu("=============================================================== ");
    blk("                                                                ");
    showSynopsis();
    blk("                                                                ");
    blk("Options:                                                        ");
    mag("  --alias", "=<ProcessName>                                      ");
    blk("      Launch iHydroMAN_LAMSS with the given process name         ");
    blk("      rather than iHydroMAN_LAMSS.                           ");
    mag("  --example, -e                                                 ");
    blk("      Display example MOOS configuration block.                 ");
    mag("  --help, -h                                                    ");
    blk("      Display this help message.                                ");
    mag("  --interface, -i                                               ");
    blk("      Display MOOS publications and subscriptions.              ");
    mag("  --version,-v                                                  ");
    blk("      Display the release version of iHydroMAN_LAMSS.        ");
    blk("                                                                ");
    blk("Note: If argv[2] does not otherwise match a known option,       ");
    blk("      then it will be interpreted as a run alias. This is       ");
    blk("      to support pAntler launching conventions.                 ");
    blk("                                                                ");
    exit(0);
}

//----------------------------------------------------------------
// Procedure: showExampleConfigAndExit

void showExampleConfigAndExit()
{
    blk("                                                                ");
    blu("=============================================================== ");
    blu("iHydroMAN_LAMSS Example MOOS Configuration                   ");
    blu("=============================================================== ");
    blk("                                                                ");
    blk("ProcessConfig = iHydroMAN_LAMSS                              ");
    blk("{                                                               ");
    blk("  AppTick   = 4                                                 ");
    blk("  CommsTick = 4                                                 ");
    blk("                                                                ");
    blk("  hydroman_gateway_port = 9608   // iHydroMAN_Gateway tcp_port  ");
    blk("  hydroman_gateway_ip = 127.0.0.1                               ");
    blk("  actuator_id_main_propeller = 21                               ");
    blk("}                                                               ");
    blk("                                                                ");
    exit(0);
}

//----------------------------------------------------------------
// Procedure: showInterfaceAndExit

void showInterfaceAndExit()
{
    blk("                                                                ");
    blu("=============================================================== ");
    blu("iHydroMAN_LAMSS INTERFACE                                    ");
    blu("=============================================================== ");
    blk("                                                                ");
    showSynopsis();
    blk("                                                                ");
    blk("SUBSCRIPTIONS:                                                  ");
    blk("------------------------------------                            ");
    blk("  IFS_DATA_IN, IFS_RAW_IN       Bluefin frontseat data          ");
    blk("  HYDROMAN_ICEX_TRACK_UPDATE    lamss.hydroman.HydromanInternal ");
    blk("  VEHICLE_NAME, LAT_ORIGIN, LONG_ORIGIN                         ");
    blk("                                                                ");
    blk("PUBLICATIONS:                                                   ");
    blk("------------------------------------                            ");
    blk("  HYDROMAN_NAV_DATA             goby frontseat NodeStatus       ");
    blk("  NODE_REPORT_LOCAL             <name>_HM and vehicle_gt        ");
    blk("  HYDROMAN_IFS_X, HYDROMAN_IFS_Y  frontseat position            ");
    blk("  I_HYDROMAN_RAW_IN             each message from HydroMAN      ");
    blk("  any variable HydroMAN asks for with moos_publish              ");
    blk("                                                                ");
    exit(0);
}

//----------------------------------------------------------------
// Procedure: showReleaseInfoAndExit

void showReleaseInfoAndExit()
{
    showReleaseInfo("iHydroMAN_LAMSS", "gpl");
    exit(0);
}
