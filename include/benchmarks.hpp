#pragma once

#include <string>
#include <vector>

struct BenchmarkCase {
    int id;
    std::string label;
    std::string metric;
    std::string unit;
    double got;
    double expected;
    double err_pct;
    bool pass;
};

std::vector<BenchmarkCase> run_benchmarks();
void print_benchmarks(const std::vector<BenchmarkCase>& cases);
