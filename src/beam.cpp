#include "beam.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {

BarSelection pick_bars(double req_area, double pref_dia, double width,
                       double clear_cover, double stirrup_dia) {
    BarSelection sel;
    if (req_area <= 0.0) {
        sel.label = "None";
        return sel;
    }

    auto try_dia = [&](double d) {
        BarSelection cand;
        cand.dia = d;
        double a1 = is456::bar_area(d);
        cand.count = std::max(2, static_cast<int>(std::ceil(req_area / a1)));
        cand.area = cand.count * a1;

        // Cl. 26.3.2 min horizontal spacing >= max(dia, 20 + 5 mm)
        double clear_sp = std::max(d, 25.0);
        double req_w = 2.0 * (clear_cover + stirrup_dia) + cand.count * d + (cand.count - 1) * clear_sp;
        cand.fits_one_layer = (req_w <= width + 1e-6);

        std::ostringstream os;
        os << cand.count << " x #" << static_cast<int>(d) << " mm ("
           << static_cast<int>(std::round(cand.area)) << " mm^2"
           << (cand.fits_one_layer ? "" : ", 2 layers") << ")";
        cand.label = os.str();
        return cand;
    };

    sel = try_dia(pref_dia);
    const std::array<double, 6> std_dias = {12.0, 16.0, 20.0, 25.0, 28.0, 32.0};
    if (!sel.fits_one_layer || sel.count > 6) {
        for (double d : std_dias) {
            if (d >= pref_dia) {
                auto alt = try_dia(d);
                if (alt.fits_one_layer && alt.count <= 6) {
                    return alt;
                }
            }
        }
    }
    return sel;
}

} // namespace

FlexureOut design_flexure(const BeamSpec& s) {
    double d = s.eff_depth();
    if (s.b <= 0.0 || s.D <= 0.0 || d <= 0.0) {
        throw std::invalid_argument("Beam width, depth, and effective depth must be > 0.");
    }
    if (s.fck <= 0.0 || s.Mu_knm < 0.0) {
        throw std::invalid_argument("Invalid concrete grade or negative bending moment.");
    }

    FlexureOut out;
    out.d = d;
    out.xu_max = is456::xu_max_ratio(s.fy) * d;
    out.Mu_lim = 0.36 * s.fck * s.b * out.xu_max * (d - 0.42 * out.xu_max) / 1e6;

    double fy_val = static_cast<double>(s.fy);
    double fd = is456::design_fy(s.fy);
    out.Ast_min = (0.85 * s.b * d) / fy_val;
    out.Ast_max = 0.04 * s.b * s.D;

    if (s.Mu_knm <= out.Mu_lim + 1e-9) {
        out.doubly_reinforced = false;
        double Mu_nmm = s.Mu_knm * 1e6;
        double A = 0.36 * 0.42 * s.fck * s.b;
        double B = -0.36 * s.fck * s.b * d;
        double disc = std::max(0.0, B * B - 4.0 * A * Mu_nmm);
        out.xu = (-B - std::sqrt(disc)) / (2.0 * A);
        out.Ast_req = (0.36 * s.fck * s.b * out.xu) / fd;
    } else {
        out.doubly_reinforced = true;
        out.xu = out.xu_max;
        if (s.d_prime >= out.xu_max) {
            throw std::invalid_argument("Compression cover d' must be smaller than xu,max.");
        }
        double Mu2 = (s.Mu_knm - out.Mu_lim) * 1e6;
        double eps_sc = 0.0035 * (1.0 - s.d_prime / out.xu_max);
        out.fsc = is456::steel_stress(eps_sc, s.fy);
        double fcc = is456::concrete_stress(eps_sc, s.fck);
        double fsc_net = std::max(1.0, out.fsc - fcc);

        out.Asc_req = Mu2 / (fsc_net * (d - s.d_prime));
        double Ast1 = (0.36 * s.fck * s.b * out.xu_max) / fd;
        double Ast2 = (fsc_net * out.Asc_req) / fd;
        out.Ast_req = Ast1 + Ast2;

        if (out.Asc_req > out.Ast_max) {
            out.exceeds_max_steel = true;
            out.notes.push_back("Compression steel exceeds 4% gross area; increase section size.");
        }
    }

    if (out.Ast_req < out.Ast_min) {
        out.min_steel_applied = true;
        out.Ast_design = out.Ast_min;
        out.notes.push_back("Minimum tension steel (0.85*b*d/fy) governs.");
    } else {
        out.Ast_design = out.Ast_req;
    }

    if (out.Ast_design > out.Ast_max) {
        out.exceeds_max_steel = true;
        out.notes.push_back("Tension steel exceeds 0.04*b*D limit; increase section dimensions.");
    }

    out.pt_percent = 100.0 * out.Ast_design / (s.b * d);

    if (s.D > 750.0) {
        out.side_face_steel = 0.001 * s.b * s.D; // Cl. 26.5.1.3
        out.notes.push_back("D > 750 mm: provide 0.1% side-face reinforcement split equally on both faces.");
    }

    double clear_cov = std::max(25.0, s.d_cover - 0.5 * s.main_dia - s.stirrup_dia);
    out.tension_bars = pick_bars(out.Ast_design, s.main_dia, s.b, clear_cov, s.stirrup_dia);
    if (out.doubly_reinforced) {
        double comp_cov = std::max(25.0, s.d_prime - 0.5 * s.main_dia - s.stirrup_dia);
        out.comp_bars = pick_bars(out.Asc_req, s.main_dia, s.b, comp_cov, s.stirrup_dia);
    }
    return out;
}

