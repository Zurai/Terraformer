cmake_minimum_required(VERSION 3.20)
project(Terraformer C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Release pin for lobby matching. Release builds stamp the VERSION file so two
# peers can prove they are the same build; everything else stamps "dev".
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" _GAME_VER_RAW)
string(STRIP "${_GAME_VER_RAW}" GAME_RELEASE_VERSION)
# A raised version has to reach a build folder that exists already.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
set(SNESRECOMP_BUILD_VERSION "" CACHE STRING
    "Lobby release pin (empty = Release uses VERSION, else dev)")
if(SNESRECOMP_BUILD_VERSION STREQUAL "")
    get_property(_is_multi GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(_is_multi)
        set(SNESRECOMP_BUILD_VERSION "$<IF:$<CONFIG:Release>,${GAME_RELEASE_VERSION},dev>")
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        set(SNESRECOMP_BUILD_VERSION "${GAME_RELEASE_VERSION}")
    else()
        set(SNESRECOMP_BUILD_VERSION "dev")
    endif()
endif()

set(SNESRECOMP_ROOT "${CMAKE_SOURCE_DIR}/snesrecomp" CACHE PATH
    "Path to the snesrecomp checkout used by this game")
if(NOT EXISTS "${SNESRECOMP_ROOT}/runner/runner.cmake")
    message(FATAL_ERROR
        "snesrecomp submodule missing at ${SNESRECOMP_ROOT}.\n"
        "Run: git submodule update --init --recursive")
endif()
# Mod packages are part of every project, not an option. The launcher's Mods
# page, the .snesmod loader, the trusted-plugin registry and netplay's mod-set
# gate all hang off this one switch; a build without it cannot exchange mods
# with a peer that has them, and the framework says so at every lobby init.
# Must precede the include: runner.cmake reads it to add the loader sources.
set(SNESRECOMP_ENABLE_MODS ON CACHE BOOL
    "Mod package loader + trusted plugins (required for every title)" FORCE)
include(${SNESRECOMP_ROOT}/runner/runner.cmake)

include(src/terra_rando.cmake)

add_executable(Terraformer
    ${SNESRECOMP_RUNNER_SOURCES}
    src/main.c
    src/host_contract.c
    src/game_rtl.c
    src/terra_region.c
    src/terra_cop_trace.c
    src/terra_chest.c
    src/terra_gift.c
    src/terra_ui.cpp
    src/terra_ui_bug.cpp
    src/terra_ui_controls.cpp
    src/terra_ui_cosmetics.cpp
    src/terra_ui_dev.cpp
    src/terra_ui_menu.cpp
    src/terra_ui_newgame.cpp
    src/terra_ui_pages.cpp
    src/terra_ui_parts.cpp
    src/terra_ui_seed.cpp
    src/terra_ui_settings.cpp
    src/terra_file.c
    src/terra_maps.c
    src/terra_state.c
    src/terra_wide.c
    src/terra_world.c
    src/terra_look.c
    src/terra_speed.c
    src/terra_music.c
    src/terra_tower.c
    src/terra_story.c
    src/terra_gear.c
    src/terra_msg.c
    src/terra_box.c
    src/terra_cliff.c
    src/terra_pause.c
    src/terra_skip.c
    src/terra_quest.c
    src/terra_town.c
    src/terra_icon.c
    src/terra_rock.c
    src/terra_shop.c
    src/terra_scale.c
    src/terra_sign.c
    src/terra_enemy.c
    src/terra_revive.c
    src/terra_bridge.c
    src/terra_flower.c
    src/terra_grave.c
    src/terra_king.c
    src/terra_pack.c
    src/terra_star.c
    src/terra_editor.cpp
    src/terra_seed.c
    ${TERRA_RANDO_SOURCES}
    src/terra_places.c
    src/terra_newgame.c
    src/terra_select.c
    src/terra_run.c
    src/terra_pad.c
    src/terra_keys.c
    src/terra_sound.c
    src/terra_bug.cpp
    src/terra_tracker.cpp
    src/terra_tracker_arrange.cpp
    src/terra_tracker_checks.cpp
    src/terra_tracker_items.cpp
    src/terra_tracker_over.cpp
    src/terra_tracker_settings.cpp
    src/terra_maptracker.cpp
    src/terra_window.cpp
    src/terra_room.cpp
    src/terra_area.cpp
    src/terra_checks.c
    src/terra_checklist.cpp
    src/terra_testplan.cpp
    src/terra_discord.cpp
    src/gen_stubs.c
)

# The seed generator on its own, for tools/rando/verify.py. Not part of a
# normal build: cmake --build <build> --target terra_rando
add_executable(terra_rando EXCLUDE_FROM_ALL tools/rando/cli.cpp ${TERRA_RANDO_SOURCES} src/terra_places.c src/terra_file.c)
target_include_directories(terra_rando PRIVATE src)
add_executable(terra_play EXCLUDE_FROM_ALL tools/rando/play.cpp ${TERRA_RANDO_SOURCES} src/terra_places.c src/terra_file.c)
target_include_directories(terra_play PRIVATE src)
target_compile_definitions(terra_rando PRIVATE
    TERRA_MAP_NAMES="${CMAKE_SOURCE_DIR}/data/maps.txt")

# The in-game overlay (src/terra_ui.cpp) draws itself right before each buffer
# swap: the framework's OpenGL presenter has no hook between drawing the game
# and SDL_GL_SwapWindow, so the link wraps that one call
# (src/terra_gl_swap.c) instead of patching the snesrecomp submodule.
# A window program: no console opens beside the game. Its messages go to
# logs/session-*.log; a logging.ini next to the executable with
#   [Logging]
#   Console=1
# brings the console back.
if(WIN32)
    set_target_properties(Terraformer PROPERTIES WIN32_EXECUTABLE TRUE)
    target_sources(Terraformer PRIVATE ${SNESRECOMP_ROOT}/runner/src/desktop/winmain.c)
endif()

# GNU ld / lld only; without the wrap the menu reports that it cannot draw.
# The second wrap gives the game a faster CPU (src/terra_speed.c), the next two
# are for the controllers (src/terra_pad.c), then one for the hotkeys
# (src/terra_keys.c), the last two are for the volume (src/terra_sound.c).
if(NOT MSVC)
    target_sources(Terraformer PRIVATE src/terra_gl_swap.c)
    target_link_options(Terraformer PRIVATE "-Wl,--wrap=SDL_GL_SwapWindow" "-Wl,--wrap=cpu_region_speed"
        "-Wl,--wrap=SDL_GetGamepads" "-Wl,--wrap=WriteConfigFile"
        "-Wl,--wrap=FindCmdForSdlKey"
        "-Wl,--wrap=RtlRenderAudio" "-Wl,--wrap=SDL_MixAudio")
endif()

# ROM identity. rom_identity.txt is the one place the digests live: the build
# turns it into snesrecomp_rom_identity.h (SNESRECOMP_ROM_EXPECTED_SHA256 and
# friends) for src/main.c, and tools/regen.sh, scripts/package_release.sh and
# the release workflow read the same file. A revision bump is one edit there.
snesrecomp_rom_identity(Terraformer ${CMAKE_SOURCE_DIR}/rom_identity.txt)

# Generated recompiler output. Not committed: it is derived from a copyrighted
# ROM, so every developer regenerates it locally from their own copy -- and a
# release does not ship it either. With -DSNESRECOMP_SETUP_HOST=ON and an empty
# src/gen/, this builds the SETUP HOST instead: the same executable minus the
# recompiled code, whose only path is the launcher's Generate & rebuild wizard.
# That is what release zips contain; the player's machine produces the
# playable binary from their own ROM. Without the option an empty src/gen/ is
# still a hard error (the framework owns the message).
snesrecomp_target_generated_code(Terraformer ${CMAKE_SOURCE_DIR}/src/gen)

# The mod catalog. This names WHERE the packages are; the framework owns the
# layout they are staged into beside the executable, and stages them on every
# build OF THE EXECUTABLE -- including the launcher's own Generate & rebuild on
# a player's machine, which builds only this target and would skip a sibling
# ALL target. mods/preloaded/packages/ holds reviewed, default-disabled
# packages; players install .snesmod archives through the launcher.
# snesrecomp/docs/MOD_PACKAGES.md.
#
# It used to be `snesrecomp_target_stage_dir(... ${CMAKE_SOURCE_DIR}/mods mods)`
# -- the destination spelled per title, which is how three ports in the same
# workspace ended up shipping an empty Mods page and nothing said so. Declaring
# it is now also enforced: a project with packages that never calls this fails
# to configure.
snesrecomp_target_mod_catalog(Terraformer ${CMAKE_SOURCE_DIR}/mods/preloaded)
# Any other directory the game reads exe-relative (a translations/ table, ...)
# is staged with snesrecomp_target_stage_dir, never with a separate ALL target.

# Map names (src/terra_maps.c). data/maps.txt is the tracked list; it seeds
# maps.txt beside the executable only when none is there yet, because the game
# rewrites that copy whenever a map is named in the overlay (Debug > Map) and a
# build must not throw those names away. Names added in game go back into the
# repo by copying the file over data/maps.txt.
add_custom_command(TARGET Terraformer POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -DSRC=${CMAKE_SOURCE_DIR}/data/maps.txt
        -DDST=$<TARGET_FILE_DIR:Terraformer>/maps.txt
        -P ${SNESRECOMP_ROOT}/runner/stage_if_missing.cmake
    VERBATIM)
# Flag names (src/terra_state.c), same rule as maps.txt: the game rewrites
# flags.txt when a flag is named in the Save Editor.
add_custom_command(TARGET Terraformer POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -DSRC=${CMAKE_SOURCE_DIR}/data/flags.txt
        -DDST=$<TARGET_FILE_DIR:Terraformer>/flags.txt
        -P ${SNESRECOMP_ROOT}/runner/stage_if_missing.cmake
    VERBATIM)

target_include_directories(Terraformer PRIVATE
    ${SNESRECOMP_RUNNER_INCLUDE_DIRS}
    # common_rtl.c includes "config.h": the desktop key-map / Config contract
    # the framework host supplies (snesrecomp_target_desktop_host below).
    ${SNESRECOMP_ROOT}/runner/src/desktop
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/recomp
)
target_link_libraries(Terraformer PRIVATE ${SNESRECOMP_RUNNER_LIBRARIES})
target_compile_definitions(Terraformer PRIVATE
    SNES_GAME_VERSION="${SNESRECOMP_BUILD_VERSION}"
    SNES_GAME_TITLE="Terraformer"
)
snesrecomp_target_sdl(Terraformer)

# The desktop host: launcher flow, ROM resolution, config.ini + [KeyMap],
# window + SDL/OpenGL presenters, audio, gamepads, the save-state browser and
# rewind filmstrip, the pacing clock, crash handlers and the post-mortem
# report. src/main.c is the shim that names this title and supplies its
# hooks; the host is the framework's and improves on a submodule pull.
# Add TIER2 once this port reads the interpreter-gap manifest after each run.
snesrecomp_target_desktop_host(Terraformer)
# rom.cfg (the ROM the wizard set this project up from; git-ignored) is
# staged beside the executable when none is there yet, so the first launch
# opens on that dump rather than asking for one.
snesrecomp_target_rom_cache(Terraformer)

# Shared Dear ImGui pre-boot launcher (ROM picker, verification, display /
# audio / input settings). Self-contained: it brings its own ImGui, GL link and
# staged assets, and defines RECOMP_LAUNCHER so src/main.c compiles its GUI path.
set(RECOMP_UI_ROOT "${CMAKE_SOURCE_DIR}/recomp-ui" CACHE PATH
    "Root directory of the recomp-ui launcher repo" FORCE)
if(NOT EXISTS "${RECOMP_UI_ROOT}/recomp_ui.cmake")
    message(FATAL_ERROR
        "recomp-ui missing at ${RECOMP_UI_ROOT}.\n"
        "Run: git submodule update --init --recursive recomp-ui")
endif()
include(${RECOMP_UI_ROOT}/recomp_ui.cmake)
# BOXART stages launcher_assets/img/boxart.tga beside the exe; the launcher
# shows assets/img/boxart.tga by default. EXISTS-guarded in recomp_ui.cmake,
# so this configures cleanly before any art is fetched.
recomp_target_launcher_ui(Terraformer CONSOLE snes
    BOXART "${CMAKE_SOURCE_DIR}/launcher_assets/img/boxart.tga")

# Generate & rebuild from inside the launcher: pick ROM -> recompile locally
# -> cmake --build -> relaunch. The implementation is the framework's; this
# project contributes no configuration (snesrecomp_codegen_host_autowire in
# src/main.c). recomp-ui/src is on the include path because the host speaks
# RecompLauncherCGameInfo.
target_sources(Terraformer PRIVATE
    ${SNESRECOMP_ROOT}/host/snesrecomp_codegen_host.c)
target_include_directories(Terraformer PRIVATE
    ${SNESRECOMP_ROOT}/host
    ${RECOMP_UI_ROOT}/src)

# Netplay is not built into this target.
# No multitap: two seats, one controller per port.
