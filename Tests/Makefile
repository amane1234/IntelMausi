# Host tests of IntelMausiCoreRust against the code it replaced (CoreReference.hpp).
#   make -C Tests test                 # needs cargo (rustup) on PATH
#   make -C Tests test CASES=1000000
CXX ?= c++
CASES ?= 200000
SAN = -fsanitize=address,undefined -fno-sanitize-recover=undefined
CXXFLAGS = -std=c++17 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare $(SAN)
RUST_OBJ = ../IntelMausiCoreRust/target/obj/intelmausi_core.o
RUST_SRC = $(wildcard ../IntelMausiCoreRust/src/*.rs)

all: test

build/rust-object: $(RUST_SRC) ../IntelMausiCoreRust/build-object.sh
	cd ../IntelMausiCoreRust && ./build-object.sh
	mkdir -p build && touch $@

build/core_diff: CoreDiff.cpp CoreReference.hpp CoreCompat.h ../IntelMausiEthernet/mausi_core.h ../IntelMausiEthernet/defines.h build/rust-object
	$(CXX) $(CXXFLAGS) CoreDiff.cpp $(RUST_OBJ) -o $@

test: build/core_diff
	cd ../IntelMausiCoreRust && cargo test --lib
	CASES=$(CASES) ./build/core_diff

clean:
	rm -rf build ../IntelMausiCoreRust/target

.PHONY: all test clean
