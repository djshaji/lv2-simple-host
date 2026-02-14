# Makefile for LV2 Simple Host Library

# Compiler settings
CXX = g++
CXXFLAGS = -std=c++11 -Wall -Wextra -fPIC -g $(shell pkg-config --cflags lilv-0)
LDFLAGS = $(shell pkg-config --libs lilv-0) -lstdc++ -lm

# Build type (debug or release)
BUILD ?= release

ifeq ($(BUILD),debug)
    CXXFLAGS += -O0 -DDEBUG
else
    CXXFLAGS += -O3 -DNDEBUG
endif

# Targets
LIB_NAME = lv2_simple_host
LIB_SHARED = lib$(LIB_NAME).so
LIB_STATIC = lib$(LIB_NAME).a
EXAMPLE = lv2_example
HOST = lv2_host
TEST = test
TEST_JACK = test-jack
GTK4_HOST = lv2_gtk4_host
GTK4_HDR = lv2_gtk4_host.h

# Source files
LIB_SRC = lv2_simple_host.cpp
LIB_HDR = lv2_simple_host.h
LIB_OBJ = lv2_simple_host.o
EXAMPLE_SRC = lv2_example.cpp
HOST_SRC = lv2_host.cpp
TEST_SRC = test.cc
TEST_JACK_SRC = test-jack.cpp
GTK4_SRC = lv2_gtk4_host.cpp lv2_gtk4_main.cpp
GTK4_OBJ = lv2_gtk4_host.o

# GTK4 build flags (check if available)
GTK4_CFLAGS = $(shell pkg-config --cflags gtk4 2>/dev/null)
GTK4_LIBS = $(shell pkg-config --libs gtk4 2>/dev/null)
HAS_GTK4 = $(shell pkg-config --exists gtk4 && echo 1 || echo 0)

# JACK build flags (check if available)
JACK_CFLAGS = $(shell pkg-config --cflags jack 2>/dev/null)
JACK_LIBS = $(shell pkg-config --libs jack 2>/dev/null)
HAS_JACK = $(shell pkg-config --exists jack && echo 1 || echo 0)

# Conditional flags for JACK support
ifeq ($(HAS_JACK),1)
GTK4_CFLAGS += -DENABLE_JACK
GTK4_LIBS += $(JACK_LIBS)
endif

# Default target
ifeq ($(HAS_GTK4),1)
all: lib example host gtk4-host
else
all: lib example host
endif

# Build shared library
lib: $(LIB_SHARED) $(LIB_STATIC)

# Compile object file
$(LIB_OBJ): $(LIB_SRC) $(LIB_HDR)
	$(CXX) $(CXXFLAGS) -c $(LIB_SRC) -o $(LIB_OBJ)

# Build shared library
$(LIB_SHARED): $(LIB_OBJ)
	$(CXX) -shared -o $(LIB_SHARED) $(LIB_OBJ) $(LDFLAGS)
	@echo "Built shared library: $(LIB_SHARED)"

# Build static library
$(LIB_STATIC): $(LIB_OBJ)
	ar rcs $(LIB_STATIC) $(LIB_OBJ)
	@echo "Built static library: $(LIB_STATIC)"

# Build example (linked against shared library)
example: $(LIB_SHARED) $(EXAMPLE_SRC)
	$(CXX) $(CXXFLAGS) $(EXAMPLE_SRC) -o $(EXAMPLE) -L. -l:$(LIB_SHARED) $(LDFLAGS)
	@echo "Built example: $(EXAMPLE)"
	@echo "Run with: LD_LIBRARY_PATH=. ./$(EXAMPLE)"

# Build example (statically linked)
example-static: $(LIB_STATIC) $(EXAMPLE_SRC)
	$(CXX) $(CXXFLAGS) $(EXAMPLE_SRC) -o $(EXAMPLE) $(LIB_STATIC) $(LDFLAGS)
	@echo "Built statically-linked example: $(EXAMPLE)"

# Build host application (linked against shared library)
host: $(LIB_SHARED) $(HOST_SRC)
	$(CXX) $(CXXFLAGS) $(HOST_SRC) -o $(HOST) -L. -l:$(LIB_SHARED) $(LDFLAGS)
	@echo "Built host application: $(HOST)"
	@echo "Run with: LD_LIBRARY_PATH=. ./$(HOST)"

# Build test application (linked against shared library)
test: $(LIB_SHARED) $(TEST_SRC)
	$(CXX) $(CXXFLAGS) $(TEST_SRC) -o $(TEST) -L. -l:$(LIB_SHARED) $(LDFLAGS)
	@echo "Built test application: $(TEST)"
	@echo "Run with: LD_LIBRARY_PATH=. ./$(TEST)"

# Build JACK test application (if JACK is available)
test-jack: $(LIB_SHARED) $(TEST_JACK_SRC)
ifeq ($(HAS_JACK),1)
	$(CXX) $(CXXFLAGS) $(JACK_CFLAGS) $(TEST_JACK_SRC) -o $(TEST_JACK) -L. -l:$(LIB_SHARED) $(LDFLAGS) $(JACK_LIBS) -g
	@echo "Built JACK test application: $(TEST_JACK)"
	@echo "Run with: LD_LIBRARY_PATH=. ./$(TEST_JACK)"