ShearOut design_shear(const BeamSpec& s, double ast_prov) {
    double d = s.eff_depth();
    if (s.b <= 0.0 || d <= 0.0 || s.Vu_kn < 0.0) {
        throw std::invalid_argument("Invalid dimensions or negative shear force.");
    }

    ShearOut out;
    double pt = 100.0 * ast_prov / (s.b * d);
    out.tau_v = (s.Vu_kn * 1000.0) / (s.b * d);
    out.tau_c = is456::tau_c(s.fck, pt);
    out.tau_c_max = is456::tau_c_max(s.fck);
    out.sv_max = std::min(0.75 * d, 300.0);

    // IS 456 Cl. 40.4 limits stirrup design fy to 415 MPa
    double fy_sh = std::min(static_cast<double>(s.fy), 415.0);

    if (out.tau_v > out.tau_c_max) {
        out.section_unsafe = true;
        out.stirrup_dia = s.stirrup_dia;
        out.Asv = 2.0 * is456::bar_area(s.stirrup_dia);
        out.detail = "tau_v > tau_c,max: redesign beam dimensions or concrete grade.";
        return out;
    }

    auto eval_dia = [&](double dia) {
        double Asv = 2.0 * is456::bar_area(dia);
        double sv_min = (0.87 * fy_sh * Asv) / (0.4 * s.b);
        double Vus = 0.0;
        double sv_req = sv_min;
        bool min_only = true;
        if (out.tau_v > out.tau_c) {
            min_only = false;
            Vus = s.Vu_kn - (out.tau_c * s.b * d) / 1000.0;
            sv_req = (0.87 * fy_sh * Asv * d) / (Vus * 1000.0);
        }
        return std::tuple<double, double, double, double, bool>{Asv, Vus, sv_req, sv_min, min_only};
    };

    double dia = s.stirrup_dia;
    auto [Asv, Vus, sv_req, sv_min, min_only] = eval_dia(dia);
    double sv_lim = std::min({sv_req, sv_min, out.sv_max});

    bool bumped = false;
    for (double cand : {8.0, 10.0, 12.0}) {
        if (sv_lim >= 75.0) break;
        if (cand > dia) {
            auto [a, v, sr, sm, mo] = eval_dia(cand);
            double lim = std::min({sr, sm, out.sv_max});
            dia = cand;
            Asv = a; Vus = v; sv_req = sr; sv_min = sm; min_only = mo;
            sv_lim = lim;
            bumped = true;
        }
    }

    out.stirrup_dia = dia;
    out.Asv = Asv;
    out.Vus_kn = Vus;
    out.sv_req = sv_req;
    out.sv_min = sv_min;
    out.min_shear_only = min_only;
    out.sv_provided = std::max(50.0, std::floor(sv_lim / 5.0) * 5.0);

    std::ostringstream os;
    os << "2-legged #" << static_cast<int>(dia) << " mm stirrups @ "
       << static_cast<int>(out.sv_provided) << " mm c/c";
    if (bumped) os << " (upsized from #" << static_cast<int>(s.stirrup_dia) << " mm)";
    out.detail = os.str();
    return out;
}

