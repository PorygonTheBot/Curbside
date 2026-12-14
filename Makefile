# Curbside / Hudson Run -- Linux, C++17, OpenGL 3.3, X11.
# On macOS use ./build.sh (CMake); this Makefile is Linux-only.
#
#   make            build ./Curbside (release, parallel: make -j)
#   make test       build and run the headless simulation checks
#   make smoke      GPU integration check (needs a display)
#   make launch     window and event loop only, thirty frames (needs a display)
#   make run        build and launch the game
#   make debug      unoptimised build with debug info into build/debug
#   make clean      remove build outputs

ifeq ($(shell uname -s),Darwin)
$(error macOS builds use ./build.sh (CMake). This Makefile is Linux/X11 only.)
endif

TARGET   := Curbside
CXX      ?= g++
BUILD    ?= release

CXXFLAGS_release := -O2
CXXFLAGS_debug   := -O0 -g
WARNINGS := -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers

CPPFLAGS += -Isrc -MMD -MP
CXXFLAGS += -std=c++17 $(CXXFLAGS_$(BUILD)) $(WARNINGS)
LDLIBS   += -lX11 -lGL -ldl -pthread

OBJDIR := build/$(BUILD)
SRCS   := $(shell find src -name '*.cpp' | sort)
OBJS   := $(SRCS:src/%.cpp=$(OBJDIR)/%.o)
DEPS   := $(OBJS:.o=.d)

ifeq ($(BUILD),debug)
  OUTPUT := $(OBJDIR)/$(TARGET)
else
  OUTPUT := $(TARGET)
endif

.PHONY: all test smoke launch run debug clean
all: $(OUTPUT)

$(OUTPUT): $(OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ -o $@ $(LDLIBS)

$(OBJDIR)/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: $(OUTPUT)
	./$(OUTPUT) --test

smoke: $(OUTPUT)
	./$(OUTPUT) --smoke

launch: $(OUTPUT)
	./$(OUTPUT) --launch-check

run: $(OUTPUT)
	./$(OUTPUT)

debug:
	$(MAKE) BUILD=debug

clean:
	rm -rf build $(TARGET)

-include $(DEPS)
