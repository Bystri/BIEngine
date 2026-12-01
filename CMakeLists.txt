cmake_minimum_required(VERSION 3.23)
project(BIEngine LANGUAGES C CXX)

foreach(flags IN ITEMS C_FLAGS CXX_FLAGS EXE_LINKER_FLAGS SHARED_LINKER_FLAGS)
    set(CMAKE_${flags}_RETAIL "${CMAKE_${flags}_RELEASE}" CACHE STRING "Retail ${flags}")
endforeach()
if(CMAKE_CONFIGURATION_TYPES AND NOT "Retail" IN_LIST CMAKE_CONFIGURATION_TYPES)
    list(APPEND CMAKE_CONFIGURATION_TYPES Retail)
    set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING "Build configurations" FORCE)
endif()

# Separate build trees (e.g. Ninja Debug and Release) need distinct object files.
string(SHA256 build_id "${CMAKE_BINARY_DIR}")
string(SUBSTRING "${build_id}" 0 8 build_id)
set(engine_temp "${CMAKE_CURRENT_SOURCE_DIR}/BIEngine/Temp/${build_id}")
set(sample_dir "${CMAKE_CURRENT_SOURCE_DIR}/Samples/BIGame")
set(game_assets_dir "${CMAKE_CURRENT_SOURCE_DIR}/Samples/BIGame/Assets")
set(sample_temp "${sample_dir}/Temp/${build_id}")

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

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${engine_temp}/lib/$<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${engine_temp}/bin/$<CONFIG>")
add_subdirectory(BIEngine/Source/BIEngine "${engine_temp}/BIEngine")
target_include_directories(BIEngine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/BIEngine/Source")

include(CTest)
if(BUILD_TESTING)
    set(FETCHCONTENT_BASE_DIR "${engine_temp}/_deps" CACHE PATH "Directory for test dependencies")
    add_subdirectory(BIEngine/Source/BITest "${engine_temp}/BITest")
endif()

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${sample_temp}/lib/$<CONFIG>")
add_subdirectory(Samples/BIGame/Source/BIGame "${sample_temp}/BIGame")
foreach(target IN ITEMS BIGameClient BIGameServer BIEditor)
    if(target STREQUAL "BIEditor")
        set(output_dir "${sample_dir}/Editor")
    else()
        set(output_dir "${sample_dir}/Game")
    endif()
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${output_dir}/${target}x64$<CONFIG>")
    add_subdirectory("Samples/BIGame/Source/${target}" "${sample_temp}/${target}")
    set(asset_roots "${CMAKE_CURRENT_SOURCE_DIR}/BIEngine/Assets" "${game_assets_dir}")
    if(target STREQUAL "BIEditor")
        list(APPEND asset_roots "${CMAKE_CURRENT_SOURCE_DIR}/Samples/BIGame/EditorAssets")
        target_compile_definitions(BIEditor PRIVATE "BIGAME_SOURCE_ASSETS=\"${game_assets_dir}\"")
    endif()
    add_custom_target(${target}Assets
        COMMAND "${CMAKE_COMMAND}"
            "-Dasset_roots=${asset_roots}"
            "-Ddestination=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Assets"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SyncAssets.cmake"
        COMMENT "Updating ${target} assets"
        VERBATIM)
    add_dependencies(${target} ${target}Assets)
    set_target_properties(${target} PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${target}>"
        VS_DEBUGGER_ENVIRONMENT "PYTHONHOME=${BIENGINE_THIRD_PARTY_DIR}/Python310")
endforeach()
