// Copyright 2011-2026 Massachusetts Institute of Technology
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lamss/sonar/durip/util.h"

void lamss::sonar::durip::compute_average_nas_values(
    const std::deque<double>& hdg_fore_history, const std::deque<double>& hdg_aft_history,
    const std::deque<double>& pitch_fore_history, const std::deque<double>& pitch_aft_history,
    const double& inline_array_offset, const double& vehicle_heading, double* avg_heading,
    double* avg_pitch, double* x_offset, double* y_offset)
{
    double median_hdg_fore = median_angle<double>(hdg_fore_history);
    double median_hdg_aft = median_angle<double>(hdg_aft_history);
    double median_pitch_fore = median_angle<double>(pitch_fore_history);
    double median_pitch_aft = median_angle<double>(pitch_aft_history);

    int sign = (median_hdg_fore > median_hdg_aft) ? 1 : -1;
    if (std::abs(median_hdg_fore - median_hdg_aft) > pi)
        median_hdg_aft += sign * 2 * pi;

    *avg_heading = (median_hdg_aft + median_hdg_fore) / 2;

    sign = (median_pitch_fore > median_pitch_aft) ? 1 : -1;
    if (std::abs(median_pitch_fore - median_pitch_aft) > pi)
        median_pitch_aft += sign * 2 * pi;
    *avg_pitch = (median_pitch_aft + median_pitch_fore) / 2;

    double avg_sin_angle =
        (std::sin(pi / 2 - *avg_heading) + std::sin(pi / 2 - vehicle_heading)) / 2;
    double avg_cos_angle =
        (std::cos(pi / 2 - *avg_heading) + std::sin(pi / 2 - vehicle_heading)) / 2;
    double offset_angle = std::atan2(avg_sin_angle, avg_cos_angle);

    *x_offset = inline_array_offset * std::cos(offset_angle);
    *y_offset = inline_array_offset * std::sin(offset_angle);
}
