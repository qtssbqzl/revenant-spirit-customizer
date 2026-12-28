cmake_minimum_required(VERSION 3.21)
project(RevenantSpiritCustomizer LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Build with Windows x64 MSVC.")
endif()
include(FetchContent)
FetchContent_Declare(minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537
)
FetchContent_MakeAvailable(minhook)

add_library(FamilySelectionBridge SHARED native/Bridge.cpp)
add_library(RevenantFamilyVanillaSync SHARED native/ComboSummon.cpp)
foreach(target IN ITEMS FamilySelectionBridge RevenantFamilyVanillaSync)
  target_compile_features(${target} PRIVATE cxx_std_20)
  target_compile_definitions(${target} PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_compile_options(${target} PRIVATE /W4 /utf-8)
  target_link_libraries(${target} PRIVATE minhook)
endforeach()
target_include_directories(RevenantFamilyVanillaSync PRIVATE native/generated)
target_compile_definitions(RevenantFamilyVanillaSync PRIVATE REVENANT_VANILLA_SYNC)