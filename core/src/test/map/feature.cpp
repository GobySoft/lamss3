// Copyright 2026 GobySoft, LLC
// SPDX-License-Identifier: GPL-3.0-or-later

// Checks the gateway's conversions from MOOS drawing variables to goby_liaison map Features, using
// strings in the forms pViewMessage, MOOS-IvP and acomms translators post:
// - OLD_VIEW_POINT: a labelled point plus a dashed line from the vehicle (relative_to), erased when
//   inactive;
// - OLD_VIEW_POLYGON / OLD_VIEW_SEGLIST: closed (without pViewMessage's repeated first vertex) and
//   open paths;
// - VIEW_CIRCLE: an XYCircle spec;
// - MAP_FEATURE: prefixed or plain protobuf text format, with a wrong type or missing id refused.

#include <iostream>

#include "lamss/core/map/feature.h"

#define CHECK(condition)                                                              \
    do {                                                                              \
        if (!(condition))                                                             \
        {                                                                             \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #condition \
                      << std::endl;                                                   \
            return 1;                                                                 \
        }                                                                             \
    } while (false)

using namespace lamss::core::map;

int view_point()
{
    auto f = from_old_view_point(
        "active,true:label,macrura_WAYPOINT:type,WAYPOINT:source,macrura_WAYPOINT:150.5,-20");
    CHECK(f);
    CHECK(f->id() == "macrura_WAYPOINT");
    CHECK(f->active());
    CHECK(f->entity() == "macrura");
    CHECK(f->layer() == "Waypoints");
    CHECK(f->duration() == 3600);
    CHECK(f->part_size() == 2);
    CHECK(f->part(0).has_point());
    CHECK(f->part(0).point().x() == 150.5 && f->part(0).point().y() == -20);
    CHECK(f->part(0).label() == "macrura waypoint");
    CHECK(f->part(1).has_path() && f->part(1).path().point_size() == 2);
    CHECK(f->part(1).path().point(0).relative_to() == "macrura");
    CHECK(!f->part(1).path().point(0).has_x());
    CHECK(f->part(1).path().point(1).x() == 150.5);
    CHECK(f->part(1).style().dashed());

    auto erase = from_old_view_point(
        "active,false:label,macrura_WAYPOINT:type,WAYPOINT:source,macrura_WAYPOINT:150.5,-20");
    CHECK(erase && erase->id() == "macrura_WAYPOINT" && !erase->active());
    CHECK(erase->part_size() == 0);

    auto no_vehicle = from_old_view_point("active,true:label,home:type,STATION:1,2");
    CHECK(no_vehicle && !no_vehicle->has_entity() && no_vehicle->part_size() == 1);
    CHECK(no_vehicle->part(0).label() == "home");

    CHECK(!from_old_view_point("active,true:label,macrura_WAYPOINT:type,WAYPOINT"));
    CHECK(!from_old_view_point("active,true:type,WAYPOINT:1,2"));
    CHECK(!from_old_view_point(""));
    return 0;
}

int view_seglist()
{
    auto polygon = from_old_view_seglist("active,true:label,macrura_DEPLOY-NORMAL:edge_size,0:"
                                         "vertex_size,0:0,0:100,0:100,100:0,0",
                                         true);
    CHECK(polygon);
    CHECK(polygon->id() == "macrura_DEPLOY-NORMAL");
    CHECK(polygon->entity() == "macrura");
    CHECK(polygon->layer() == "Helm");
    CHECK(polygon->duration() == 8 * 3600);
    CHECK(polygon->part_size() == 1 && polygon->part(0).has_path());
    CHECK(polygon->part(0).path().closed());
    CHECK(polygon->part(0).path().point_size() == 3);
    CHECK(polygon->part(0).path().point(2).x() == 100 &&
          polygon->part(0).path().point(2).y() == 100);

    auto seglist = from_old_view_seglist(
        "active,true:label,unicorn_TRANSIT-NORMAL:edge_size,0:vertex_size,0:0,0:-5.5,7:0,0", false);
    CHECK(seglist && !seglist->part(0).path().closed());
    CHECK(seglist->part(0).path().point_size() == 3);
    CHECK(seglist->entity() == "unicorn");

    auto erase = from_old_view_seglist(
        "active,false:label,macrura_DEPLOY-NORMAL:edge_size,0:vertex_size,0", true);
    CHECK(erase && !erase->active() && erase->id() == "macrura_DEPLOY-NORMAL");

    CHECK(!from_old_view_seglist("active,true:label,macrura_DEPLOY-NORMAL:edge_size,0:3,4", true));
    return 0;
}

int view_circle()
{
    auto f = from_view_circle("x=344.91,y=-380.53,radius=606.43,duration=0,label=h1_veh4");
    CHECK(f);
    CHECK(f->id() == "h1_veh4" && f->active() && f->entity() == "h1");
    CHECK(f->layer() == "Helm");
    CHECK(f->part_size() == 1 && f->part(0).has_circle());
    CHECK(f->part(0).circle().center().x() == 344.91);
    CHECK(f->part(0).circle().center().y() == -380.53);
    CHECK(f->part(0).circle().radius() == 606.43);

    auto erase = from_view_circle("x=0,y=0,radius=10,label=ring,active=false");
    CHECK(erase && !erase->active() && erase->id() == "ring");

    auto unlabelled = from_view_circle("x=0,y=0,radius=10");
    CHECK(unlabelled && unlabelled->id() == "view_circle");

    CHECK(!from_view_circle("x=0,y=0,label=ring"));
    CHECK(!from_view_circle("x=0,y=zero,radius=10,label=ring"));
    return 0;
}

int text()
{
    auto prefixed = from_text(
        "@PB[goby.middleware.protobuf.map.Feature] id: \"macrura_contact_3\" layer: \"Contacts\" "
        "duration: 180 part { ray { origin { lat: 42.4 lon: -70.5 } bearing: 45 length: 500 } }");
    CHECK(prefixed);
    CHECK(prefixed->id() == "macrura_contact_3" && prefixed->duration() == 180);
    CHECK(prefixed->part(0).ray().bearing() == 45);

    auto plain = from_text("id: \"x\" active: false");
    CHECK(plain && plain->id() == "x" && !plain->active());

    CHECK(!from_text("@PB[lamss.core.LAMSS_STATUS] id: \"x\""));
    CHECK(!from_text("layer: \"no id\""));
    CHECK(!from_text("not text format"));
    return 0;
}

int main()
{
    if (view_point() || view_seglist() || view_circle() || text())
        return 1;
    std::cout << "all map feature conversions passed" << std::endl;
    return 0;
}
