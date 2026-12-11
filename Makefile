CXX ?= g++
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wpedantic -Wno-maybe-uninitialized -Iinclude
HEADLESS_FLAGS := -DGRAVION_HEADLESS

CORE_SRCS := src/lexer.cpp src/parser.cpp src/compiler.cpp src/physics.cpp src/vm.cpp src/renderer.cpp

.PHONY: all headless test clean

all: headless

headless:
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(HEADLESS_FLAGS) $(CORE_SRCS) src/main.cpp -o build/gravion
	$(CXX) $(CXXFLAGS) $(HEADLESS_FLAGS) $(CORE_SRCS) tests/test_gravion.cpp -o build/gravion_tests

test: headless
	./build/gravion_tests

clean:
	rm -rf build
