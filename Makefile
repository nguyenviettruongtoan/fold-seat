CXX ?= g++
CXXFLAGS ?= -std=c++20 -O3 -Wall -Wextra -Wpedantic
HEADERS := $(wildcard src/*.hpp)
.PHONY: test demo study
build/foldseat: src/main.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@
build/test: tests/test.cpp $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -Isrc $< -o $@
test: build/test build/foldseat
	./build/test
	python3 tests/smoke.py
demo: build/foldseat
	mkdir -p out
	./build/foldseat examples/box.obj 17 out/box.svg
study: build/foldseat
	python3 study/run.py
