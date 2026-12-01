/*****************************************************************/
/*    NAME: Henrik Schmidt                                       */
/*    ORGN: STR                                                  */
/*    FILE: BHV_GlideSlopeSpeed.cpp                                   */
/*    DATE: 20 Jan, 2021                                         */
/*                                                               */
/*****************************************************************/

#include "BHV_GlideSlopeSpeed.h"
#include "AOF_GlideSlopeSpeed.h"
#include "BuildUtils.h"
#include "OF_Reflector.h"
#include <iostream>
#include <math.h>
#include <stdlib.h>

using namespace std;

/******************************************************************************
 *                                                                            *
 *  Method: BHV_GlideSlopeSpeed(IvPDomain gdomain) : IvPBehavior(gdomain)                *
 *                                                                            *
 *  Description: Constructor for the BHV_GlideSlopeSpeed behavior class.                 *
 *                                                                            * 
 ******************************************************************************/

BHV_GlideSlopeSpeed::BHV_GlideSlopeSpeed(IvPDomain gdomain) : IvPBehavior(gdomain)
{
    this->setParam("descriptor", "(d)bhv_glide_slope_speed");
    //this->setParam("unifbox", "depth=2");
    //this->setParam("gridbox", "depth=5");

    //this behavior controls on depth only
    m_domain = subDomain(m_domain, "glideslope,speed");

    //determines initial direction when the behavior
    //activates. -1 = down, +1 = up
    current_direc = -1;
    current_alt = 0;
    //makes sure the parameters get set
    upper_set = false;
    lower_set = false;

    //minimum safe altitude
    alt_min = 2.0;

    //subscribe to vehicle depth info
    addInfoVars("NAV_DEPTH, NAV_ALTITUDE");
}

/******************************************************************************
 *                                                                            *
 *  Method:setParam(string,string)                                            *
 *                                                                            *
 *  Description: The setParam method reads the initial behaior parameters     *
 *  from the behavior file and approriately sets the internal variables.      *
 *                                                                            *
 ******************************************************************************/

bool BHV_GlideSlopeSpeed::setParam(string param, string val)
{
    if (IvPBehavior::setParamCommon(param, val))
        return (true);

    if (param == "upper" || param == "min_depth")
    {
        upper = atof(val.c_str());
        upper_set = true;
        return (true);
    }
    if (param == "lower" || param == "max_depth")
    {
        lower = atof(val.c_str());
        lower_set = true;
        return (true);
    }
    if (param == "min_altitude")
    {
        alt_min = atof(val.c_str());
        alt_set = true;
        return (true);
    }

    // AOF variables (passed as strings)
    if (param == "glideslopes")
    {
        glideslopes = val;
        return (true);
    }
    if (param == "glidespeeds")
    {
        glidespeeds = val;
        return (true);
    }
    if (param == "utilities")
    {
        utilities = val;
        return (true);
    }
    if (param == "sigma_speed")
    {
        sigma_speed = val;
        return (true);
    }
    if (param == "sigma_slope")
    {
        sigma_slope = val;
        return (true);
    }

    return (false);
}

/******************************************************************************
 *                                                                            *
 *  Method: onRunState()                                                       *
 *                                                                            *
 *  Description: The onRunState method creates and returns the objective       *
 *  function for the BHV_GlideSlopeSpeed behavior                                        *
 *                                                                            *
 ******************************************************************************/

IvPFunction* BHV_GlideSlopeSpeed::onRunState()
{
    double peak_utility = 100;
    double desired_glideslope;

    int glideslopeIndex = m_domain.getIndex("glideslope");

    if (glideslopeIndex == -1)
    {
        postEMessage("BHV_GlideSlopeSpeed: No 'depth' variable in the helm domain");
        return (0);
    }

    if (!upper_set || !lower_set)
    {
        postEMessage("BHV_GlideSlopeSpeed: yoyo limits not set");
        return (0);
    }

    bool ok, ok2;
    //query the current depth from the MOOS DB
    double current_depth = getBufferDoubleVal("NAV_DEPTH", ok);

    if (!ok)
    {
        postEMessage("BHV_GlideSlopeSpeed: no depth info available");
        return (0);
    }

    //if we set a min altitude, query the current altitude
    if (alt_set)
    {
        current_alt = getBufferDoubleVal("NAV_ALTITUDE", ok2);
        if (!ok2)
        {
            postEMessage("BHV_GlideSlopeSpeed: no altitude info available");
            return (0);
        }
    }

    //keep going in the same direction

    //until we hit a limit, then toggle direction
    if (current_depth <= upper)
    {
        current_direc = "-1";
    }
    else if (current_depth >= lower)
    {
        current_direc = "1";
    }

    //unless we hit the minimum altitude first, then toggle
    // NAV_ALTITUDE == 0 indicates no bottom lock. Ignore altitude.
    if (current_alt > 0.1 && current_alt <= alt_min)
    {
        current_direc = "1";
    }

    AOF_GlideSlopeSpeed aof_glider(m_domain);
    aof_glider.setParam("glideslopes", glideslopes);
    aof_glider.setParam("glidespeeds", glidespeeds);
    aof_glider.setParam("utilities", utilities);
    aof_glider.setParam("sigma_slope", sigma_slope);
    aof_glider.setParam("sigma_speed", sigma_speed);
    aof_glider.setParam("allowed_direction", current_direc);

    OF_Reflector reflector(&aof_glider, 1);
    if (m_build_info != "")
        reflector.create(m_build_info);
    else
    {
        reflector.setParam("uniform_piece", "discrete@glideslope:3,speed:3");
        reflector.setParam("uniform_grid", "discrete@glideslope:3,speed:3");
        reflector.create();
    }
    if (!reflector.stateOK())
    {
        postWMessage(reflector.getWarnings());
        return (0);
    }

    // Extract objective function, apply priority, post visuals
    IvPFunction* ipf = reflector.extractIvPFunction(true); // true means normalize
    if (ipf)
    {
        ipf->setPWT(m_priority_wt);
    }

    return (ipf);
}
