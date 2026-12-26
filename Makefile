# Makefile for Agentic Game Engine
# Wraps modern CMake targets for ergonomic developer workflows.

BUILD_DIR ?= build
BUILD_TYPE ?= Release
NUM_JOBS ?= $(shell nproc 2>/dev/null || echo 4)
SCOPE ?= consumer
MAX_BYTES ?=

.PHONY: all build configure test age-tool-test sprite-pipeline-test docs-check check context docs demo format clean help \
	tech-lighting tech-visuals tech-ui-physics tech-sprites-tilemaps tech-gameplay tech-composite-sprites tech-fps-25d \
	tut-01 tut-02 tut-03 tut-04 tut-05 tut-06 tut-07 tut-08 game-adventure game-platformer game-emberkeep

all: build

help:
	@echo "Agentic Game Engine Build System"
	@echo "--------------------------------"
	@echo "make configure       - Generate CMake configuration files"
	@echo "make build           - Build engine, tests, tools, and demos"
	@echo "make test            - Build and run unit tests"
	@echo "make age-tool-test   - Run developer CLI tooling plugin tests"
	@echo "make sprite-pipeline-test - Run sprite_pipeline normalization, socket & atlas tests"
	@echo "make docs-check      - Validate Markdown links, stale tokens & header symbols"
	@echo "make check           - Run architecture DAG, documentation, and API digest checks"
	@echo "make context         - Pack scoped agent context (SCOPE=consumer|renderer|ecs|..., MAX_BYTES=N)"
	@echo "make docs            - Generate HTML API docs via Doxygen (if installed)"
	@echo "make demo            - Run Tutorial 01 (tut_01_hello_app)"
	@echo "make tech-lighting   - Run 2D lighting & post-processing tech demo"
	@echo "make tech-visuals    - Run materials, particles, tilemap & audio tech demo"
	@echo "make tech-ui-physics - Run anchored UI, Camera2D & spatial physics tech demo"
	@echo "make tech-sprites-tilemaps - Run sprite sheets, multi-layer tilemaps & scene serialization demo"
	@echo "make tech-gameplay   - Run Tier 1 gameplay sandbox (DebugDraw2D, scene stack, timers, kOneWay, culling, parallax)"
	@echo "make tech-composite-sprites - Run ECS-agnostic composite sprite & socket pipeline tech demo"
	@echo "make tech-fps-25d    - Run opt-in 2.5D StaticMesh3D, BillboardRenderer & mouse-look sandbox"
	@echo "make tut-01..08      - Run guided tutorial demos 01..08"
	@echo "make game-adventure  - Run Top-Down Action Adventure game demo"
	@echo "make game-platformer - Run 2D Platformer game demo"
	@echo "make game-emberkeep  - Run Emberkeep top-down lantern roguelike showcase"
	@echo "make format          - Run clang-format on all C++ source and header files"
	@echo "make clean           - Remove the build directory"

configure:
	cmake -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

build: configure
	cmake --build $(BUILD_DIR) --parallel $(NUM_JOBS)

test: build
	ctest --test-dir $(BUILD_DIR) --output-on-failure

age-tool-test:
	python3 -m unittest discover -s tools/age_cli/tests -v

sprite-pipeline-test:
	python3 -m unittest discover -s tools/sprite_pipeline/tests -v

docs-check:
	python3 scripts/check_docs.py

check:
	python3 scripts/check_architecture.py
	python3 scripts/check_docs.py
	python3 scripts/gen_api_digest.py --check

context:
	@python3 scripts/pack_context.py --scope $(SCOPE) $(if $(MAX_BYTES),--max-bytes $(MAX_BYTES),)

docs:
	@if command -v doxygen >/dev/null 2>&1; then \
		mkdir -p build/docs && doxygen Doxyfile && \
		echo "Doxygen HTML docs generated under build/docs/html"; \
	else \
		echo "doxygen not installed; skipping HTML generation (install via: sudo apt install doxygen)."; \
	fi

demo: build
	./$(BUILD_DIR)/demos/tut_01_hello_app

tech-lighting: build
	./$(BUILD_DIR)/demos/tech_lighting

tech-visuals: build
	./$(BUILD_DIR)/demos/tech_visuals_audio

tech-ui-physics: build
	./$(BUILD_DIR)/demos/tech_ui_camera_physics

tech-sprites-tilemaps: build
	./$(BUILD_DIR)/demos/tech_sprites_tilemaps

tech-gameplay: build
	./$(BUILD_DIR)/demos/tech_gameplay_sandbox

tech-composite-sprites: build
	./$(BUILD_DIR)/demos/tech_composite_sprites

tech-fps-25d: build
	./$(BUILD_DIR)/demos/tech_fps_25d_sandbox

tut-01: build
	./$(BUILD_DIR)/demos/tut_01_hello_app

tut-02: build
	./$(BUILD_DIR)/demos/tut_02_ecs_physics_camera

tut-03: build
	./$(BUILD_DIR)/demos/tut_03_lua_hierarchy_events

tut-04: build
	./$(BUILD_DIR)/demos/tut_04_tilemap_and_lighting

tut-05: build
	./$(BUILD_DIR)/demos/tut_05_virtual_res_and_ui

tut-06: build
	./$(BUILD_DIR)/demos/tut_06_composite_sprites_audio

tut-07: build
	./$(BUILD_DIR)/demos/tut_07_astar_and_serialization

tut-08: build
	./$(BUILD_DIR)/demos/tut_08_debug_draw_and_console

game-adventure: build
	./$(BUILD_DIR)/demos/game_action_adventure

game-platformer: build
	./$(BUILD_DIR)/demos/game_platformer

game-emberkeep: build
	./$(BUILD_DIR)/demos/game_emberkeep

format:
	@if command -v clang-format >/dev/null 2>&1; then \
		find include src tests demos tools -name "*.h" -o -name "*.cpp" | xargs clang-format -i; \
		echo "Formatting complete."; \
	else \
		echo "Error: clang-format is not installed or not in PATH."; \
		exit 1; \
	fi

clean:
	rm -rf $(BUILD_DIR)
