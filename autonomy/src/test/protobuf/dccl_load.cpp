// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Loads every lamss.autonomy DCCL message, with lamss.core's, into one codec and checks it against
// DCCL_IDS.md (see lamss_dccl_test.h), then round-trips LAMSS_DEPLOY to check the encoding end to end:
// each Deploy_Mode sends the fields it uses and drops (dynamic_conditions omit_if) the rest.

#include "lamss/autonomy/deploy.pb.h"
#include "lamss/autonomy/prosecute.pb.h"
#include "lamss/autonomy/stovepipe.pb.h"
#include "lamss/autonomy/transit.pb.h"
#include "lamss/core/environment_update.pb.h"
#include "lamss/core/status.pb.h"
#include "lamss/core/status_topside.pb.h"
#include "lamss/core/view_point.pb.h"
#include "lamss/core/view_polygon.pb.h"
#include "lamss/core/view_seglist.pb.h"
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
             lamss::autonomy::LAMSS_DEPLOY::descriptor(),
             lamss::autonomy::LAMSS_PROSECUTE::descriptor(),
             lamss::autonomy::LAMSS_STOVEPIPE::descriptor(),
             lamss::autonomy::LAMSS_TRANSIT::descriptor(),
         })
        check.load_file(desc->file());
    LAMSS_CHECK(check.all_registered());
    LAMSS_CHECK(check.loaded_all_of("core"));
    LAMSS_CHECK(check.loaded_all_of("autonomy"));

    using lamss::autonomy::LAMSS_DEPLOY;
    // every field set, so that what arrives is what the mode keeps
    auto full = [](LAMSS_DEPLOY::Deploy_ModeEnum mode, LAMSS_DEPLOY::Depth_ModeEnum depth_mode)
    {
        LAMSS_DEPLOY deploy;
        deploy.set_deploy_mode(mode);
        deploy.set_depth_mode(depth_mode);
        deploy.mutable_sonar()->set_control(LAMSS_DEPLOY::SonarParams::SONAR_CONTROL_ON);
        deploy.set_deploy_latitude(42.36);
        deploy.set_deploy_longitude(-71.09);
        deploy.set_deploy_speed(1.2);
        deploy.set_deploy_upper_depth(11);
        deploy.set_deploy_lower_depth(33);
        deploy.set_deploy_altitude(7);
        deploy.mutable_loiter()->set_radius(150);
        deploy.mutable_loiter()->set_segments(8);
        deploy.mutable_survey()->set_heading(45);
        deploy.mutable_survey()->set_length(600);
        deploy.mutable_survey()->set_width(120);
        deploy.mutable_survey()->set_period(210);
        deploy.set_clockwise(false);
        deploy.set_collaborator(LAMSS_DEPLOY::unicorn);
        deploy.set_gps_interval(600);
        deploy.set_deploy_duration(3600);
        deploy.set_homing_enabled(true);
        deploy.set_auto_prosecute(true);
        return deploy;
    };
    auto round_trip = [&check](const LAMSS_DEPLOY& deploy)
    {
        std::string bytes;
        check.codec().encode(&bytes, deploy);
        LAMSS_DEPLOY decoded;
        check.codec().decode(bytes, &decoded);
        return decoded;
    };

    auto loiter =
        round_trip(full(LAMSS_DEPLOY::DEPLOY_MODE_LOITER, LAMSS_DEPLOY::DEPTH_MODE_SINGLE));
    LAMSS_CHECK(loiter.deploy_latitude() == 42.36 && loiter.deploy_longitude() == -71.09);
    LAMSS_CHECK(loiter.loiter().radius() == 150 && loiter.loiter().segments() == 8 &&
                !loiter.clockwise());
    LAMSS_CHECK(loiter.deploy_upper_depth() == 11 && loiter.deploy_speed() == 1.2);
    LAMSS_CHECK(!loiter.has_survey() && !loiter.has_deploy_lower_depth() &&
                !loiter.has_deploy_altitude() && !loiter.has_collaborator() &&
                !loiter.has_homing_enabled());
    LAMSS_CHECK(loiter.sonar().control() == LAMSS_DEPLOY::SonarParams::SONAR_CONTROL_ON &&
                loiter.gps_interval() == 600 && loiter.deploy_duration() == 3600 &&
                loiter.auto_prosecute());

    auto racetrack =
        round_trip(full(LAMSS_DEPLOY::DEPLOY_MODE_RACETRACK, LAMSS_DEPLOY::DEPTH_MODE_DUAL));
    LAMSS_CHECK(racetrack.survey().heading() == 45 && racetrack.survey().length() == 600 &&
                racetrack.survey().width() == 120 && !racetrack.clockwise());
    LAMSS_CHECK(racetrack.deploy_lower_depth() == 33);
    LAMSS_CHECK(!racetrack.survey().has_period() && !racetrack.has_loiter());

    auto adaptive = round_trip(
        full(LAMSS_DEPLOY::DEPLOY_MODE_ZIGZAG, LAMSS_DEPLOY::DEPTH_MODE_ADAPTIVE_ACOMMS));
    LAMSS_CHECK(adaptive.collaborator() == LAMSS_DEPLOY::unicorn &&
                adaptive.survey().period() == 210);

    auto abort = round_trip(full(LAMSS_DEPLOY::DEPLOY_MODE_ABORT, LAMSS_DEPLOY::DEPTH_MODE_YOYO));
    LAMSS_CHECK(abort.has_sonar() && !abort.has_loiter() && !abort.has_survey());
    LAMSS_CHECK(abort.homing_enabled() && !abort.has_depth_mode() && !abort.has_deploy_latitude() &&
                !abort.has_deploy_speed() && !abort.has_deploy_duration());

    auto helix = round_trip(full(LAMSS_DEPLOY::DEPLOY_MODE_HELIX, LAMSS_DEPLOY::DEPTH_MODE_SINGLE));
    LAMSS_CHECK(helix.loiter().radius() == 150 && !helix.loiter().has_segments());
    LAMSS_CHECK(helix.survey().heading() == 45 && helix.survey().period() == 210 &&
                !helix.survey().has_length() && !helix.survey().has_width());

    // a mode that keeps fewer fields is smaller on the wire
    std::string loiter_bytes, abort_bytes;
    check.codec().encode(&loiter_bytes,
                         full(LAMSS_DEPLOY::DEPLOY_MODE_LOITER, LAMSS_DEPLOY::DEPTH_MODE_SINGLE));
    check.codec().encode(&abort_bytes,
                         full(LAMSS_DEPLOY::DEPLOY_MODE_ABORT, LAMSS_DEPLOY::DEPTH_MODE_SINGLE));
    LAMSS_CHECK(abort_bytes.size() < loiter_bytes.size());
    return 0;
}
