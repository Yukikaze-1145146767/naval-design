#pragma once
#include <string>
#include <vector>
#include <optional>
#include "naval/resistance.hpp"

namespace naval {
struct Offset { double z_m; double half_breadth_m; };
struct Station { double x_m; std::vector<Offset> offsets; };
struct Hull { std::vector<Station> stations; };
struct Weight {
    std::string name;
    double mass_kg;
    double x_m;
    double y_m;
    double z_m;
    double length_m=0; // Zero: concentrated load; positive: uniform longitudinal span.
};
struct TankSurface {
    std::string name;
    double liquid_density_kg_m3;
    double transverse_second_moment_m4;
};
struct ArmourPanel {
    std::string name;
    double area_m2, thickness_mm, density_kg_m3;
    double x_m, y_m, z_m;
};
struct Armament {
    std::string name="自定义炮组",source_note="用户设计输入，未经历史校准";
    int mount_count=1,barrels_per_mount=1,rounds_per_barrel=100;
    double caliber_mm=152,mount_mass_kg=10000,round_mass_kg=50;
    double x_m=60,y_m=0,z_m=10,length_m=0;
    double magazine_x_m=60,magazine_y_m=0,magazine_z_m=2,magazine_length_m=0;
};
struct Design {
    std::string name = "Untitled";
    int year = 1910;
    double water_density_kg_m3 = 1025.0;
    double kinematic_viscosity_m2_s = 1.19e-6;
    double speed_knots = 15.0;
    Hull hull;
    std::vector<Weight> weights;
    std::vector<TankSurface> tanks;
    std::vector<ArmourPanel> armour;
    std::vector<Armament> armament;
    ResistanceSettings resistance;
    Propulsion propulsion;
    struct Opening {std::string name; double x_m,y_m,z_m;};
    std::vector<Opening> openings;
};
struct Hydrostatics {
    double volume_m3 = 0;
    double lcb_m = 0;
    double kb_m = 0;
    double waterplane_area_m2 = 0;
    double lcf_m = 0;
    double transverse_second_moment_m4 = 0;
    double longitudinal_second_moment_m4 = 0;
    double wetted_area_m2 = 0;
};
struct TrimResult {
    double mid_draught_m=0, forward_draught_m=0, aft_draught_m=0;
    double slope=0, angle_deg=0, volume_m3=0, lcb_m=0, kb_m=0;
    double mass_residual_kg=0, moment_residual_nm=0;
    bool longitudinally_stable=false;
    int iterations=0;
};
struct Result {
    Hydrostatics hydro;
    double mass_kg = 0;
    double lcg_m = 0;
    double tcg_m = 0;
    double kg_m = 0;
    double draught_m = 0;
    double gm_transverse_m = 0;
    double gm_longitudinal_m = 0;
    double free_surface_correction_m = 0;
    double trim_moment_nm = 0;
    double mass_residual_kg = 0;
    double friction_resistance_n = 0;
    double friction_effective_power_w = 0;
    double reynolds_number = 0;
    double froude_number = 0;
    std::vector<std::string> warnings;
    std::optional<ResistanceResult> resistance;
    std::optional<PoweringResult> powering;
    std::string resistance_status;
    double machinery_mass_kg = 0, fuel_mass_kg = 0, armour_mass_kg = 0;
    double armament_mass_kg=0,ammunition_mass_kg=0,gun_barrels=0;
    std::optional<TrimResult> trim;
    std::string trim_status;
};
TrimResult solve_trim(const Hull& hull,double mass_kg,double density_kg_m3,double lcg_m,double kg_m,double initial_draught_m);
struct BuoyancyPrefix {double volume_m3=0,x_moment_m4=0,z_moment_m4=0;};
// x moment is about the midpoint between first and last stations.
std::vector<BuoyancyPrefix> buoyancy_prefixes(const Hull& hull,const TrimResult& trim,const std::vector<double>& locations);
std::vector<Weight> effective_weights(const Design& design);
void validate(const Design& design);
Hydrostatics hydrostatics(const Hull& hull, double draught_m);
Result evaluate(const Design& design);
Hull make_wigley(double length_m, double beam_m, double depth_m, int stations = 41, int levels = 21);
// Original parametric concept hull; coefficients are geometric constraints, not a historical fit.
struct HullParameters {
    double length_m=120, beam_m=16, depth_m=10, design_draught_m=6;
    double block_coefficient=0.55, midship_coefficient=0.9;
    double entrance_fraction=0.4, run_fraction=0.4, transom_fraction=0;
};
Hull make_parametric_hull(const HullParameters& parameters);
Design example_design();
}
