#pragma once

#include "is456.hpp"
#include <string>
#include <vector>

struct BeamSpec {
    double b = 300.0;          // width (mm)
    double D = 550.0;          // overall depth (mm)
    double d_cover = 50.0;     // tension centroid cover (mm)
    double d_prime = 50.0;     // compression centroid cover (mm)
    double span_m = 6.0;
    is456::SupportType support = is456::SupportType::SimplySupported;

    double fck = 25.0;
    is456::SteelGrade fy = is456::SteelGrade::Fe500;

    double Mu_knm = 180.0;
    double Vu_kn = 135.0;
    double main_dia = 16.0;
    double stirrup_dia = 8.0;

    double eff_depth() const { return D - d_cover; }
};

struct BarSelection {
    int count = 0;
    double dia = 0.0;
    double area = 0.0;
    bool fits_one_layer = true;
    std::string label;
};

struct FlexureOut {
    bool doubly_reinforced = false;
    double d = 0.0;
    double xu_max = 0.0;
    double xu = 0.0;
    double Mu_lim = 0.0;

    double Ast_min = 0.0;
    double Ast_max = 0.0;
    double Ast_req = 0.0;
    double Ast_design = 0.0;
    double Asc_req = 0.0;
    double fsc = 0.0;
    double pt_percent = 0.0;

    bool min_steel_applied = false;
    bool exceeds_max_steel = false;
    double side_face_steel = 0.0; // >0 when D > 750 mm

    BarSelection tension_bars;
    BarSelection comp_bars;
    std::vector<std::string> notes;
};

struct ShearOut {
    double tau_v = 0.0;
    double tau_c = 0.0;
    double tau_c_max = 0.0;
    double Vus_kn = 0.0;
    double stirrup_dia = 8.0;
    double Asv = 0.0;
    double sv_req = 0.0;
    double sv_min = 0.0;
    double sv_max = 0.0;
    double sv_provided = 0.0;
    bool section_unsafe = false;
    bool min_shear_only = false;
    std::string detail;
};

struct DeflectionOut {
    double basic_ld = 20.0;
    double span_factor = 1.0;
    double fs = 0.0;
    double kt = 1.0;
    double kc = 1.0;
    double allow_ld = 20.0;
    double actual_ld = 12.0;
    bool ok = true;
};

struct BeamDesign {
    BeamSpec spec;
    FlexureOut flexure;
    ShearOut shear;
    DeflectionOut deflection;
    bool ok = true;
};

struct SectionCheck {
    double d = 0.0;
    double xu = 0.0;
    double xu_max = 0.0;
    double Mu_cap = 0.0;
    double Mu_lim = 0.0;
    double eps_st = 0.0;
    double fst = 0.0;
    double eps_sc = 0.0;
    double fsc = 0.0;
    double Cc_kn = 0.0;
    double Cs_kn = 0.0;
    double T_kn = 0.0;
    std::string mode; // "Under-reinforced", "Balanced", or "Over-reinforced"
    bool capped = false;
};

FlexureOut design_flexure(const BeamSpec& s);
ShearOut design_shear(const BeamSpec& s, double ast_prov);
DeflectionOut check_deflection(const BeamSpec& s, const FlexureOut& fx);
BeamDesign design_beam(const BeamSpec& s);

SectionCheck analyze_section(double b, double D, double d_cov, double d_prime,
                             double fck, is456::SteelGrade grade,
                             double Ast, double Asc = 0.0);

void print_design(const BeamDesign& res);
void print_analysis(const SectionCheck& res, double b, double D, double fck,
                    is456::SteelGrade grade, double Ast, double Asc);
bool write_csv(const BeamDesign& res, const std::string& path);
