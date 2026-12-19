#include "is456.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace is456 {

double xu_max_ratio(SteelGrade grade) {
    double fy = static_cast<double>(grade);
    return 0.0035 / (0.0055 + 0.87 * fy / ES_STEEL);
}

double design_fy(SteelGrade grade) {
    return 0.87 * static_cast<double>(grade);
}

double concrete_stress(double strain, double fck) {
    if (strain <= 0.0) return 0.0;
    // IS 456 Fig. 21: 0.67 * fck / 1.5 = 0.4467 * fck plateau from strain 0.002 to 0.0035
    const double f_plateau = (0.67 / 1.5) * fck;
    if (strain >= 0.002) return f_plateau;
    double r = strain / 0.002;
    return f_plateau * (2.0 * r - r * r);
}

double steel_stress(double strain, SteelGrade grade) {
    double sign = (strain >= 0.0) ? 1.0 : -1.0;
    double eps = std::abs(strain);
    double fd = design_fy(grade);

    if (grade == SteelGrade::Fe250) {
        double ey = fd / ES_STEEL;
        return sign * ((eps < ey) ? (eps * ES_STEEL) : fd);
    }

    // IS 456 Fig. 23B / Table A inelastic curve points for cold-worked deformed bars
    struct CurvePt { double eps_inelastic; double ratio; };
    const std::array<CurvePt, 6> pts = {{
        {0.0000, 0.800},
        {0.0001, 0.850},
        {0.0003, 0.900},
        {0.0007, 0.950},
        {0.0010, 0.975},
        {0.0020, 1.000}
    }};

    auto total_eps = [&](const CurvePt& p) {
        return p.eps_inelastic + (p.ratio * fd) / ES_STEEL;
    };

    if (eps <= total_eps(pts[0])) {
        return sign * (eps * ES_STEEL);
    }
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        double e0 = total_eps(pts[i]);
        double e1 = total_eps(pts[i + 1]);
        if (eps <= e1) {
            double t = (eps - e0) / (e1 - e0);
            double r = pts[i].ratio + t * (pts[i + 1].ratio - pts[i].ratio);
            return sign * (r * fd);
        }
    }
    return sign * fd;
}

double tau_c(double fck, double pt_percent) {
    // SP:16 analytical fit for IS 456 Table 19
    double pt = std::clamp(pt_percent, 0.15, 3.0);
    double beta = std::max(1.0, (0.8 * fck) / (6.89 * pt));
    return 0.85 * std::sqrt(0.8 * fck) * (std::sqrt(1.0 + 5.0 * beta) - 1.0) / (6.0 * beta);
}

double tau_c_max(double fck) {
    const std::array<std::pair<double, double>, 6> t20 = {{
        {15.0, 2.5}, {20.0, 2.8}, {25.0, 3.1},
        {30.0, 3.5}, {35.0, 3.7}, {40.0, 4.0}
    }};
    if (fck <= t20.front().first) return t20.front().second;
    if (fck >= t20.back().first) return t20.back().second;
    for (size_t i = 0; i + 1 < t20.size(); ++i) {
        if (fck <= t20[i + 1].first) {
            double f = (fck - t20[i].first) / (t20[i + 1].first - t20[i].first);
            return t20[i].second + f * (t20[i + 1].second - t20[i].second);
        }
    }
    return 4.0;
}

double basic_l_d(SupportType sup) {
    if (sup == SupportType::Cantilever) return 7.0;
    if (sup == SupportType::Continuous) return 26.0;
    return 20.0;
}

double kt_factor(double pt_percent, double fs_mpa) {
    double pt = std::clamp(pt_percent, 0.10, 3.0);
    double denom = 0.225 + 0.00322 * fs_mpa - 0.625 * std::log10(1.0 / pt);
    if (denom <= 0.1) return 2.0;
    return std::clamp(1.0 / denom, 0.4, 2.0);
}

double kc_factor(double pc_percent) {
    double pc = std::clamp(pc_percent, 0.0, 3.0);
    return 1.0 + pc / (3.0 + pc);
}

double bar_area(double dia_mm) {
    constexpr double pi = 3.14159265358979323846;
    return 0.25 * pi * dia_mm * dia_mm;
}

std::string steel_name(SteelGrade grade) {
    return "Fe" + std::to_string(static_cast<int>(grade));
}

std::string support_name(SupportType sup) {
    if (sup == SupportType::Cantilever) return "Cantilever";
    if (sup == SupportType::Continuous) return "Continuous";
    return "Simply Supported";
}

} // namespace is456