DeflectionOut check_deflection(const BeamSpec& s, const FlexureOut& fx) {
    double d = s.eff_depth();
    if (s.span_m <= 0.0 || d <= 0.0) {
        throw std::invalid_argument("Span and effective depth must be > 0.");
    }

    DeflectionOut out;
    out.basic_ld = is456::basic_l_d(s.support);
    out.span_factor = (s.span_m > 10.0 && s.support != is456::SupportType::Cantilever)
                          ? (10.0 / s.span_m)
                          : 1.0;

    double ast_prov = std::max(fx.tension_bars.area, fx.Ast_design);
    double asc_prov = fx.doubly_reinforced ? std::max(fx.comp_bars.area, fx.Asc_req) : 0.0;
    double pt = 100.0 * ast_prov / (s.b * d);
    double pc = 100.0 * asc_prov / (s.b * d);

    out.fs = 0.58 * static_cast<double>(s.fy) * (fx.Ast_req / ast_prov);
    out.kt = is456::kt_factor(pt, out.fs);
    out.kc = is456::kc_factor(pc);
    out.allow_ld = out.basic_ld * out.span_factor * out.kt * out.kc;
    out.actual_ld = (s.span_m * 1000.0) / d;
    out.ok = (out.actual_ld <= out.allow_ld + 1e-9);
    return out;
}

BeamDesign design_beam(const BeamSpec& s) {
    BeamDesign res;
    res.spec = s;
    res.flexure = design_flexure(s);
    double ast_prov = std::max(res.flexure.tension_bars.area, res.flexure.Ast_design);
    res.shear = design_shear(s, ast_prov);
    res.deflection = check_deflection(s, res.flexure);
    res.ok = !res.flexure.exceeds_max_steel && !res.shear.section_unsafe && res.deflection.ok;
    return res;
}

