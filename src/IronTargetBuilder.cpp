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
#include <algorithm>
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
    const double ironHalfX = 0.5 * cfg.iron_x_mm;
    const double ironHalfY = 0.5 * cfg.iron_y_mm;

    // The iron is split at every in-iron scoring-plane z, leaving a thin gap
    // (width = scoring plane thickness) into which the full-size plane is
    // slotted.  gap = scoring_dz_mm, so the plane exactly fills it.
    const double halfGap = 0.5 * cfg.scoring_dz_mm;

    // Cut points = in-iron scoring-plane z positions, ascending.
    std::vector<double> cutZ;
    for (double z : cfg.scoringPlaneZ())
        if (cfg.insideIron(z)) cutZ.push_back(z);
    std::sort(cutZ.begin(), cutZ.end());

    // -----------------------------------------------------------------------
    //  Iron segments (one between each pair of gaps)
    // -----------------------------------------------------------------------
    int nSeg = 0;
    auto placeIronSegment = [&](double zLo, double zHi)
    {
        const double len = zHi - zLo;
        if (len <= 1e-6) return;                       // skip degenerate slivers
        const double zc = 0.5 * (zLo + zHi);

        const std::string nm = "IronBlock_" + std::to_string(nSeg);
        auto* shape = new GeoBox(ironHalfX * mm, ironHalfY * mm, 0.5 * len * mm);
        auto* log   = new GeoLogVol(nm.c_str(), shape, materials::iron());
        auto* phys  = new GeoPhysVol(log);

        world->add(new GeoNameTag(nm.c_str()));
        world->add(new GeoTransform(GeoTrf::Translate3D(0.0, 0.0, zc * mm)));
        world->add(phys);
        ++nSeg;

        // Departure marker, if it lands in this segment: iron daughter, same
        // material so it stays geometrically transparent.
        if (cfg.build_departure &&
            cfg.insideIron(cfg.departure_z_mm) &&
            cfg.departure_z_mm > zLo && cfg.departure_z_mm < zHi) {
            placeThinBox(phys, materials::iron(),
                         "DepartureVolume", "DepartureVolume", /*copyNo=*/-1,
                         0.5 * cfg.departure_xy_mm, 0.5 * cfg.departure_xy_mm,
                         0.5 * cfg.departure_dz_mm,
                         cfg.departure_z_mm, zc);
        }
    };

    double segLo = cfg.iron_z0_mm;
    for (double zCut : cutZ) {
        placeIronSegment(segLo, zCut - halfGap);
        segLo = zCut + halfGap;
    }
    placeIronSegment(segLo, cfg.iron_z1_mm);

    // Departure marker outside the iron (the default: origin at the upstream
    // face).  Placed so its downstream face is exactly at the origin z and the
    // body sits in the air just upstream — never overlapping the iron.
    if (cfg.build_departure && !cfg.insideIron(cfg.departure_z_mm)) {
        placeThinBox(world, materials::air(),
                     "DepartureVolume", "DepartureVolume", /*copyNo=*/-1,
                     0.5 * cfg.departure_xy_mm, 0.5 * cfg.departure_xy_mm,
                     0.5 * cfg.departure_dz_mm,
                     cfg.departure_z_mm - 0.5 * cfg.departure_dz_mm, 0.0);
    }

    // -----------------------------------------------------------------------
    //  Scoring planes — now ALL full-size world daughters (e.g. 10 x 10 m).
    //  In-iron planes sit in the gaps between segments; the rest sit in air.
    //  Material is air (the planes add only a geometry boundary for scoring).
    // -----------------------------------------------------------------------
    const std::vector<double> planeZ = cfg.scoringPlaneZ();
    for (std::size_t i = 0; i < planeZ.size(); ++i) {
        placeThinBox(world, materials::air(),
                     "ScoringPlane", "ScoringPlane",
                     static_cast<int>(i),              // copy number = index
                     0.5 * cfg.scoring_xy_mm, 0.5 * cfg.scoring_xy_mm,
                     0.5 * cfg.scoring_dz_mm,
                     planeZ[i], 0.0);
    }

    std::cout << "[IronTargetBuilder] iron z = [" << cfg.iron_z0_mm << ", "
              << cfg.iron_z1_mm << "] mm split into " << nSeg
              << " segments separated by " << cfg.scoring_dz_mm << " mm gaps\n"
              << "[IronTargetBuilder] scoring planes: " << planeZ.size()
              << " (all world daughters, " << cfg.scoring_xy_mm << " x "
              << cfg.scoring_xy_mm << " mm, " << cfg.scoring_dz_mm
              << " mm thick)\n";
}
