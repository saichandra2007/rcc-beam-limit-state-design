#include "beam.hpp"
#include "benchmarks.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>

static bool near(double a, double b, double tol = 1e-2) {
    return std::abs(a - b) <= tol;
}

int main() {
    // Material & code ratio checks
    assert(near(is456::xu_max_ratio(is456::SteelGrade::Fe250), 0.5313, 1e-3));
    assert(near(is456::xu_max_ratio(is456::SteelGrade::Fe415), 0.4791, 1e-3));
    assert(near(is456::xu_max_ratio(is456::SteelGrade::Fe500), 0.4560, 1e-3));
    assert(near(is456::tau_c(20.0, 0.50), 0.48, 0.01));
    assert(near(is456::tau_c(25.0, 1.00), 0.64, 0.01));
    assert(near(is456::tau_c_max(25.0), 3.1, 1e-6));

    // Singly reinforced round-trip: design Ast -> analyze section -> recover Mu
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 180;
        auto fx = design_flexure(s);
        assert(!fx.doubly_reinforced);
        auto chk = analyze_section(s.b, s.D, s.d_cover, s.d_prime, s.fck, s.fy, fx.Ast_req, 0.0);
        assert(chk.mode == "Under-reinforced");
        assert(near(chk.xu, fx.xu, 0.05));
        assert(near(chk.Mu_cap, s.Mu_knm, 0.05));
    }

    // Doubly reinforced round-trip
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.d_prime = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe500; s.Mu_knm = 340;
        auto fx = design_flexure(s);
        assert(fx.doubly_reinforced);
        auto chk = analyze_section(s.b, s.D, s.d_cover, s.d_prime, s.fck, s.fy, fx.Ast_req, fx.Asc_req);
        assert(near(chk.xu, fx.xu_max, 0.2));
        assert(near(chk.Mu_cap, s.Mu_knm, 0.2));
    }

    // Over-reinforced capping & side-face steel
    {
        auto chk = analyze_section(250, 450, 50, 50, 20, is456::SteelGrade::Fe500, 3000.0, 0.0);
        assert(chk.mode == "Over-reinforced" && chk.capped);
        assert(near(chk.Mu_cap, chk.Mu_lim, 0.05));

        BeamSpec deep; deep.b = 300; deep.D = 800; deep.d_cover = 50;
        deep.fck = 25; deep.fy = is456::SteelGrade::Fe500; deep.Mu_knm = 50;
        auto fx = design_flexure(deep);
        assert(fx.min_steel_applied);
        assert(near(fx.side_face_steel, 0.001 * 300 * 800, 1e-4));
    }

    // Shear zones (min shear, stirrup upsizing, tau_c_max fail)
    {
        BeamSpec s; s.b = 300; s.D = 550; s.d_cover = 50; s.fck = 25;
        s.fy = is456::SteelGrade::Fe500; s.stirrup_dia = 8;
        s.Vu_kn = 60;
        assert(design_shear(s, 1500.0).min_shear_only);
        s.Vu_kn = 350;
        assert(design_shear(s, 2000.0).stirrup_dia >= 10.0);
        s.Vu_kn = 500;
        assert(design_shear(s, 2000.0).section_unsafe);
    }

    // Input error handling
    bool threw = false;
    try {
        BeamSpec bad; bad.b = -10;
        design_flexure(bad);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);

    // 12 benchmarks
    auto cases = run_benchmarks();
    assert(cases.size() == 12);
    for (const auto& c : cases) {
        assert(c.pass);
    }

    std::cout << "All tests and 12 IS 456 / SP:16 benchmarks passed.\n";
    return 0;
}
