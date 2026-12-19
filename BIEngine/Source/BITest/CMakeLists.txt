add_executable(BITest
    Actors/ActorPrefab_UnitTest.cpp
    Actors/TagComponent_UnitTest.cpp
    Actors/TransformComponent_UnitTest.cpp
    Graphics/AnimationSampler_UnitTest.cpp
    Graphics/AnimationGraph_UnitTest.cpp
    Math/Spline_UnitTest.cpp
    Math/Math_UnitTest.cpp
    Math/Matrix_UnitTest.cpp
    Math/Transform_UnitTest.cpp
    Math/Trigonometry_UnitTest.cpp
    Math/Vector_UnitTest.cpp
    Movement/Trajectory_UnitTest.cpp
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

# An installed package (for example from vcpkg) takes precedence. Otherwise
# build a pinned Google Test release with the same compiler/runtime as BITest.
find_package(GTest 1.14 CONFIG QUIET)
if(NOT TARGET GTest::gtest_main)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(gtest_force_shared_crt ON CACHE BOOL "Use the DLL MSVC runtime for Google Test" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "Build Google Mock" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "Install embedded Google Test" FORCE)
    FetchContent_Declare(googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.14.0
        URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
    )
    # For offline builds, set FETCHCONTENT_SOURCE_DIR_GOOGLETEST to an
    # unpacked googletest source tree. Downloads stay in the build directory.
    FetchContent_MakeAvailable(googletest)
endif()

target_link_libraries(BITest PRIVATE BIEngine::BIEngine GTest::gtest_main)
# Keep one test process: the network tests share a fixed UDP port.
add_test(NAME BITest COMMAND BITest)
set_tests_properties(BITest PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}" TIMEOUT 180)
