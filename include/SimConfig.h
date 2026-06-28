#pragma once
//  ===========================================================================
//  SimConfig.h
//  ---------------------------------------------------------------------------
//  Single place that defines the whole geometry of the muon multiple-scattering
//  setup.  Every length is in millimetres unless stated otherwise.
//
//  Layout along +Z (beam direction):
//
//      departure point (gun)          z = departure_z_mm  (= iron_z0_mm = 2100)
//      iron block                     z = iron_z0_mm .. iron_z1_mm (2100 .. 32720)
//      scoring planes                 see scoringPlaneZ() below
//
//  The muon gun fires straight along +Z; the scoring planes record the phase
//  space (x,y,z,px,py,pz) of every particle that crosses them.
//
//  The muons are generated at the iron's upstream face (departure_z_mm =
//  iron_z0_mm) so they enter the block cleanly and traverse all of it.  This
//  origin is used in BOTH run modes: the fixed gun fires from it, and in flux
//  mode the file's (x, y) are placed at this z (the file's fZ is ignored).
//  The gun --pos-mm default in main.cc is taken from departure_z_mm, so the two
//  cannot drift apart.
//  ===========================================================================

#include <vector>
#include <cmath>
#include <algorithm>

struct SimConfig
{
    // ---- Iron target block -------------------------------------------------
    double iron_z0_mm   = 2100.0;     // upstream face of the iron
    double iron_z1_mm   = 32720.0;    // downstream face of the iron
    double iron_x_mm    = 3000.0;     // transverse size in x (3 m)
    double iron_y_mm    = 2000.0;     // transverse size in y (2 m)

    // ---- Departure (gun origin) volume ------------------------------------
    double departure_z_mm   = 2100.0; // muon origin = iron upstream face (iron_z0_mm);
                                      // used in both gun and flux mode
    double departure_xy_mm  = 200.0;  // transverse size of the marker volume
    double departure_dz_mm  = 1.0;    // thickness of the marker volume
    bool   build_departure  = true;   // set false to omit the marker entirely

    // ---- Scoring planes ----------------------------------------------------
    //  First plane sits 1 cm "in front of the origin plane" (origin = z = 0),
    //  then one every metre up to just past the downstream iron face, plus a
    //  set of far-downstream planes.
    double scoring_first_z_mm = 10.0;     // 1 cm in front of origin (z = 0)
    double scoring_spacing_mm = 1000.0;   // 1 m between planes
    double scoring_xy_mm      = 10000.0;  // plane transverse size (10 m x 10 m)
                                          // (planes embedded in the iron are
                                          //  necessarily clamped to the iron's
                                          //  3 x 2 m cross-section in the builder)
    double scoring_dz_mm      = 0.001;    // plane thickness = 1 µm; this is also
                                          // the width of the gap cut into the iron
                                          // at each in-iron plane (the plane fills it)

    // Extra individual planes far downstream of the iron.
    std::vector<double> scoring_extra_z_mm = { 83120.0, 96420.0 };

    // ---- World -------------------------------------------------------------
    double world_xy_margin_mm = 1000.0;   // half-margin added around iron/planes
    double world_z_margin_mm  = 2000.0;   // margin beyond the furthest plane

    // ------------------------------------------------------------------------
    //  Derived quantities
    // ------------------------------------------------------------------------
    double ironThickness_mm() const { return iron_z1_mm - iron_z0_mm; }
    double ironCenterZ_mm()   const { return 0.5 * (iron_z0_mm + iron_z1_mm); }

    /// Returns true if a longitudinal coordinate z lies strictly inside the
    /// iron block (so a plane there must be carved as an iron daughter).
    bool insideIron(double z_mm) const
    {
        return (z_mm > iron_z0_mm) && (z_mm < iron_z1_mm);
    }

    /// Build the ordered list of scoring-plane z positions.
    ///   firstZ, firstZ+spacing, ... up to and including the first plane that
    ///   lies just past the downstream iron face, then the extra planes.
    std::vector<double> scoringPlaneZ() const
    {
        std::vector<double> z;
        const double stopZ = iron_z1_mm + scoring_spacing_mm;   // one past the iron
        for (double zz = scoring_first_z_mm; zz <= stopZ + 1e-6;
             zz += scoring_spacing_mm)
        {
            z.push_back(zz);
        }
        for (double zz : scoring_extra_z_mm)
            z.push_back(zz);
        return z;
    }

    /// Largest |z| of any active element — used to size the world.
    double maxAbsZ_mm() const
    {
        double m = std::max(std::fabs(iron_z0_mm), std::fabs(iron_z1_mm));
        m = std::max(m, std::fabs(departure_z_mm));
        for (double zz : scoringPlaneZ())
            m = std::max(m, std::fabs(zz));
        return m;
    }

    double worldHalfXY_mm() const
    {
        const double maxXY = std::max({iron_x_mm, iron_y_mm, scoring_xy_mm});
        return 0.5 * maxXY + world_xy_margin_mm;
    }

    double worldHalfZ_mm() const
    {
        return maxAbsZ_mm() + world_z_margin_mm;
    }
};
