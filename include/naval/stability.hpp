#pragma once
#include "naval/core.hpp"
namespace naval {
struct HeelPoint {
    double angle_deg=0, gz_m=0, waterplane_offset_m=0;
    double volume_m3=0, tcb_m=0, kb_m=0, mass_residual_kg=0;
    bool deck_edge_immersed=false;
    double opening_clearance_m=0;
    std::vector<std::string> immersed_openings;
};
struct StabilityAnalysis {
    std::vector<HeelPoint> points;
    std::optional<double> downflooding_angle_deg;
    // First detected 5-degree sampling interval; refined crossing within it.
    double bracket_start_deg=0,bracket_end_deg=0;
};
// Fixed zero trim, sealed deck, fixed weights. No liquid redistribution model.
HeelPoint heel_point(const Design& design,double angle_deg);
std::vector<HeelPoint> stability_curve(const Design& design);
StabilityAnalysis analyze_stability(const Design& design);
}
