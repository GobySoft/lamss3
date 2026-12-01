// t. schneider tes@mit.edu 12.11.11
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

#ifndef DuripUtil20111211H
#define DuripUtil20111211H

#include <deque>
#include <algorithm>
#include <cmath>
/* #include <iostream> */


namespace lamss
{
    namespace durip
    {

#ifndef PI
        const double PI = 3.14159;
#endif
        
        // takes median of container
        template<typename T, class Container>
            T median(Container c)
        {
            typedef typename Container::iterator iterator;
            
            iterator begin = c.begin();
            iterator end = c.end();
            
            std::size_t size = c.size();
            std::size_t middle_index = size/2;
            iterator target = begin + middle_index;
            std::nth_element(begin, target, end);
            
            if(size % 2 != 0) // odd
            {
                return *target;
            }
            else // even
            {
                T a = *target;
                iterator targetNeighbor = target-1;
                std::nth_element(begin, targetNeighbor, end);
                return (a+*targetNeighbor)/2.0;
            }
        }

        // takes median of a container of radian angles
        template<typename T, class Container>
            T median_angle(Container c)
        {
            T& first = *c.begin();

            typedef typename Container::iterator iterator;
            for(iterator it = c.begin(), n = c.end(); it!=n; ++it)
            {
                T& current = *it;

                // sign to bring *current* closer to *first*
                int sign = (first > current) ? 1 : -1;

                if(std::abs(current - first) > PI)
                    current += sign*2*PI;
            }
            
            return median<T>(c);
        }

        // wraps to [0, 2pi)
        template<typename T>
            T wrap_angle_0_2pi(T angle)
        {
            while(angle < 0)
                angle += 2*PI;
            while(angle >= 2*PI)
                angle -= 2*PI;
            return angle;
        }

        // wraps to [-pi, pi)
        template<typename T>
            T wrap_angle_npi_pi(T angle)
        {
            while(angle < -PI)
                angle += 2*PI;
            while(angle >= PI)
                angle -= 2*PI;
            return angle;
        }

        // computes average heading and pitch from both sensors, and
        // offset of array center from vehicle
        // all angles in radians!
        void compute_average_nas_values(const std::deque<double>& hdg_fore_history,
                                        const std::deque<double>& hdg_aft_history,
                                        const std::deque<double>& pitch_fore_history,
                                        const std::deque<double>& pitch_aft_history,
                                        const double& inline_array_offset,
                                        const double& vehicle_heading,
                                        double* avg_heading,
                                        double* avg_pitch,
                                        double* x_offset,
                                        double* y_offset)
        {
            double median_hdg_fore = median_angle<double>(hdg_fore_history);
            double median_hdg_aft = median_angle<double>(hdg_aft_history);
            double median_pitch_fore = median_angle<double>(pitch_fore_history);
            double median_pitch_aft = median_angle<double>(pitch_aft_history);

            /* std::cout << "median_hdg_fore: " << median_hdg_fore*180/PI << std::endl; */
            /* std::cout << "median_hdg_aft: " << median_hdg_aft*180/PI << std::endl; */
            
            int sign = (median_hdg_fore > median_hdg_aft) ? 1 : -1;
            if(std::abs(median_hdg_fore - median_hdg_aft) > PI)
                median_hdg_aft += sign*2*PI;
        
            *avg_heading = (median_hdg_aft + median_hdg_fore) / 2;
            
            sign = (median_pitch_fore > median_pitch_aft) ? 1 : -1;
            if(std::abs(median_pitch_fore - median_pitch_aft) > PI)
                median_pitch_aft += sign*2*PI;
            *avg_pitch = (median_pitch_aft + median_pitch_fore) / 2;
        

            double avg_sin_angle = (std::sin(PI/2-*avg_heading) + std::sin(PI/2-vehicle_heading))/2;
            double avg_cos_angle = (std::cos(PI/2-*avg_heading) + std::sin(PI/2-vehicle_heading))/2;
            double offset_angle = std::atan2(avg_sin_angle, avg_cos_angle);

            /* std::cout << "offset_angle: " << offset_angle*180/PI << std::endl; */

            
            *x_offset = inline_array_offset*std::cos(offset_angle);
            *y_offset = inline_array_offset*std::sin(offset_angle); 
        
        }
    
    }
    
}



#endif
