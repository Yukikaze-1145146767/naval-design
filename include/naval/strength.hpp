#pragma once
#include "naval/core.hpp"
namespace naval {
struct LoadPoint {
    double x_m=0,buoyancy_mass_kg=0,weight_mass_kg=0;
    double shear_n=0,vertical_load_axial_projection_n=0,bending_moment_nm=0;
    bool before_point_load=false;
};
struct LongitudinalLoads {
    TrimResult trim;
    std::vector<LoadPoint> points;
    double sampled_max_abs_shear_n=0,sampled_max_abs_bending_nm=0;
    double end_shear_residual_n=0,end_moment_residual_nm=0;
};
LongitudinalLoads longitudinal_loads(const Design& design);
}
