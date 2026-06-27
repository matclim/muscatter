# ============================================================================
#  MuScatter — standalone GeoModel + Geant4 muon multiple-scattering project
#  ----------------------------------------------------------------------------
#  Build:
#     cmake -S . -B build
#     cmake --build build -j
#  Run:
#     ./build/run_muscatter --n-events 10000 --momentum-GeV 100
# ============================================================================

cmake_minimum_required(VERSION 3.16)
project(MuScatter VERSION 1.0.0 LANGUAGES CXX)

# ----------------------------------------------------------------------------
#  Default to an optimised build when the user does not pick one.
# ----------------------------------------------------------------------------
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING
        "Build type (Debug/Release/RelWithDebInfo)" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Let the binary find GeoModel/Geant4/ROOT shared libs at runtime without
# needing LD_LIBRARY_PATH — important for a standalone, relocatable build.
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
set(CMAKE_BUILD_WITH_INSTALL_RPATH    OFF)

# ----------------------------------------------------------------------------
#  Dependencies
# ----------------------------------------------------------------------------
find_package(GeoModelCore REQUIRED)
find_package(GeoModelG4   REQUIRED)

find_package(Geant4 REQUIRED ui_all vis_all gdml)
include(${Geant4_USE_FILE})

# RNTuple lives in the ROOTNTuple component (ROOT >= 6.26).
find_package(ROOT REQUIRED COMPONENTS Core RIO Tree ROOTNTuple)

# Keep our C++ standard consistent with the ROOT build to avoid ABI / RConfigure
# warnings (ROOT exports its standard via this variable when available).
if(DEFINED ROOT_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD ${ROOT_CXX_STANDARD})
endif()

message(STATUS "MuScatter: Geant4 ${Geant4_VERSION}, ROOT ${ROOT_VERSION}, "
               "C++${CMAKE_CXX_STANDARD}, build ${CMAKE_BUILD_TYPE}")

# ----------------------------------------------------------------------------
#  Geometry library (pure GeoModel, no Geant4).  Materials are header-only
#  (include/Materials.h), so there is no MaterialManager translation unit.
# ----------------------------------------------------------------------------
add_library(MuGeo STATIC
    src/IronTargetBuilder.cpp
)
target_include_directories(MuGeo PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(MuGeo PUBLIC
    GeoModelCore::GeoModelKernel
)

# ----------------------------------------------------------------------------
#  Geant4 simulation executable
# ----------------------------------------------------------------------------
add_executable(run_muscatter
    src/main.cc
    src/ScoringHit.cc
    src/ScoringPlaneSD.cc
    src/PrimaryGeneratorAction.cc
    src/RunAction.cc
    src/EventAction.cc
    src/DetectorConstruction.cc
)
target_include_directories(run_muscatter PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(run_muscatter PRIVATE
    MuGeo
    ${Geant4_LIBRARIES}
    ROOT::Core
    ROOT::RIO
    ROOT::Tree
    ROOT::ROOTNTuple
)

# ---- GeoModel -> Geant4 bridge (target name differs across versions) --------
if (TARGET GeoModelG4::GeoModel2G4)
    target_link_libraries(run_muscatter PRIVATE GeoModelG4::GeoModel2G4)
elseif (TARGET GeoModel2G4)
    target_link_libraries(run_muscatter PRIVATE GeoModel2G4)
else()
    message(FATAL_ERROR "GeoModel2G4 target not found - check GeoModelG4Config.cmake")
endif()

if (TARGET GeoModelG4::GeoMaterial2G4)
    target_link_libraries(run_muscatter PRIVATE GeoModelG4::GeoMaterial2G4)
elseif (TARGET GeoMaterial2G4)
    target_link_libraries(run_muscatter PRIVATE GeoMaterial2G4)
endif()

# ----------------------------------------------------------------------------
#  Install (optional: `cmake --install build --prefix <dir>`)
# ----------------------------------------------------------------------------
install(TARGETS run_muscatter RUNTIME DESTINATION bin)
