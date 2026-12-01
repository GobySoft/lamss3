/************************************************************/
/*    NAME: 	Supun Randeni
/*	  E-MAIL:	supun@mit.edu                                           
/*    ORGN: 	MIT                                             
/*    FILE: 	utm_update_support.h                                          
/*    DATE: 	2021-09-14                                                
/************************************************************/

// HydroMAN_MOOSGeodesy library needs to be linked by the app
// that utilizes these functions

/********** SAMPLE CODE *************************************

double new_x; double new_y;

hydroman::util::UpdateUTMDatum(new_x, new_y, m_modelaid_x, m_modelaid_y,
    m_lat_origin, m_lon_origin, lat_origin_new, lon_origin_new);

m_modelaid_x = new_x; 
m_modelaid_y = new_y;


/********** SAMPLE CODE END************************************
*/

#ifndef UTM_UPDATE_SUPPORT_LAMSS_H
#define UTM_UPDATE_SUPPORT_LAMSS_H

#include "goby/moos/moos_geodesy.h"

namespace lamss
{
namespace util
{

inline void UpdateUTMDatum(double& new_x, double& new_y, double old_x, double old_y,
                           double lat_origin_old, double m_lon_origin_old, double lat_origin_new,
                           double m_lon_origin_new)
{
    // First converting old x/y to lat lon using old datum
    goby::moos::CMOOSGeodesy m_geodesy_old;
    if (!m_geodesy_old.Initialise(lat_origin_old, m_lon_origin_old))
    {
        // Failed. We return the previous values.
        new_x = old_x;
        new_y = old_y;
        return;
    }
    double lat_ = 0;
    double lon_ = 0;
    if (!m_geodesy_old.UTM2LatLong(old_x, old_y, lat_, lon_))
    {
        // Failed. We return the previous values.
        new_x = old_x;
        new_y = old_y;
        return;
    }

    // Then converting lat/lon to x/y using the new datum
    goby::moos::CMOOSGeodesy m_geodesy_new;
    if (!m_geodesy_new.Initialise(lat_origin_new, m_lon_origin_new))
    {
        // Failed. We return the previous values.
        new_x = old_x;
        new_y = old_y;
        return;
    }
    if (!m_geodesy_new.LatLong2LocalUTM(lat_, lon_, new_y, new_x))
    {
        // Failed. We return the previous values.
        new_x = old_x;
        new_y = old_y;
        return;
    }
}

} // namespace util
} // namespace lamss

#endif
