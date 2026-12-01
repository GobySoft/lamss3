/*****************************************************************/
/*    NAME: Henrik Schmidt                                        */
/*    ORGN: MIT/STR                                                  */
/*    FILE: BHV_GlideSlopeSpeed         .h                                  */
/*    DATE: Jan. 20, 2020                                         */
/*****************************************************************/

#ifndef BHV_GLIDESLOPESPEED_HEADER
#define BHV_GLIDESLOPESPEED_HEADER

#include "IvPBehavior.h"

class BHV_GlideSlopeSpeed : public IvPBehavior
{
  public:
    BHV_GlideSlopeSpeed(IvPDomain);
    ~BHV_GlideSlopeSpeed(){};

    IvPFunction* onRunState();
    bool setParam(std::string, std::string);

  protected:
    double upper, lower, alt_min, current_alt;

    bool upper_set, lower_set, alt_set, glideslope_set;

    // AOF variables passed as strings
    std::string glideslopes;
    std::string glidespeeds;
    std::string utilities;
    std::string sigma_speed;
    std::string sigma_slope;
    std::string current_direc;
};

extern "C"
{
    IvPBehavior* createBehavior(std::string name, IvPDomain domain)
    {
        return new BHV_GlideSlopeSpeed(domain);
    }
}

#endif
