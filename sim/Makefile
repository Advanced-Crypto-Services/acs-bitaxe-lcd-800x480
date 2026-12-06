# Convenience wrapper around CMake for the LCD simulator.
#   make            build
#   make run        open the window (SCREEN=, FIXTURE=, THEME= optional)
#   make shot       headless PNG of one screen into out/
#   make shots      PNGs of every screen into out/
#   make watch      rebuild and relaunch on every save
BUILD   ?= build
SCREEN  ?= home
FIXTURE ?= fixtures/default.json
THEME   ?=
ZOOM    ?= 1
SIM      = $(BUILD)/lcd-sim
ARGS     = --screen $(SCREEN) --fixture $(FIXTURE) $(if $(THEME),--theme $(THEME))
JOBS    ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

.PHONY: all build run shot shots watch clean
all: build

$(BUILD)/Makefile:
	cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Debug

build: $(BUILD)/Makefile
	@cmake --build $(BUILD) -j $(JOBS)

run: build
	$(SIM) $(ARGS) --zoom $(ZOOM)

shot: build
	@mkdir -p out
	$(SIM) $(ARGS) --screenshot out/$(SCREEN).png

shots: build
	@mkdir -p out
	@for s in home mining activity bitcoin settings; do \
		$(SIM) --screen $$s --fixture $(FIXTURE) $(if $(THEME),--theme $(THEME)) --screenshot out/$$s.png || exit 1; \
	done

watch:
	@scripts/watch.sh $(ARGS) --zoom $(ZOOM)

clean:
	rm -rf $(BUILD) out