SectionCheck analyze_section(double b, double D, double d_cov, double d_prime,
                             double fck, is456::SteelGrade grade,
                             double Ast, double Asc) {
    double d = D - d_cov;
    if (b <= 0.0 || d <= 0.0 || fck <= 0.0 || Ast < 0.0 || Asc < 0.0) {
        throw std::invalid_argument("Invalid section parameters for analysis.");
    }

    SectionCheck out;
    out.d = d;
    out.xu_max = is456::xu_max_ratio(grade) * d;
    out.Mu_lim = 0.36 * fck * b * out.xu_max * (d - 0.42 * out.xu_max) / 1e6;

    auto balance = [&](double xu, double& Cc, double& Cs, double& T,
                       double& esc, double& fsc, double& est, double& fst) {
        Cc = 0.36 * fck * b * xu;
        esc = 0.0035 * (1.0 - d_prime / xu);
        fsc = is456::steel_stress(esc, grade);
        double fcc = (xu > d_prime) ? is456::concrete_stress(esc, fck) : 0.0;
        Cs = Asc * (fsc - fcc);

        est = 0.0035 * (d / xu - 1.0);
        fst = is456::steel_stress(est, grade);
        T = Ast * fst;
    };

    // Bisection over xu since Cc + Cs - T increases monotonically with xu
    double lo = 1e-4, hi = std::max(D * 2.5, d * 2.5);
    double Cc = 0, Cs = 0, T = 0, esc = 0, fsc = 0, est = 0, fst = 0;
    for (int it = 0; it < 100; ++it) {
        double mid = 0.5 * (lo + hi);
        balance(mid, Cc, Cs, T, esc, fsc, est, fst);
        if (Cc + Cs - T < 0.0) lo = mid;
        else hi = mid;
    }

    double xu = 0.5 * (lo + hi);
    balance(xu, Cc, Cs, T, esc, fsc, est, fst);

    out.xu = xu;
    out.eps_st = est; out.fst = fst;
    out.eps_sc = esc; out.fsc = fsc;
    out.Cc_kn = Cc / 1e3; out.Cs_kn = Cs / 1e3; out.T_kn = T / 1e3;

    double raw_mu = (Cc * (d - 0.42 * xu) + Cs * (d - d_prime)) / 1e6;
    if (std::abs(xu - out.xu_max) / d <= 1e-3) {
        out.mode = "Balanced";
        out.Mu_cap = raw_mu;
    } else if (xu < out.xu_max) {
        out.mode = "Under-reinforced";
        out.Mu_cap = raw_mu;
    } else {
        out.mode = "Over-reinforced";
        out.capped = true;
        double esc_lim = 0.0035 * (1.0 - d_prime / out.xu_max);
        double fsc_lim = is456::steel_stress(esc_lim, grade);
        double fcc_lim = (out.xu_max > d_prime) ? is456::concrete_stress(esc_lim, fck) : 0.0;
        double cap = out.Mu_lim + (Asc * (fsc_lim - fcc_lim) * (d - d_prime)) / 1e6;
        out.Mu_cap = std::min(raw_mu, cap);
    }
    return out;
}

void print_design(const BeamDesign& r) {
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\nIS 456:2000 Rectangular Beam Design\n";
    std::cout << "Section: " << r.spec.b << " x " << r.spec.D << " mm (d = " << r.flexure.d
              << " mm), Span: " << r.spec.span_m << " m (" << is456::support_name(r.spec.support) << ")\n";
    std::cout << "Materials: M" << static_cast<int>(r.spec.fck) << " / " << is456::steel_name(r.spec.fy)
              << " | Loads: Mu = " << r.spec.Mu_knm << " kN-m, Vu = " << r.spec.Vu_kn << " kN\n";

    std::cout << "\n-- Flexure --\n";
    std::cout << "Type      : " << (r.flexure.doubly_reinforced ? "Doubly reinforced" : "Singly reinforced") << "\n";
    std::cout << "Mu,lim    : " << r.flexure.Mu_lim << " kN-m (xu,max = " << r.flexure.xu_max << " mm)\n";
    std::cout << "xu        : " << r.flexure.xu << " mm\n";
    std::cout << "Ast,req   : " << r.flexure.Ast_req << " mm^2 (min = " << r.flexure.Ast_min
              << ", max = " << r.flexure.Ast_max << ")\n";
    std::cout << "Ast,des   : " << r.flexure.Ast_design << " mm^2 (" << r.flexure.pt_percent
              << "%) -> " << r.flexure.tension_bars.label << "\n";
    if (r.flexure.doubly_reinforced) {
        std::cout << "Asc,req   : " << r.flexure.Asc_req << " mm^2 (fsc = " << r.flexure.fsc
                  << " MPa) -> " << r.flexure.comp_bars.label << "\n";
    }
    if (r.flexure.side_face_steel > 0.0) {
        std::cout << "Side-face : " << r.flexure.side_face_steel << " mm^2 total\n";
    }
    for (const auto& n : r.flexure.notes) {
        std::cout << "Note: " << n << "\n";
    }

    std::cout << "\n-- Shear --\n";
    std::cout << std::setprecision(3)
              << "tau_v = " << r.shear.tau_v << " MPa, tau_c = " << r.shear.tau_c
              << " MPa, tau_c,max = " << r.shear.tau_c_max << " MPa\n" << std::setprecision(2);
    if (!r.shear.section_unsafe) {
        std::cout << "Vus = " << r.shear.Vus_kn << " kN | sv_req = " << r.shear.sv_req
                  << " mm, sv_min = " << r.shear.sv_min << " mm, sv_max = " << r.shear.sv_max << " mm\n";
    }
    std::cout << "Stirrups  : " << r.shear.detail << "\n";

    std::cout << "\n-- Deflection --\n";
    std::cout << "fs = " << r.deflection.fs << " MPa, kt = " << std::setprecision(3) << r.deflection.kt
              << ", kc = " << r.deflection.kc << std::setprecision(2) << "\n";
    std::cout << "L/d actual = " << r.deflection.actual_ld << " vs allowable = " << r.deflection.allow_ld
              << " (" << (r.deflection.ok ? "OK" : "FAIL") << ")\n";
    std::cout << "Status    : " << (r.ok ? "OK" : "Needs revision") << "\n";
}

