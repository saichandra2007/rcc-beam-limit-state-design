CXX := clang++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2 -Iinclude

CORE_SRCS := src/is456.cpp src/beam.cpp src/benchmarks.cpp
CORE_OBJS := $(CORE_SRCS:.cpp=.o)

all: rcc_design

rcc_design: $(CORE_OBJS) src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

run_tests: $(CORE_OBJS) tests/test_beam.o
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: run_tests
	./run_tests

benchmarks: rcc_design
	./rcc_design --benchmarks

demo: rcc_design
	./rcc_design --demo

clean:
	rm -f $(CORE_OBJS) src/main.o tests/test_beam.o rcc_design run_tests
