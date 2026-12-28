cmake_minimum_required(VERSION 3.21)
project(RevenantFamilyCombo LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Build with Windows x64 MSVC.")
endif()
include(FetchContent)
FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537
)
FetchContent_MakeAvailable(minhook)
add_library(RevenantFamilyCombo SHARED native/ComboSummon.cpp)
target_compile_features(RevenantFamilyCombo PRIVATE cxx_std_20)
target_compile_definitions(RevenantFamilyCombo PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_compile_options(RevenantFamilyCombo PRIVATE /W4 /utf-8)
target_link_libraries(RevenantFamilyCombo PRIVATE minhook)
target_include_directories(RevenantFamilyCombo PRIVATE native/generated)
