# ============================================================================
# AUPL Build System
#
#   make                     build the compiler (build/cmp/aupl)
#   make vm                  build the VM (build/vm/aupl-vm)
#   make lib                 build the native library tests (build/lib/auplib)
#   make shaders             compile every shader in shaders/ to .spv
#   make run PROJECT=pong    compile examples/pong to C++, build and run it
#   make run-vm PROJECT=pong compile examples/pong to bytecode and run it in the VM
#   make clean               remove build/ and every examples/*/build/
#
# Variables: PROJECT (default terminal_rpg), CXX, OPT, DEBUG, THIRDPARTY, -j N.
# Header dependencies are tracked, so editing a .hpp rebuilds what includes it.
# ============================================================================

CXX        ?= g++
OPT        ?= -O3 -flto=auto
DEBUG      ?= -g3
THIRDPARTY ?= thirdparty
PROJECT    ?= terminal_rpg

WARNINGS := \
	-Wall \
	-Wextra \
	-Wconversion \
	-Werror=return-type \
	-Wold-style-cast \
	-Wnon-virtual-dtor \
	-Wsuggest-override \
	-Wduplicated-cond \
	-Wlogical-op \
	-Wunused-result \
	-Wunused-value \
	-Wunused-function

BLACKLISTED_WARNINGS :=

LIBS := \
	-lncurses \
	-lglfw \
	-lvulkan \
	-ldl \
	-lpthread \
	-lX11 \
	-lXxf86vm \
	-lXrandr \
	-lXi \
	-lSDL2

ifeq ($(wildcard $(THIRDPARTY)/stb/stb_image.h),)
ifeq ($(filter clean,$(MAKECMDGOALS)),)
$(error $(THIRDPARTY)/stb is empty: run 'git submodule update --init' (or pass THIRDPARTY=<dir with stb/>))
endif
endif

# ============================================================================
# Sources
# ============================================================================

# every directory holding a header, outside build output and third-party code
INCLUDE_DIRS := $(shell find . \( -path ./thirdparty -o -path ./build -o -path ./examples \
	-o -path ./.git -o -path ./.claude \) -prune -o -type f \( -name '*.h' -o -name '*.hpp' \) \
	-printf '%h\n' | sort -u)

CPPFLAGS := -isystem $(THIRDPARTY) $(addprefix -I,$(INCLUDE_DIRS)) -MMD -MP
CXXFLAGS := -std=c++23 $(OPT) $(DEBUG)
LDFLAGS  := $(OPT) -Wl,--gc-sections

LIB_SRC := $(shell find vm/native -name '*.cpp') lib_main.cpp
VM_LIB  := $(shell find vm -name '*.cpp')
VM_SRC  := $(VM_LIB) vm_main.cpp
CMP_SRC := $(shell find compiler -name '*.cpp') $(VM_LIB) cmp_main.cpp

LIB_OBJ := $(patsubst %.cpp,build/lib/%.o,$(LIB_SRC))
VM_OBJ  := $(patsubst %.cpp,build/vm/%.o,$(VM_SRC))
CMP_OBJ := $(patsubst %.cpp,build/cmp/%.o,$(CMP_SRC))

COMPILER := build/cmp/aupl
VM       := build/vm/aupl-vm
LIBTEST  := build/lib/auplib

SHADERS     := $(filter-out %.spv,$(wildcard shaders/*))
SHADERS_SPV := $(addsuffix .spv,$(SHADERS))

# generated program for PROJECT
PROJECT_DIR := examples/$(PROJECT)
PROJECT_SRC := $(shell find $(PROJECT_DIR) -name '*.aupl' 2>/dev/null)
GEN_DIR     := $(PROJECT_DIR)/build
GEN_CPP     := $(GEN_DIR)/cpp/output.cpp
GEN_OBJ     := $(GEN_DIR)/cpp/output.o
GEN_EXE     := $(GEN_DIR)/cpp/aupl
GEN_BC      := $(GEN_DIR)/$(PROJECT).auplc

# ============================================================================
# Targets
# ============================================================================

.PHONY: all compiler cmp vm lib shaders cpp bytecode run run-vm build-all clean rebuild

all: compiler

compiler cmp: $(COMPILER)
vm: $(VM)
lib: $(LIBTEST)
shaders: $(SHADERS_SPV)
cpp: $(GEN_EXE)
bytecode: $(GEN_BC)

build-all: compiler vm lib

run: $(GEN_EXE) shaders
	./$(GEN_EXE)

run-vm: $(VM) $(GEN_BC) shaders
	./$(VM) $(GEN_BC)

clean:
	rm -rf build examples/*/build

rebuild: clean
	$(MAKE) build-all

# ============================================================================
# Linking
# ============================================================================

$(COMPILER): $(CMP_OBJ)
	@printf '\033[34m[LINK]\033[0m compiler\n'
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)

$(VM): $(VM_OBJ)
	@printf '\033[34m[LINK]\033[0m vm\n'
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)

$(LIBTEST): $(LIB_OBJ)
	@printf '\033[34m[LINK]\033[0m lib\n'
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)

# the generated program reuses the VM's objects (same -DVM_ONLY flags) minus its main
$(GEN_EXE): $(filter-out build/vm/vm_main.o,$(VM_OBJ)) $(GEN_OBJ)
	@printf '\033[34m[LINK]\033[0m $(PROJECT) (C++)\n'
	$(CXX) $(LDFLAGS) $^ -o $@ $(LIBS)
	@printf '\033[36m[BUILT]\033[0m $@\n'

# ============================================================================
# Compiling
# ============================================================================

build/cmp/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) $(CPPFLAGS) -DCOMPILER $(WARNINGS) $(BLACKLISTED_WARNINGS) $< -o $@

build/vm/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) $(CPPFLAGS) -DVM_ONLY $(WARNINGS) $(BLACKLISTED_WARNINGS) $< -o $@

build/lib/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) -c $(CXXFLAGS) $(CPPFLAGS) $(WARNINGS) $(BLACKLISTED_WARNINGS) $< -o $@

$(GEN_OBJ): $(GEN_CPP)
	$(CXX) -c $(CXXFLAGS) $(CPPFLAGS) -DVM_ONLY -Werror=return-type $< -o $@

# ============================================================================
# AUPL code generation
# ============================================================================

# -o is a directory for C++ output but a file stem for bytecode (the compiler appends
# .auplc), so these are separate runs
$(GEN_CPP): $(COMPILER) $(PROJECT_SRC)
	@test -d $(PROJECT_DIR) || { echo "Project not found: $(PROJECT_DIR)"; exit 1; }
	@mkdir -p $(@D)
	@printf '\033[34m[AUPL]\033[0m $(PROJECT) -> C++\n'
	./$(COMPILER) --gen-no-bc --gen-cpp -o $(GEN_DIR) $(PROJECT_DIR)

$(GEN_BC): $(COMPILER) $(PROJECT_SRC)
	@test -d $(PROJECT_DIR) || { echo "Project not found: $(PROJECT_DIR)"; exit 1; }
	@mkdir -p $(@D)
	@printf '\033[34m[AUPL]\033[0m $(PROJECT) -> bytecode\n'
	./$(COMPILER) -o $(basename $@) $(PROJECT_DIR)

shaders/%.spv: shaders/%
	glslc $< -o $@

-include $(LIB_OBJ:.o=.d) $(VM_OBJ:.o=.d) $(CMP_OBJ:.o=.d) $(GEN_OBJ:.o=.d)
