CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
HEADERS = src/allocators.hpp src/cache.hpp

.PHONY: run test clean

run: build/benchmark
	./build/benchmark

test: build/tests
	./build/tests

build/benchmark: src/benchmark.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

build/tests: tests/tests.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	rm -rf build
