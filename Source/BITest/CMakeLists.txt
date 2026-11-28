add_executable(BITest
    Actors/TransformComponent_UnitTest.cpp
    Math/Spline_UnitTest.cpp
    Math/Math_UnitTest.cpp
    Math/Matrix_UnitTest.cpp
    Math/Transform_UnitTest.cpp
    Math/Trigonometry_UnitTest.cpp
    Math/Vector_UnitTest.cpp
    Network/NetworkClient_NetworkServer_UnitTest.cpp
    StdLib/Algorithm_UnitTest.cpp
    StdLib/Array_UnitTest.cpp
    StdLib/Bitset_UnitTest.cpp
    StdLib/Deque_UnitTest.cpp
    StdLib/Iterator_UnitTest.cpp
    StdLib/Numeric_UnitTest.cpp
    StdLib/Queue_UnitTest.cpp
    StdLib/SharedPtr_UnitTest.cpp
    StdLib/Stack_UnitTest.cpp
    StdLib/String_UnitTest.cpp
    StdLib/DynamicArray_UnitTest.cpp
    StdLib/ForwardList_UnitTest.cpp
    StdLib/HashSet_UnitTest.cpp
    StdLib/List_UnitTest.cpp
    StdLib/HashMap_UnitTest.cpp
    StdLib/UniquePtr_UnitTest.cpp
    StdLib/Utility_UnitTest.cpp
)

biengine_configure_target(BITest)

# Prefer a GTest package supplied by the caller. Otherwise use the same offline
# NuGet dependency as BITest.vcxproj; no download is performed during configure.
find_package(GTest CONFIG QUIET)
if(NOT TARGET GTest::gtest_main)
    set(BIENGINE_GTEST_DIR
        "${PROJECT_SOURCE_DIR}/BIEngine/MSVC/packages/Microsoft.googletest.v140.windesktop.msvcstl.static.rt-dyn.1.8.1.8"
        CACHE PATH "Root of the Google Test NuGet package")
    set(gtest_lib_dir "${BIENGINE_GTEST_DIR}/lib/native/v140/windesktop/msvcstl/static/rt-dyn/x64")
    foreach(name IN ITEMS gtest gtest_main)
        foreach(config IN ITEMS Debug Release)
            if(config STREQUAL "Debug")
                set(suffix d)
            else()
                set(suffix "")
            endif()
            if(NOT EXISTS "${gtest_lib_dir}/${config}/${name}${suffix}.lib")
                message(FATAL_ERROR "Google Test library is missing: ${gtest_lib_dir}/${config}/${name}${suffix}.lib. Restore the NuGet package or set GTest_DIR.")
            endif()
        endforeach()
        add_library(GTest::${name} STATIC IMPORTED)
        set_target_properties(GTest::${name} PROPERTIES
            IMPORTED_CONFIGURATIONS "DEBUG;RELEASE"
            IMPORTED_LOCATION "${gtest_lib_dir}/Release/${name}.lib"
            IMPORTED_LOCATION_DEBUG "${gtest_lib_dir}/Debug/${name}d.lib"
            IMPORTED_LOCATION_RELEASE "${gtest_lib_dir}/Release/${name}.lib"
            MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release
            MAP_IMPORTED_CONFIG_MINSIZEREL Release
            MAP_IMPORTED_CONFIG_RETAIL Release
            INTERFACE_INCLUDE_DIRECTORIES "${BIENGINE_GTEST_DIR}/build/native/include"
        )
    endforeach()
    set_target_properties(GTest::gtest_main PROPERTIES INTERFACE_LINK_LIBRARIES GTest::gtest)
endif()

target_link_libraries(BITest PRIVATE BIEngine::BIEngine GTest::gtest_main)
# Keep one test process: the network tests share a fixed UDP port.
add_test(NAME BITest COMMAND BITest)
set_tests_properties(BITest PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" TIMEOUT 180)
