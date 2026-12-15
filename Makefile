CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
RUNS ?= 1000

test: build/test_oven
	./build/test_oven $(RUNS)

build/test_oven: test/test_oven.cpp test/oven_sim.h src/oven_controller.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -Isrc -o $@ $<

clean:
	rm -rf build

.PHONY: test clean
