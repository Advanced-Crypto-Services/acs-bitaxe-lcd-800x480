# Convenience wrapper around CMake for the LCD simulator.
#   make            build
#   make run        open the window (SCREEN=, FIXTURE=, THEME= optional)
#   make shot       headless PNG of one screen into out/
#   make shots      PNGs of every screen into out/
#   make gallery    design-system PNGs (tokens, type, screens) for every theme
#   make design-system [BLOBS=file]  files for the Design System artifact
#   make watch      rebuild and relaunch on every save
BUILD   ?= build
SCREEN  ?= home
FIXTURE ?= fixtures/default.json
THEME   ?=
ZOOM    ?= 1
SIM      = $(BUILD)/lcd-sim
ARGS     = --screen $(SCREEN) --fixture $(FIXTURE) $(if $(THEME),--theme $(THEME))
JOBS    ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

.PHONY: all build run shot shots gallery design-system watch clean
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

GALLERY_THEMES  = acs bitaxe-red jade blue solo-satoshi solo-mining-co tbc tbc-alt
GALLERY_SCREENS = tokens type home mining activity bitcoin settings

# Themes whose assets are missing fall back to the default; skip them so a
# file name never claims a theme it does not show.
gallery: build
	@rm -rf out/gallery
	@for t in $(GALLERY_THEMES); do \
		for s in $(GALLERY_SCREENS); do \
			mkdir -p out/gallery/$$t; \
			$(SIM) --screen $$s --fixture $(FIXTURE) --theme $$t --strict-theme \
				--screenshot out/gallery/$$t/$$s.png >/dev/null 2>&1; rc=$$?; \
			if [ $$rc -eq 3 ]; then echo "[gallery] skip $$t (missing assets)"; rm -rf out/gallery/$$t; break; fi; \
			if [ $$rc -ne 0 ]; then echo "[gallery] $$t/$$s failed"; exit 1; fi; \
		done; \
		[ -d out/gallery/$$t ] && echo "[gallery] $$t"; \
	done; true

# Phase 1 renders and lists the images to upload; phase 2 (BLOBS=) writes the files.
design-system: build
	@python3 -I scripts/design_system.py $(if $(BLOBS),--blobs $(BLOBS))

watch:
	@scripts/watch.sh $(ARGS) --zoom $(ZOOM)

clean:
	rm -rf $(BUILD) out
