#pragma once
#include <string>
#include <vector>

namespace naval {
struct ResistanceSettings {
    bool enabled = false;
    bool allow_extrapolation = false;
    double stern_coefficient = 0;
    double appendage_area_m2 = 0;
    double appendage_factor = 1.5;
    double bulb_area_m2 = 0;
    double bulb_center_z_m = 0;
    double roughness_m = 0.00015;
};
struct ResistanceHull {
    double length_m, beam_m, draught_m, volume_m3;
    double midship_coefficient, waterplane_coefficient;
    double lcb_forward_percent;
    double wetted_area_m2;
    double transom_area_m2;
};
struct ResistanceResult {
    double friction_n = 0, viscous_n = 0, appendage_n = 0;
    double wave_n = 0, bulb_n = 0, transom_n = 0, correlation_n = 0;
    double total_n = 0, effective_kw = 0, form_factor = 0, entrance_angle_deg = 0;
    double block_coefficient = 0, prismatic_coefficient = 0, froude_number = 0;
    std::vector<std::string> warnings;
};
double holtrop_wetted_area(const ResistanceHull& hull, double bulb_area_m2);
ResistanceResult holtrop_1982(const ResistanceHull& hull, const ResistanceSettings& settings,
                            double speed_knots, double rho = 1025, double nu = 1.19e-6);
struct FuelRatePoint { double load_fraction; double kg_per_kwh; };
struct Propulsion {
    bool enabled = false;
    std::string type = "geared_turbine";
    double installed_shaft_kw = 30000;
    double propulsive_efficiency = 0.6;
    double transmission_efficiency = 0.98;
    double sea_margin = 0.15;
    double machinery_kg_per_kw = 30;
    double machinery_x_m = 60, machinery_z_m = 3;
    double fuel_kg = 600000;
    double fuel_x_m = 60, fuel_z_m = 2;
    double reserve_fraction = 0.1;
    double auxiliary_kw = 100;
    double auxiliary_sfc_kg_kwh = 0.5;
    double cruise_knots = 12;
    std::vector<FuelRatePoint> fuel_curve{{0,1.1},{0.25,0.65},{0.5,0.5},{1,0.45}};
};
struct SpeedPoint { double speed_knots, resistance_kn, shaft_kw; };
struct PoweringResult {
    double required_shaft_kw = 0, brake_kw = 0, power_margin_kw = 0;
    double machinery_mass_kg = 0, fuel_mass_kg = 0;
    double cruise_shaft_kw = 0, cruise_fuel_kg_h = 0, endurance_h = 0, range_nm = 0;
    double attainable_speed_knots = 0;
    bool cruise_feasible = false, speed_is_lower_bound = false;
    std::vector<SpeedPoint> curve;
};
void validate_propulsion(const Propulsion& p);
double fuel_rate(const Propulsion& p, double shaft_kw);
PoweringResult powering(const ResistanceHull& hull, const ResistanceSettings& resistance,
                       const Propulsion& propulsion, double speed_knots, double rho, double nu);
}
