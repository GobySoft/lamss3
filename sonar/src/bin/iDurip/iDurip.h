// t. schneider tes@mit.edu 11.20.11
// ocean engineering graduate student - mit / whoi joint program
// massachusetts institute of technology (mit)
// laboratory for autonomous marine sensing systems (lamss)
//
// copyright 2011 MIT & t. schneider
//
// see the readme file within this directory for information
// pertaining to usage and purpose of this script.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This software is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this software.  If not, see <http://www.gnu.org/licenses/>.

#ifndef iDuripH
#define iDuripH

#include <deque>

#include "iDurip_config.pb.h"


#include "goby/version.h"
#if GOBY_VERSION_MAJOR >= 2 
 #include "goby/moos/goby_moos_app.h"
#else
 #include "goby/moos/libmoos_util/tes_moos_app.h"
#endif

#include "iDurip_config.pb.h"
#include <math.h>

#include "lamss/lib_lamss_protobuf/ArrayNavigation.pb.h"

class CiDurip :
#if GOBY_VERSION_MAJOR < 2
    public TesMoosApp {
    typedef TesMoosApp goby::moos::GobyMOOSApp;
#else
    public goby::moos::GobyMOOSApp  {       
#endif
  public:
    static CiDurip* get_instance();

    
  private: 
    CiDurip(iDuripConfig& cfg);
    void loop();
    void read_configuration();

    void subscribe(const std::string& var)
    { goby::moos::GobyMOOSApp::subscribe(var, &CiDurip::inbox, this); }

    void inbox(const CMOOSMsg& msg) { }
    
    void new_frame(unsigned frame_number, const std::string& aco_file_name);    
    void new_nas(const NASSample nas);

  private:
    std::deque<double> hdg_fore_history_;
    std::deque<double> hdg_aft_history_;
    std::deque<double> pitch_fore_history_;
    std::deque<double> pitch_aft_history_;

    
    bool driver_started_;
    
    iDuripConfig& cfg_;
    static CiDurip* inst_;    

};


#endif 
