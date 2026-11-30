cmake_minimum_required(VERSION 3.18)

project(
    ogro
    VERSION 0.6.0
    DESCRIPTION "OGRO - GrooveBox nativa y ligera para Linux"
    LANGUAGES CXX
)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(CTest)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(JACK REQUIRED IMPORTED_TARGET jack)
pkg_check_modules(SNDFILE REQUIRED IMPORTED_TARGET sndfile)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

add_executable(ogro
    src/app/main.cpp
    src/audio/AudioEngine.cpp
    src/audio/JackAudioBackend.cpp
    src/core/TerminalInput.cpp
    src/midi/MidiPadController.cpp
    src/sampler/SampleLoader.cpp
    src/sampler/SamplePlayer.cpp
    src/sequencer/StepSequencer.cpp
    src/ui/SdlInterface.cpp
    src/ui/UiModel.cpp
)

target_compile_features(ogro PRIVATE cxx_std_17)
target_include_directories(ogro PRIVATE include)
target_link_libraries(ogro PRIVATE
    PkgConfig::JACK
    PkgConfig::SNDFILE
    PkgConfig::SDL2
    Threads::Threads
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ogro PRIVATE
        $<$<CONFIG:Release>:-O2>
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
    )
endif()

target_compile_definitions(ogro PRIVATE
    $<$<CONFIG:Release>:NDEBUG>
)

install(TARGETS ogro RUNTIME DESTINATION bin)

if(BUILD_TESTING)
    add_test(NAME cli_version COMMAND ogro --version)
    add_test(NAME core_self_test COMMAND ogro --self-test)
    add_test(NAME ui_self_test COMMAND ogro --ui-self-test)
    set_tests_properties(ui_self_test PROPERTIES
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software"
    )
endif()
