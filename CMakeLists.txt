cmake_minimum_required(VERSION 3.20)

project(BLOCKVERSE
    VERSION 0.1.0
    DESCRIPTION "An extensible 3D creation and game platform"
    LANGUAGES CXX
)

option(BLOCKVERSE_BUILD_CLIENT "Build the BLOCKVERSE command-line client" ON)
option(BLOCKVERSE_BUILD_TESTS "Build BLOCKVERSE tests" ON)

add_library(blockverse_engine
    Engine/src/Assets/AssetManager.cpp
    Engine/src/Core/Logger.cpp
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
    endif()
endif()