else
	@echo "JACK not found - skipping test-jack build"
	@echo "Install with: sudo apt install libjack-dev"
endif

# Build GTK4 host (if GTK4 is available)
gtk4-host: $(LIB_SHARED) $(GTK4_SRC) $(GTK4_HDR)
ifeq ($(HAS_GTK4),1)
	$(CXX) $(CXXFLAGS) $(GTK4_CFLAGS) $(GTK4_SRC) -o $(GTK4_HOST) -L. -l:$(LIB_SHARED) $(LDFLAGS) $(GTK4_LIBS)
	@echo "Built GTK4 host: $(GTK4_HOST)"
	@echo "Run with: LD_LIBRARY_PATH=. ./$(GTK4_HOST)"
else
	@echo "GTK4 not found - skipping GTK4 host build"
	@echo "Install with: sudo apt install libgtk-4-dev"
endif

# Run example
run: example
	LD_LIBRARY_PATH=. ./$(EXAMPLE)

# Run host
run-host: host
	LD_LIBRARY_PATH=. ./$(HOST)

# Run test
run-test: test
	LD_LIBRARY_PATH=. ./$(TEST)

# Run JACK test
run-test-jack: test-jack
ifeq ($(HAS_JACK),1)
	./$(TEST_JACK)
else
	@echo "JACK test not available"
endif

# Run GTK4 host
run-gtk4-host: gtk4-host
ifeq ($(HAS_GTK4),1)
	LD_LIBRARY_PATH=. ./$(GTK4_HOST)
else
	@echo "GTK4 host not available"
endif

# Install library (requires sudo)
install: $(LIB_SHARED) $(LIB_STATIC)
	install -d $(DESTDIR)/usr/local/lib
	install -m 755 $(LIB_SHARED) $(DESTDIR)/usr/local/lib/
	install -m 644 $(LIB_STATIC) $(DESTDIR)/usr/local/lib/
	install -d $(DESTDIR)/usr/local/include
	install -m 644 $(LIB_HDR) $(DESTDIR)/usr/local/include/
	ldconfig
	@echo "Library installed to /usr/local"

# Uninstall library
uninstall:
	rm -f $(DESTDIR)/usr/local/lib/$(LIB_SHARED)
	rm -f $(DESTDIR)/usr/local/lib/$(LIB_STATIC)
	rm -f $(DESTDIR)/usr/local/include/$(LIB_HDR)
	ldconfig
	@echo "Library uninstalled"

# Clean build artifacts
clean:
	rm -f $(LIB_OBJ) $(LIB_SHARED) $(LIB_STATIC) $(EXAMPLE) $(HOST) $(TEST) $(TEST_JACK) $(GTK4_HOST) $(GTK4_OBJ)
	@echo "Cleaned build artifacts"

# Check dependencies
check-deps:
	@echo "Checking for required dependencies..."
	@pkg-config --exists lilv-0 && echo "✓ lilv-0 found" || echo "✗ lilv-0 NOT FOUND (install liblilv-dev)"
	@pkg-config --exists lv2 && echo "✓ lv2 found" || echo "✗ lv2 NOT FOUND (install lv2-dev)"
	@which $(CXX) > /dev/null && echo "✓ $(CXX) found" || echo "✗ $(CXX) NOT FOUND"
	@echo ""
	@echo "Optional dependencies:"
	@pkg-config --exists gtk4 && echo "✓ GTK4 found (gtk4-host will be built)" || echo "⚠ GTK4 NOT FOUND (install libgtk-4-dev for GUI support)"
	@pkg-config --exists jack && echo "✓ JACK found (audio support enabled)" || echo "⚠ JACK NOT FOUND (install libjack-dev for audio support)"

# Show build variables
info:
	@echo "Build configuration:"
	@echo "  CXX       = $(CXX)"
	@echo "  CXXFLAGS  = $(CXXFLAGS)"
	@echo "  LDFLAGS   = $(LDFLAGS)"
	@echo "  BUILD     = $(BUILD)"
	@echo "  HAS_GTK4  = $(HAS_GTK4)"
	@echo "  HAS_JACK  = $(HAS_JACK)"
	@echo ""
	@echo "Targets:"
	@echo "  make all              - Build library, example, and host (+ GTK4 if available)"
	@echo "  make lib              - Build shared and static library"
	@echo "  make example          - Build example program"
	@echo "  make host             - Build interactive host application"
	@echo "  make gtk4-host        - Build GTK4 graphical host (if GTK4 available)"
	@echo "  make run              - Build and run example"
	@echo "  make run-host         - Build and run host application"
	@echo "  make run-gtk4-host    - Build and run GTK4 host"
	@echo "  make install          - Install library system-wide"
	@echo "  make clean            - Remove build artifacts"
	@echo "  make check-deps       - Check for required dependencies"

# Debug build
debug:
	$(MAKE) BUILD=debug all

# Help
help: info

.PHONY: all lib example example-static host test test-jack gtk4-host run run-host run-test run-test-jack run-gtk4-host install uninstall clean check-deps info debug help
