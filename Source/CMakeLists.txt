cmake_minimum_required(VERSION 3.23)

project(BIEngine LANGUAGES C CXX)

# Retail uses Release optimization/runtime flags and its own preprocessor flag.
set(CMAKE_C_FLAGS_RETAIL "${CMAKE_C_FLAGS_RELEASE}" CACHE STRING "C flags for Retail")
set(CMAKE_CXX_FLAGS_RETAIL "${CMAKE_CXX_FLAGS_RELEASE}" CACHE STRING "C++ flags for Retail")
set(CMAKE_EXE_LINKER_FLAGS_RETAIL "${CMAKE_EXE_LINKER_FLAGS_RELEASE}" CACHE STRING "Executable linker flags for Retail")
set(CMAKE_SHARED_LINKER_FLAGS_RETAIL "${CMAKE_SHARED_LINKER_FLAGS_RELEASE}" CACHE STRING "DLL linker flags for Retail")
if(CMAKE_CONFIGURATION_TYPES)
    list(APPEND CMAKE_CONFIGURATION_TYPES Retail)
    list(REMOVE_DUPLICATES CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING "Build configurations" FORCE)
endif()

# Keep build products in the binary tree, including multi-configuration builds.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")

add_subdirectory(BIEngine)

function(biengine_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    set_target_properties(${target} PROPERTIES
        CXX_EXTENSIONS OFF
        VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    )
    target_compile_options(${target} PRIVATE /W3 /sdl)
    target_compile_definitions(${target} PRIVATE
        _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS _CRT_SECURE_NO_WARNINGS _MBCS
        "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:_RELEASE>"
        "$<$<CONFIG:Retail>:_RETAIL>"
    )
endfunction()

add_subdirectory(BIGame)
add_subdirectory(BIGameClient)
add_subdirectory(BIGameServer)
add_subdirectory(BIEditor)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(BITest)
endif()
