#include "benchmarks.hpp"
#include "beam.hpp"

#include <cmath>
#include <iomanip>
#include <iostream>

namespace {
BenchmarkCase check(int id, const std::string& label, const std::string& metric,
                    const std::string& unit, double got, double expected, double max_err = 1.5) {
    double diff = std::abs(got - expected);
    double err_pct = (std::abs(expected) > 1e-9) ? (100.0 * diff / std::abs(expected)) : diff;
    return {id, label, metric, unit, got, expected, err_pct, err_pct <= max_err};
}
} // namespace

std::vector<BenchmarkCase> run_benchmarks() {
    std::vector<BenchmarkCase> out;

    {
        BeamSpec s; s.b = 250; s.D = 500; s.d_cover = 50; s.fck = 20;
        s.fy = is456::SteelGrade::Fe415; s.Mu_knm = 120;
        out.push_back(check(1, "Singly reinforced M20/Fe415 (250x450)", "Ast_req", "mm^2",
                            design_flexure(s).Ast_req, 885.32));
    }
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 180;
        out.push_back(check(2, "Singly reinforced M25/Fe500 (300x500)", "xu", "mm",
                            design_flexure(s).xu, 153.00));
    }
    {
        BeamSpec s; s.b = 250; s.D = 450; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe415; s.Mu_knm = 100;
        out.push_back(check(3, "Limiting moment M25/Fe415 (SP:16 Q=0.138)", "Mu_lim", "kN-m",
                            design_flexure(s).Mu_lim, 138.00));
    }
    {
        BeamSpec s; s.b = 300; s.D = 600; s.d_cover = 50; s.fck = 30;
        s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 200;
        out.push_back(check(4, "Limiting moment M30/Fe500 (SP:16 Q=0.133)", "Mu_lim", "kN-m",
                            design_flexure(s).Mu_lim, 362.09));
    }
    {
        BeamSpec s; s.b = 230; s.D = 470; s.d_cover = 50; s.fck = 20;
        s.fy = is456::SteelGrade::Fe250; s.Mu_knm = 90;
        out.push_back(check(5, "Limiting moment M20/Fe250 (SP:16 Q=0.148)", "Mu_lim", "kN-m",
                            design_flexure(s).Mu_lim, 120.58));
    }
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.d_prime = 50;
        s.fck = 20; s.fy = is456::SteelGrade::Fe415; s.Mu_knm = 250;
        out.push_back(check(6, "Doubly reinforced M20/Fe415 (SP:16 Table F)", "Asc_req", "mm^2",
                            design_flexure(s).Asc_req, 279.66));
    }
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.d_prime = 50;
        s.fck = 25; s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 350;
        out.push_back(check(7, "Doubly reinforced M25/Fe500 (SP:16 Table F)", "Asc_req", "mm^2",
                            design_flexure(s).Asc_req, 560.99));
    }
    {
        BeamSpec s; s.b = 250; s.D = 450; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 15;
        out.push_back(check(8, "Minimum steel ratio Cl. 26.5.1.1", "Ast_des", "mm^2",
                            design_flexure(s).Ast_design, 170.00));
    }
    {
        out.push_back(check(9, "Concrete shear strength M25, pt=1.0%", "tau_c", "MPa",
                            is456::tau_c(25.0, 1.0), 0.64));
    }
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe415; s.Vu_kn = 160; s.stirrup_dia = 8;
        out.push_back(check(10, "2-legged #8 stirrups (Vu=160 kN)", "sv_req", "mm",
                            design_shear(s, 1500.0).sv_req, 284.23));
    }
    {
        auto res = analyze_section(250, 500, 50, 50, 25, is456::SteelGrade::Fe415, 1200.0, 0.0);
        out.push_back(check(11, "Section analysis (Ast=1200 mm^2)", "Mu_cap", "kN-m",
                            res.Mu_cap, 159.93));
    }
    {
        out.push_back(check(12, "Deflection factor kt (pt=0.80%, fs=240)", "kt", "-",
                            is456::kt_factor(0.80, 240.0), 1.067, 1.0));
    }
    return out;
}

void print_benchmarks(const std::vector<BenchmarkCase>& cases) {
    std::cout << "\nValidation against IS 456:2000 & SP:16 (" << cases.size() << " cases)\n";
    std::cout << std::left
              << std::setw(4) << "#"
              << std::setw(45) << "Case"
              << std::setw(9) << "Metric"
              << std::setw(7) << "Unit"
              << std::right << std::setw(10) << "Computed"
              << std::setw(10) << "Ref"
              << std::setw(9) << "Err(%)"
              << "  " << std::left << "Status\n";
    std::cout << std::string(100, '-') << "\n";

    int ok_count = 0;
    for (const auto& c : cases) {
        if (c.pass) ++ok_count;
        std::cout << std::left
                  << std::setw(4) << c.id
                  << std::setw(45) << c.label.substr(0, 44)
                  << std::setw(9) << c.metric
                  << std::setw(7) << c.unit
                  << std::right << std::fixed << std::setprecision(2)
                  << std::setw(10) << c.got
                  << std::setw(10) << c.expected
                  << std::setw(8) << c.err_pct << "%"
                  << "  " << std::left << (c.pass ? "PASS" : "FAIL") << "\n";
    }
    std::cout << std::string(100, '-') << "\n";
    std::cout << "Passed: " << ok_count << "/" << cases.size() << "\n";
}
