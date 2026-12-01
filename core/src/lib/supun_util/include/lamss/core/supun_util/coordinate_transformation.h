/************************************************************/
/*    NAME: 	Supun Randeni
/*	  E-MAIL:	supun@mit.edu                                           
/*    ORGN: 	MIT                                             
/*    FILE: 	coordinate_transformation.h                                          
/*    DATE: 	2021-05-21                                                
/************************************************************/

/********** SAMPLE CODE *************************************
  double m_reset_xdot;
  double m_reset_ydot;
  double m_reset_ddot;
  double u;
  double v;
  double w;

  hydroman::util::Body2NED(m_reset_xdot, m_reset_ydot, m_reset_ddot,
                    2, 1, 1,
                    2, 2, 30);

  std::cout << "xdot: " << m_reset_xdot << "ydot: " << m_reset_ydot << "ddot: " << m_reset_ddot << " \n";

  hydroman::util::NED2Body(u, v, w,
                    m_reset_xdot, m_reset_ydot, m_reset_ddot,
                    2, 2, 30);

  std::cout << "U: " << u << "V: " << v << "W: " << w << " \n";
/********** SAMPLE CODE END************************************
*/

#ifndef COORDINATE_TRANSFORMATION_LAMSS_H
#define COORDINATE_TRANSFORMATION_LAMSS_H

namespace lamss
{
namespace util
{

inline void Body2NED(double& ned_xdot, double& ned_ydot, double& ned_ddot, double body_u,
                     double body_v, double body_w, double roll, double pitch, double heading)
{
    // coverting from body to NED frame (i.e. u,v,w to xdot,ydot,zdot)
    ned_ydot =
        body_u * cos(heading * M_PI / 180) * cos(pitch * M_PI / 180) +
        body_v * (cos(heading * M_PI / 180) * sin(pitch * M_PI / 180) * sin(roll * M_PI / 180) -
                  sin(heading * M_PI / 180) * cos(roll * M_PI / 180)) +
        body_w * (sin(heading * M_PI / 180) * sin(roll * M_PI / 180) +
                  cos(heading * M_PI / 180) * cos(roll * M_PI / 180) * sin(pitch * M_PI / 180));

    ned_xdot =
        body_u * sin(heading * M_PI / 180) * cos(pitch * M_PI / 180) +
        body_v * (cos(heading * M_PI / 180) * cos(roll * M_PI / 180) +
                  sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180)) +
        body_w * (sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) * cos(roll * M_PI / 180) -
                  cos(heading * M_PI / 180) * sin(roll * M_PI / 180));

    ned_ddot = body_u * -1 * sin(pitch * M_PI / 180) +
               body_v * cos(pitch * M_PI / 180) * sin(roll * M_PI / 180) +
               body_w * cos(pitch * M_PI / 180) * cos(roll * M_PI / 180);
}

inline void NED2Body(double& body_u, double& body_v, double& body_w, double ned_xdot,
                     double ned_ydot, double ned_ddot, double roll, double pitch, double heading)
{
    body_u = ned_ydot * cos(pitch * M_PI / 180) * cos(heading * M_PI / 180) +
             ned_xdot * cos(pitch * M_PI / 180) * sin(heading * M_PI / 180) -
             ned_ddot * sin(pitch * M_PI / 180);

    body_v =
        ned_ydot * (sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * cos(heading * M_PI / 180) -
                    cos(roll * M_PI / 180) * sin(heading * M_PI / 180)) +
        ned_xdot * (sin(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) +
                    cos(roll * M_PI / 180) * cos(heading * M_PI / 180)) +
        ned_ddot * sin(roll * M_PI / 180) * cos(pitch * M_PI / 180);

    body_w =
        ned_ydot * (cos(roll * M_PI / 180) * sin(pitch * M_PI / 180) * cos(heading * M_PI / 180) +
                    sin(roll * M_PI / 180) * sin(heading * M_PI / 180)) +
        ned_xdot * (cos(roll * M_PI / 180) * sin(pitch * M_PI / 180) * sin(heading * M_PI / 180) -
                    sin(roll * M_PI / 180) * cos(heading * M_PI / 180)) +
        ned_ddot * cos(roll * M_PI / 180) * cos(pitch * M_PI / 180);
}

} // namespace util
} // namespace lamss

#endif
