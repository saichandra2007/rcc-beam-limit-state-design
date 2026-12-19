#include "beam.hpp"
#include "benchmarks.hpp"

#include <iostream>
#include <limits>
#include <string>

namespace {

is456::SteelGrade parse_grade(int fy) {
    if (fy == 250) return is456::SteelGrade::Fe250;
    if (fy == 415) return is456::SteelGrade::Fe415;
    if (fy == 500) return is456::SteelGrade::Fe500;
    if (fy == 550) return is456::SteelGrade::Fe550;
    throw std::invalid_argument("Supported steel grades: 250, 415, 500, 550");
}

is456::SupportType parse_support(const std::string& s) {
    if (s == "1" || s == "cantilever") return is456::SupportType::Cantilever;
    if (s == "2" || s == "ssb") return is456::SupportType::SimplySupported;
    if (s == "3" || s == "continuous") return is456::SupportType::Continuous;
    throw std::invalid_argument("Support must be cantilever, ssb, or continuous");
}

void usage() {
    std::cout << "Usage:\n"
              << "  rcc_design                 (interactive menu)\n"
              << "  rcc_design --benchmarks\n"
              << "  rcc_design --demo\n"
              << "  rcc_design --design <b> <D> <cover> <fck> <fy> <Mu_kNm> <Vu_kN> <span_m> <cantilever|ssb|continuous> [--csv out.csv]\n"
              << "  rcc_design --analyze <b> <D> <d_cover> <d_prime> <fck> <fy> <Ast> [Asc]\n";
}

void run_demo() {
    BeamSpec s1;
    s1.b = 300; s1.D = 550; s1.d_cover = 50; s1.d_prime = 50;
    s1.span_m = 6.0; s1.support = is456::SupportType::SimplySupported;
    s1.fck = 25; s1.fy = is456::SteelGrade::Fe500;
    s1.Mu_knm = 180; s1.Vu_kn = 135; s1.main_dia = 16; s1.stirrup_dia = 8;
    print_design(design_beam(s1));

    BeamSpec s2 = s1;
    s2.Mu_knm = 340; s2.Vu_kn = 210; s2.main_dia = 20;
    print_design(design_beam(s2));

    auto chk = analyze_section(300, 550, 50, 50, 25, is456::SteelGrade::Fe500, 1885, 628);
    print_analysis(chk, 300, 550, 25, is456::SteelGrade::Fe500, 1885, 628);

    print_benchmarks(run_benchmarks());
}

void interactive() {
    while (true) {
        std::cout << "\nIS 456:2000 RCC Rectangular Beam Tool\n"
                  << "1. Design beam (flexure, shear, deflection)\n"
                  << "2. Analyze section (xu & Mu capacity)\n"
                  << "3. Run SP:16 / IS 456 benchmarks\n"
                  << "4. Run sample demo\n"
                  << "0. Exit\n> ";
        int ch = -1;
        if (!(std::cin >> ch) || ch == 0) break;

        try {
            if (ch == 1) {
                BeamSpec s;
                int fy = 500, sup = 2;
                std::cout << "b (mm): "; std::cin >> s.b;
                std::cout << "D (mm): "; std::cin >> s.D;
                std::cout << "Effective cover (mm): "; std::cin >> s.d_cover;
                std::cout << "Compression cover d' (mm): "; std::cin >> s.d_prime;
                std::cout << "Span (m): "; std::cin >> s.span_m;
                std::cout << "Support (1=Cantilever, 2=SSB, 3=Continuous): "; std::cin >> sup;
                s.support = parse_support(std::to_string(sup));
                std::cout << "fck (MPa): "; std::cin >> s.fck;
                std::cout << "fy (250/415/500/550): "; std::cin >> fy;
                s.fy = parse_grade(fy);
                std::cout << "Mu (kN-m): "; std::cin >> s.Mu_knm;
                std::cout << "Vu (kN): "; std::cin >> s.Vu_kn;
                std::cout << "Main bar dia (mm): "; std::cin >> s.main_dia;
                std::cout << "Stirrup dia (mm): "; std::cin >> s.stirrup_dia;
                print_design(design_beam(s));
            } else if (ch == 2) {
                double b, D, dc, dp, fck, Ast, Asc;
                int fy;
                std::cout << "b (mm): "; std::cin >> b;
                std::cout << "D (mm): "; std::cin >> D;
                std::cout << "Tension cover (mm): "; std::cin >> dc;
                std::cout << "Compression cover d' (mm): "; std::cin >> dp;
                std::cout << "fck (MPa): "; std::cin >> fck;
                std::cout << "fy (250/415/500/550): "; std::cin >> fy;
                std::cout << "Ast (mm^2): "; std::cin >> Ast;
                std::cout << "Asc (mm^2): "; std::cin >> Asc;
                auto g = parse_grade(fy);
                print_analysis(analyze_section(b, D, dc, dp, fck, g, Ast, Asc), b, D, fck, g, Ast, Asc);
            } else if (ch == 3) {
                print_benchmarks(run_benchmarks());
            } else if (ch == 4) {
                run_demo();
            }
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << "\n";
        }
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc == 1) {
            interactive();
            return 0;
        }
        std::string cmd = argv[1];
        if (cmd == "--benchmarks") {
            auto cases = run_benchmarks();
            print_benchmarks(cases);
            for (const auto& c : cases) {
                if (!c.pass) return 1;
            }
            return 0;
        }
        if (cmd == "--demo") {
            run_demo();
            return 0;
        }
        if (cmd == "--design" && argc >= 11) {
            BeamSpec s;
            s.b = std::stod(argv[2]);
            s.D = std::stod(argv[3]);
            s.d_cover = std::stod(argv[4]);
            s.d_prime = s.d_cover;
            s.fck = std::stod(argv[5]);
            s.fy = parse_grade(std::stoi(argv[6]));
            s.Mu_knm = std::stod(argv[7]);
            s.Vu_kn = std::stod(argv[8]);
            s.span_m = std::stod(argv[9]);
            s.support = parse_support(argv[10]);

            auto res = design_beam(s);
            print_design(res);
            if (argc >= 13 && std::string(argv[11]) == "--csv") {
                if (write_csv(res, argv[12])) {
                    std::cout << "Saved CSV: " << argv[12] << "\n";
                }
            }
            return 0;
        }
        if (cmd == "--analyze" && argc >= 9) {
            double b = std::stod(argv[2]);
            double D = std::stod(argv[3]);
            double dc = std::stod(argv[4]);
            double dp = std::stod(argv[5]);
            double fck = std::stod(argv[6]);
            auto g = parse_grade(std::stoi(argv[7]));
            double Ast = std::stod(argv[8]);
            double Asc = (argc >= 10) ? std::stod(argv[9]) : 0.0;
            print_analysis(analyze_section(b, D, dc, dp, fck, g, Ast, Asc), b, D, fck, g, Ast, Asc);
            return 0;
        }
        usage();
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
