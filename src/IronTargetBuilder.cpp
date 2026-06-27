#include "IronTargetBuilder.h"
#include "Materials.h"

#include "GeoModelKernel/GeoBox.h"
#include "GeoModelKernel/GeoLogVol.h"
#include "GeoModelKernel/GeoPhysVol.h"
#include "GeoModelKernel/GeoNameTag.h"
#include "GeoModelKernel/GeoIdentifierTag.h"
#include "GeoModelKernel/GeoTransform.h"
#include "GeoModelKernel/Units.h"

#include <string>
#include <vector>
#include <iostream>

using namespace GeoModelKernelUnits;

// ---------------------------------------------------------------------------
//  Helper: place a thin box (scoring plane / marker) inside a mother volume.
//  @param motherZc_mm  z of the mother's centre in world coordinates
//                      (0 if the mother is the world).
// ---------------------------------------------------------------------------
namespace {

GeoPhysVol* placeThinBox(GeoPhysVol*        mother,
                         const GeoMaterial* mat,
                         const std::string& logName,
                         const std::string& nameTag,
                         int                copyNo,      // <0 => no id tag
                         double             halfX_mm,
                         double             halfY_mm,
                         double             halfZ_mm,
                         double             zWorld_mm,
                         double             motherZc_mm)
{
    auto* shape = new GeoBox(halfX_mm * mm, halfY_mm * mm, halfZ_mm * mm);
    auto* log   = new GeoLogVol(logName.c_str(), shape, mat);
    auto* phys  = new GeoPhysVol(log);

    const double localZ = (zWorld_mm - motherZc_mm) * mm;

    mother->add(new GeoNameTag(nameTag.c_str()));
    if (copyNo >= 0)
        mother->add(new GeoIdentifierTag(copyNo));  // -> PV copy number
    mother->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, localZ)));
    mother->add(phys);
    return phys;
}

} // anonymous namespace

// ---------------------------------------------------------------------------

void IronTargetBuilder::build(GeoPhysVol*      world,
                              const SimConfig& cfg)
{
    // -----------------------------------------------------------------------
    //  Iron block
    // -----------------------------------------------------------------------
    const double ironHalfX  = 0.5 * cfg.iron_x_mm;
    const double ironHalfY  = 0.5 * cfg.iron_y_mm;
    const double ironHalfZ  = 0.5 * cfg.ironThickness_mm();
    const double ironZc     = cfg.ironCenterZ_mm();

    auto* ironShape = new GeoBox(ironHalfX * mm, ironHalfY * mm, ironHalfZ * mm);
    auto* ironLog   = new GeoLogVol("IronBlock", ironShape, materials::iron());
    auto* ironPhys  = new GeoPhysVol(ironLog);

    world->add(new GeoNameTag("IronBlock"));
    world->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, ironZc * mm)));
    world->add(ironPhys);

    // -----------------------------------------------------------------------
    //  Departure marker (gun origin).  Placed inside iron if it falls there,
    //  using the surrounding material so it is geometrically transparent.
    // -----------------------------------------------------------------------
    if (cfg.build_departure) {
        const bool inIron = cfg.insideIron(cfg.departure_z_mm);
        placeThinBox(inIron ? ironPhys          : world,
                     inIron ? materials::iron() : materials::air(),
                     "DepartureVolume", "DepartureVolume", /*copyNo=*/-1,
                     0.5 * cfg.departure_xy_mm,
                     0.5 * cfg.departure_xy_mm,
                     0.5 * cfg.departure_dz_mm,
                     cfg.departure_z_mm,
                     inIron ? ironZc : 0.0);
    }

    // -----------------------------------------------------------------------
    //  Scoring planes
    // -----------------------------------------------------------------------
    const std::vector<double> planeZ = cfg.scoringPlaneZ();

    int nInIron = 0, nInWorld = 0;
    for (std::size_t i = 0; i < planeZ.size(); ++i) {
        const double z      = planeZ[i];
        const bool   inIron = cfg.insideIron(z);

        // A plane embedded in the iron must fit inside its mother, so it spans
        // the iron cross-section (3 x 2 m); a plane in the world keeps the
        // (larger) configured size so it still catches scattered muons.
        const double planeHalfX = inIron ? 0.5 * cfg.iron_x_mm
                                         : 0.5 * cfg.scoring_xy_mm;
        const double planeHalfY = inIron ? 0.5 * cfg.iron_y_mm
                                         : 0.5 * cfg.scoring_xy_mm;

        // Same material as the surroundings -> a scoring plane causes no
        // additional scattering; only the geometry boundary is added so the
        // sensitive detector can register the crossing.
        placeThinBox(inIron ? ironPhys          : world,
                     inIron ? materials::iron() : materials::air(),
                     inIron ? "ScoringPlane_Fe" : "ScoringPlane_Air",
                     "ScoringPlane",
                     static_cast<int>(i),                 // copy number = index
                     planeHalfX,
                     planeHalfY,
                     0.5 * cfg.scoring_dz_mm,
                     z,
                     inIron ? ironZc : 0.0);

        if (inIron) ++nInIron; else ++nInWorld;
    }

    std::cout << "[IronTargetBuilder] iron z = [" << cfg.iron_z0_mm << ", "
              << cfg.iron_z1_mm << "] mm, thickness = "
              << cfg.ironThickness_mm() << " mm\n"
              << "[IronTargetBuilder] scoring planes: " << planeZ.size()
              << " total (" << nInIron << " embedded in iron, "
              << nInWorld << " in world)\n";
}