void print_analysis(const SectionCheck& res, double b, double D, double fck,
                    is456::SteelGrade grade, double Ast, double Asc) {
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\nIS 456:2000 Section Analysis\n";
    std::cout << "Section: " << b << " x " << D << " mm (d = " << res.d << " mm), M"
              << static_cast<int>(fck) << " / " << is456::steel_name(grade)
              << ", Ast = " << Ast << " mm^2, Asc = " << Asc << " mm^2\n";
    std::cout << "Mode   : " << res.mode << (res.capped ? " (capped to IS 456 limit)" : "") << "\n";
    std::cout << "xu     : " << res.xu << " mm (xu,max = " << res.xu_max << " mm)\n";
    std::cout << std::setprecision(5) << "Strains: eps_st = " << res.eps_st
              << ", eps_sc = " << res.eps_sc << std::setprecision(2) << "\n";
    std::cout << "Forces : Cc = " << res.Cc_kn << " kN, Cs = " << res.Cs_kn
              << " kN, T = " << res.T_kn << " kN\n";
    std::cout << "Mu,cap : " << res.Mu_cap << " kN-m (Mu,lim = " << res.Mu_lim << " kN-m)\n";
}

bool write_csv(const BeamDesign& r, const std::string& path) {
    std::ofstream out(path);
    if (!out) return false;
    out << "param,value,unit\n"
        << "b," << r.spec.b << ",mm\n"
        << "D," << r.spec.D << ",mm\n"
        << "d," << r.flexure.d << ",mm\n"
        << "fck," << r.spec.fck << ",MPa\n"
        << "fy," << static_cast<int>(r.spec.fy) << ",MPa\n"
        << "Mu," << r.spec.Mu_knm << ",kN-m\n"
        << "Vu," << r.spec.Vu_kn << ",kN\n"
        << "Mu_lim," << r.flexure.Mu_lim << ",kN-m\n"
        << "xu," << r.flexure.xu << ",mm\n"
        << "Ast_req," << r.flexure.Ast_req << ",mm^2\n"
        << "Ast_design," << r.flexure.Ast_design << ",mm^2\n"
        << "Asc_req," << r.flexure.Asc_req << ",mm^2\n"
        << "tau_v," << r.shear.tau_v << ",MPa\n"
        << "tau_c," << r.shear.tau_c << ",MPa\n"
        << "sv_provided," << r.shear.sv_provided << ",mm\n"
        << "ld_actual," << r.deflection.actual_ld << ",ratio\n"
        << "ld_allow," << r.deflection.allow_ld << ",ratio\n";
    return true;
}
