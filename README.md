# RCC Beam Limit State Design & Analysis (IS 456:2000)

A C++17 command-line tool I wrote to automate **IS 456:2000** limit state calculations for rectangular reinforced concrete beams instead of repeating manual SP:16 chart lookups.

## What It Does

- **Flexural design (`design_flexure`):** Checks $M_u$ against $M_{u,\lim}$ and designs either a singly or doubly reinforced rectangular section ($x_u$, $A_{st}$, $A_{sc}$). Uses the IS 456 Fig. 23B (Table A) inelastic steel curve to compute compression steel stress $f_{sc}$ and deducts displaced concrete stress $f_{cc}$.
- **Section analysis (`analyze_section`):** Given existing steel areas $(A_{st}, A_{sc})$, solves force equilibrium $C_c(x_u) + C_s(x_u) = T(x_u)$ by bisection to find the neutral axis depth, steel strains, failure mode (under-reinforced, balanced, or over-reinforced), and moment capacity.
- **Shear design (`design_shear`):** Computes $\tau_v$, $\tau_c$ (Table 19 fit), and $\tau_{c,\max}$ (Table 20), caps stirrup $f_y$ at $415\text{ MPa}$ per Cl. 40.4, and selects 2-legged vertical stirrup spacing within Cl. 26.5.1.6 limits.
- **Deflection & detailing checks:** Verifies span-to-effective-depth ratios per Cl. 23.2.1 (Fig. 4 $k_t$, Fig. 5 $k_c$), minimum/maximum tension steel, side-face reinforcement ($D > 750\text{ mm}$), and single-layer bar spacing.
- **SP:16 / IS 456 checks:** Includes 12 reference cases comparing computed outputs against SP:16 tables and hand calculations.

## Build and Run

```bash
make
make test
./rcc_design --benchmarks
./rcc_design --demo
```

CLI usage examples:

```bash
# Interactive menu
./rcc_design

# Direct design (b=300, D=550, cover=50, M25, Fe500, Mu=180 kN-m, Vu=135 kN, L=6.0 m, SSB)
./rcc_design --design 300 550 50 25 500 180 135 6.0 ssb --csv out.csv

# Strain-compatibility analysis (Ast=1885 mm^2, Asc=628 mm^2)
./rcc_design --analyze 300 550 50 50 25 500 1885 628
```

## Current Scope / Limitations

- Handles rectangular beam sections only (flanged T/L-beams and torsion reinforcement per Cl. 41 are not implemented yet).
- Assumes 2-legged vertical stirrups (`#8`, `#10`, `#12`); inclined stirrups and bent-up bars are not included.
