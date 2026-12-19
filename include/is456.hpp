#pragma once

#include <string>

namespace is456 {

enum class SteelGrade { Fe250 = 250, Fe415 = 415, Fe500 = 500, Fe550 = 550 };

enum class SupportType { Cantilever = 1, SimplySupported = 2, Continuous = 3 };

constexpr double ES_STEEL = 200000.0; // MPa (Cl. 5.6.3)

double xu_max_ratio(SteelGrade grade);
double design_fy(SteelGrade grade);

double concrete_stress(double strain, double fck);
double steel_stress(double strain, SteelGrade grade);

// Table 19 & Table 20 shear strengths (MPa)
double tau_c(double fck, double pt_percent);
double tau_c_max(double fck);

// Cl. 23.2.1 span-to-depth deflection ratios and Fig. 4 / Fig. 5 factors
double basic_l_d(SupportType sup);
double kt_factor(double pt_percent, double fs_mpa);
double kc_factor(double pc_percent);

double bar_area(double dia_mm);
std::string steel_name(SteelGrade grade);
std::string support_name(SupportType sup);

} // namespace is456
