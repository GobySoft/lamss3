// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Loads every lamss.icex DCCL message, with lamss.core's, into one codec and checks it against
// DCCL_IDS.md (see lamss_dccl_test.h). TrackingResult must still fit the 64-byte Micro-Modem frame
// with its two-byte ID, so it is filled to its largest and encoded.

#include "lamss/core/environment_update.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/core/status_topside.pb.h"
#include "lamss/core/view_point.pb.h"
#include "lamss/core/view_polygon.pb.h"
#include "lamss/core/view_seglist.pb.h"
#include "lamss/icex/icex_tracking.pb.h"
#include "lamss/icex/optimizer_data.pb.h"
#include "lamss_dccl_test.h"

int main()
{
    lamss::test::DCCLRegistryCheck check;
    LAMSS_CHECK(check.registry_valid());

    for (const auto* desc : {
             lamss::core::LAMSS_ENVIRONMENT_UPDATE::descriptor(),
             lamss::core::LAMSS_STATUS::descriptor(),
             lamss::core::LAMSS_STATUS_NMEA_SHIP::descriptor(),
             lamss::core::VIEW_POINT::descriptor(),
             lamss::core::VIEW_POLYGON::descriptor(),
             lamss::core::VIEW_SEGLIST::descriptor(),
             lamss::icex::TrackingResult::descriptor(),
             lamss::icex::VehicleTransmitSelection::descriptor(),
         })
        check.load_file(desc->file());
    LAMSS_CHECK(check.all_registered());
    LAMSS_CHECK(check.loaded_all_of("core"));
    LAMSS_CHECK(check.loaded_all_of("icex"));

    LAMSS_CHECK(check.codec().max_size(lamss::icex::TrackingResult::descriptor()) <= 64);

    // values from a TrackingResult the ICEX20 topside sent on 2020-03-10
    lamss::icex::TrackingResult result;
    result.set_vehicle_tx_time(1583819955);
    result.set_dest(4);
    auto* pos = result.mutable_vehicle_pos();
    pos->set_dx(-2.4);
    pos->set_x_stdev(5);
    pos->set_dy(5.2);
    pos->set_y_stdev(5);
    pos->set_corr_xy(0);
    result.mutable_hydrohole_pos()->set_x(-6);
    result.mutable_hydrohole_pos()->set_y(-136);
    result.mutable_hydrohole_drift()->set_heading(176.4);
    result.mutable_hydrohole_drift()->set_speed(0.02);
    for (auto [dx, dy] : {std::pair{1411, -371}, {468, 1561}, {-1376, 1123}, {-308, -1482}})
    {
        auto* modem = result.add_modem_pos();
        modem->set_dx(dx);
        modem->set_dy(dy);
    }
    result.set_rx_layer(lamss::icex::RECEIVE_SHALLOW);

    std::string bytes;
    check.codec().encode(&bytes, result);
    LAMSS_CHECK(bytes.size() <= 64);
    lamss::icex::TrackingResult decoded;
    check.codec().decode(bytes, &decoded);
    LAMSS_CHECK(decoded.modem_pos_size() == 4 && decoded.modem_pos(2).dx() == -1376);
    LAMSS_CHECK(decoded.vehicle_pos().dy() == 5.2);
    return 0;
}
