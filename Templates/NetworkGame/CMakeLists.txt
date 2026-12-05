cmake_minimum_required(VERSION 3.23)
project(TemplateGameName LANGUAGES C CXX)

set(BIENGINE_ROOT "" CACHE PATH "BIEngine repository directory")
if(NOT EXISTS "${BIENGINE_ROOT}/BIEngine/Source/BIEngine/CMakeLists.txt")
    message(FATAL_ERROR "Set BIENGINE_ROOT to the BIEngine repository directory.")
endif()

foreach(flags IN ITEMS C_FLAGS CXX_FLAGS EXE_LINKER_FLAGS SHARED_LINKER_FLAGS)
    set(CMAKE_${flags}_RETAIL "${CMAKE_${flags}_RELEASE}" CACHE STRING "Retail ${flags}")
endforeach()
if(CMAKE_CONFIGURATION_TYPES AND NOT "Retail" IN_LIST CMAKE_CONFIGURATION_TYPES)
    list(APPEND CMAKE_CONFIGURATION_TYPES Retail)
    set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING "Build configurations" FORCE)
endif()

function(biengine_configure_target target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    target_compile_options(${target} PRIVATE /W3 /sdl)
    target_compile_definitions(${target} PRIVATE
        _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS _CRT_SECURE_NO_WARNINGS _MBCS
        "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:_RELEASE>"
        "$<$<CONFIG:Retail>:_RETAIL>"
    )
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    get_target_property(target_type ${target} TYPE)
    if(target_type STREQUAL "EXECUTABLE")
        biengine_copy_runtime(${target})
    endif()
endfunction()

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/$<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
add_subdirectory("${BIENGINE_ROOT}/BIEngine/Source/BIEngine" "${CMAKE_BINARY_DIR}/BIEngine")
target_include_directories(BIEngine PUBLIC "${BIENGINE_ROOT}/BIEngine/Source")

add_subdirectory(Source/TemplateGameName)
foreach(target IN ITEMS TemplateGameNameClient TemplateGameNameServer BIEditor)
    if(target STREQUAL "BIEditor")
        set(output_dir "${CMAKE_CURRENT_SOURCE_DIR}/Editor")
    else()
        set(output_dir "${CMAKE_CURRENT_SOURCE_DIR}/Game")
    endif()
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${output_dir}/${target}x64$<CONFIG>")
    add_subdirectory("Source/${target}")
    set(asset_roots "${BIENGINE_ROOT}/BIEngine/Assets" "${CMAKE_CURRENT_SOURCE_DIR}/Assets")
    if(target STREQUAL "BIEditor")
        list(APPEND asset_roots "${CMAKE_CURRENT_SOURCE_DIR}/EditorAssets")
    endif()
    add_custom_target(${target}Assets
        COMMAND "${CMAKE_COMMAND}"
            "-Dasset_roots=${asset_roots}"
            "-Ddestination=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Assets"
            -P "${BIENGINE_ROOT}/cmake/SyncAssets.cmake"
        COMMENT "Updating ${target} assets"
        VERBATIM)
    add_dependencies(${target} ${target}Assets)
    set_target_properties(${target} PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${target}>"
        VS_DEBUGGER_ENVIRONMENT "PYTHONHOME=${BIENGINE_THIRD_PARTY_DIR}/Python310")
endforeach()
