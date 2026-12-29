# Used by mayhem/build.sh. Objects go under build/ (gitignored upstream) so `git clean -ffdX` resets them.
SRC ?= /mayhem
AUTOGEN := $(wildcard $(SRC)/src/autogen_airwin/*.cpp)
FUZZ_OBJS := $(patsubst $(SRC)/src/autogen_airwin/%.cpp,$(SRC)/build/fuzz/%.o,$(AUTOGEN)) $(SRC)/build/fuzz/airwin_consolidated_base.o $(SRC)/build/fuzz/registry.o
TEST_EFFECTS := Density Drive Slew Mojo
TEST_OBJS := $(foreach e,$(TEST_EFFECTS),$(SRC)/build/test/$(e).o $(SRC)/build/test/$(e)Proc.o) $(SRC)/build/test/airwin_consolidated_base.o $(SRC)/build/test/awtest.o

.PHONY: fuzzlib test
fuzzlib: $(SRC)/build/fuzz/libairwin.a
test: $(SRC)/build/test/awtest

$(SRC)/build/fuzz/libairwin.a: $(FUZZ_OBJS)
	rm -f $@ && ar rcs $@ $^

# The effects are generated Airwindows code that relies on integer wrap-around (LCG noise such as
# `rand()*-2147483647`, `noisesource*noisesource`) and on (int) casts of out-of-range floats in its
# dithers and quantisers, whatever the input. These two UBSan checks fired ~24 times across ~25 files
# on one pattern, so they are off for the effects only; every other UBSan check and ASan stay halting.
RELAX := -fno-sanitize=signed-integer-overflow,float-cast-overflow
# -fsanitize=fuzzer-no-link: SanCov on the effects, or libFuzzer sees only the harness (217 counters).
COV := $(if $(strip $(SANITIZER_FLAGS)),-fsanitize=fuzzer-no-link,)
$(SRC)/build/fuzz/%.o: $(SRC)/src/autogen_airwin/%.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 $(SANITIZER_FLAGS) $(RELAX) $(COV) $(DEBUG_FLAGS) -O1 -c $< -o $@
# PocketVerbsProc.cpp (627 KB) takes 15+ min and 5 GB at -O1 with ASan+UBSan; -O0 takes 7 s.
$(SRC)/build/fuzz/PocketVerbsProc.o: $(SRC)/src/autogen_airwin/PocketVerbsProc.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 $(SANITIZER_FLAGS) $(RELAX) $(COV) $(DEBUG_FLAGS) -O0 -c $< -o $@
$(SRC)/build/fuzz/airwin_consolidated_base.o: $(SRC)/src/airwin_consolidated_base.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 $(SANITIZER_FLAGS) $(COV) $(DEBUG_FLAGS) -O1 -c $< -o $@
$(SRC)/build/fuzz/registry.o: $(SRC)/mayhem/registry.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 $(SANITIZER_FLAGS) $(DEBUG_FLAGS) -O0 -I$(SRC)/src -c $< -o $@

# test build: NORMAL flags, no sanitizers
$(SRC)/build/test/%.o: $(SRC)/src/autogen_airwin/%.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 -O1 $(COVERAGE_FLAGS) -c $< -o $@
$(SRC)/build/test/airwin_consolidated_base.o: $(SRC)/src/airwin_consolidated_base.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 -O1 $(COVERAGE_FLAGS) -c $< -o $@
$(SRC)/build/test/awtest.o: $(SRC)/mayhem/awtest.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 -O1 $(COVERAGE_FLAGS) -c $< -o $@
$(SRC)/build/test/awtest: $(TEST_OBJS)
	$(CXX) $(COVERAGE_FLAGS) $^ -o $@
