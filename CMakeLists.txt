cmake_minimum_required(VERSION 3.20)

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

project(BLOCKVERSE
    VERSION 0.1.0
    DESCRIPTION "An extensible 3D creation and game platform"
    LANGUAGES C CXX
)

option(BLOCKVERSE_BUILD_CLIENT "Build the BLOCKVERSE command-line client" ON)
option(BLOCKVERSE_BUILD_VIEWER "Build the interactive 3D viewer" ON)
option(BLOCKVERSE_BUILD_SERVER "Build the headless dedicated server" ON)
option(BLOCKVERSE_BUILD_PLAYER "Build the standalone game player" ON)
option(BLOCKVERSE_BUILD_STUDIO "Build the standalone world editor" ON)
option(BLOCKVERSE_BUILD_TESTS "Build BLOCKVERSE tests" ON)

add_library(blockverse_engine
    Engine/src/Assets/AssetManager.cpp
    Engine/src/Core/Logger.cpp
    Engine/src/Network/Matchmaker.cpp
    Engine/src/Scene/ComponentRegistry.cpp
    Engine/src/Scene/Scene.cpp
    Engine/src/Scene/SceneSerializer.cpp
)

add_library(BLOCKVERSE::Engine ALIAS blockverse_engine)

target_include_directories(blockverse_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Engine/include>
)

target_compile_features(blockverse_engine PUBLIC cxx_std_20)
set_target_properties(blockverse_engine PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(blockverse_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(blockverse_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BLOCKVERSE_BUILD_CLIENT)
    add_executable(blockverse_client Client/src/main.cpp)
    target_link_libraries(blockverse_client PRIVATE BLOCKVERSE::Engine)
    target_compile_features(blockverse_client PRIVATE cxx_std_20)
endif()

if(BLOCKVERSE_BUILD_SERVER)
    add_executable(blockverse_server Server/src/main.cpp)
    target_link_libraries(blockverse_server PRIVATE BLOCKVERSE::Engine)
    target_compile_features(blockverse_server PRIVATE cxx_std_20)
    if(WIN32)
        target_link_libraries(blockverse_server PRIVATE ws2_32)
    endif()
endif()

if(BLOCKVERSE_BUILD_VIEWER OR BLOCKVERSE_BUILD_PLAYER OR BLOCKVERSE_BUILD_STUDIO)
    include(FetchContent)

    # raylib is pinned to a known release so the rendering backend is reproducible.
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    set(SUPPORT_MODULE_RAUDIO OFF CACHE BOOL "" FORCE)
    set(SUPPORT_MODULE_RMODELS ON CACHE BOOL "" FORCE)
    set(PLATFORM Desktop CACHE STRING "" FORCE)
    set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 6.2
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(raylib)

    if(BLOCKVERSE_BUILD_VIEWER)
        add_executable(blockverse_viewer Client/src/ViewerMain.cpp)
        target_link_libraries(blockverse_viewer PRIVATE BLOCKVERSE::Engine raylib)
        target_compile_features(blockverse_viewer PRIVATE cxx_std_20)
        set_target_properties(blockverse_viewer PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        )
    endif()

    if(BLOCKVERSE_BUILD_PLAYER)
        add_executable(blockverse_player Player/src/main.cpp)
        target_link_libraries(blockverse_player PRIVATE BLOCKVERSE::Engine raylib)
        target_compile_features(blockverse_player PRIVATE cxx_std_20)
        if(WIN32)
            target_link_libraries(blockverse_player PRIVATE ws2_32)
        endif()
        set_target_properties(blockverse_player PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        )
    endif()

    if(BLOCKVERSE_BUILD_STUDIO)
        add_executable(blockverse_studio Studio/src/main.cpp)
        target_link_libraries(blockverse_studio PRIVATE BLOCKVERSE::Engine raylib)
        target_compile_features(blockverse_studio PRIVATE cxx_std_20)
        set_target_properties(blockverse_studio PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        )
    endif()
endif()

if(BLOCKVERSE_BUILD_TESTS)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(blockverse_tests Tests/test_main.cpp)
        target_link_libraries(blockverse_tests PRIVATE BLOCKVERSE::Engine)
        target_compile_features(blockverse_tests PRIVATE cxx_std_20)
        add_test(NAME blockverse_core_tests COMMAND blockverse_tests)

        if(BLOCKVERSE_BUILD_CLIENT)
            add_test(NAME blockverse_client_help COMMAND blockverse_client --help)
            add_test(
                NAME blockverse_client_load_sample
                COMMAND blockverse_client --load
                    ${CMAKE_CURRENT_SOURCE_DIR}/Projects/StarterWorld.bvxscene
            )
            add_test(
                NAME blockverse_client_scene_roundtrip
                COMMAND blockverse_client
                    --load ${CMAKE_CURRENT_SOURCE_DIR}/Projects/StarterWorld.bvxscene
                    --save ${CMAKE_CURRENT_BINARY_DIR}/RoundTrip.bvxscene
            )
        endif()

        if(BLOCKVERSE_BUILD_VIEWER)
            add_test(NAME blockverse_viewer_help COMMAND blockverse_viewer --help)
        endif()

        if(BLOCKVERSE_BUILD_PLAYER)
            add_test(NAME blockverse_player_help COMMAND blockverse_player --help)
        endif()

        if(BLOCKVERSE_BUILD_STUDIO)
            add_test(NAME blockverse_studio_help COMMAND blockverse_studio --help)
        endif()

        if(BLOCKVERSE_BUILD_SERVER)
            add_test(NAME blockverse_server_help COMMAND blockverse_server --help)

            find_package(Python3 COMPONENTS Interpreter QUIET)
            if(Python3_Interpreter_FOUND)
                add_test(
                    NAME blockverse_server_integration
                    COMMAND ${Python3_EXECUTABLE}
                        ${CMAKE_CURRENT_SOURCE_DIR}/Tests/server_integration_test.py
                        $<TARGET_FILE:blockverse_server>
                        ${CMAKE_CURRENT_SOURCE_DIR}/Projects/StarterWorld.bvxscene
                )
                set_tests_properties(blockverse_server_integration PROPERTIES TIMEOUT 25)
            endif()
        endif()
    endif()
endif()
