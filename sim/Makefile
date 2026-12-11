# Convenience wrapper around CMake for the LCD simulator.
#   make            build
#   make run        open the window (SCREEN=, FIXTURE=, THEME= optional)
#   make shot       headless PNG of one screen into out/
#   make shots      PNGs of every screen into out/
#   make gallery    design-system PNGs (tokens, type, screens) for every theme
#   make design-system[-check]  keep the Design System artifact in sync
#   make figma-check  exit 1 if the Figma file needs a re-sync (figma-accept after)
#   make figma-payload TASK=screens   use_figma script for one Figma build task
#   make watch      rebuild and relaunch on every save
BUILD   ?= build
SCREEN  ?= home
FIXTURE ?= fixtures/default.json
THEME   ?=
ZOOM    ?= 1
SIM      = $(BUILD)/lcd-sim
ARGS     = --screen $(SCREEN) --fixture $(FIXTURE) $(if $(THEME),--theme $(THEME))
JOBS    ?= $(shell getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

.PHONY: all build run shot shots gallery design-system design-system-accept design-system-check figma-tree figma-check figma-accept figma-payload watch clean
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
	@for s in home mining activity bitcoin settings slots; do \
		$(SIM) --screen $$s --fixture $(FIXTURE) $(if $(THEME),--theme $(THEME)) --screenshot out/$$s.png || exit 1; \
	done

GALLERY_THEMES  = acs bitaxe-red jade blue solo-satoshi solo-mining-co tbc tbc-alt
GALLERY_SCREENS = tokens type home mining activity bitcoin settings slots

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

# Keep the Design System artifact in sync with the code (see sim/README.md):
#   make design-system                    phase 1: render, list changed images
#   make design-system BLOBS=f [INDEX=f]  phase 2: write files, list what to publish
#   make design-system-accept             after publishing: update the committed lock
#   make design-system-check              exit 1 if the artifact is out of date
design-system: build
	@python3 -I scripts/design_system.py $(if $(BLOBS),--blobs $(BLOBS)) $(if $(INDEX),--index $(INDEX))

design-system-accept:
	@python3 -I scripts/design_system.py --accept

design-system-check: build
	@python3 -I scripts/design_system.py --check

# The LVGL object tree of every screen state, for the Figma build.
figma-tree: build
	@mkdir -p out/tree
	@for s in home mining activity bitcoin settings slots; do $(SIM) --screen $$s --dump out/tree/$$s.json >/dev/null || exit 1; done
	@$(SIM) --screen slots --fixture fixtures/slots-jackpot.json --dump out/tree/slots-jackpot.json >/dev/null || exit 1
	@for f in overheat block-found; do $(SIM) --screen home --fixture fixtures/$$f.json --dump out/tree/$$f.json >/dev/null || exit 1; done

figma-check: figma-tree
	@python3 -I scripts/figma_sync.py --check

figma-accept: figma-tree
	@python3 -I scripts/figma_sync.py --accept

figma-payload: figma-tree
	@python3 -I scripts/figma_payload.py $(TASK)

watch:
	@scripts/watch.sh $(ARGS) --zoom $(ZOOM)

clean:
	rm -rf $(BUILD) out
