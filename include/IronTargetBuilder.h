#pragma once
//  ===========================================================================
//  IronTargetBuilder.h
//  ---------------------------------------------------------------------------
//  Builds, in pure GeoModel, the world content for the muon multiple-scattering
//  study:
//      - one iron block,
//      - an optional thin "departure" marker volume at the gun position,
//      - a set of thin scoring-plane volumes.
//
//  Scoring planes carry a unique copy number (GeoIdentifierTag) equal to their
//  index in SimConfig::scoringPlaneZ(); ScoringPlaneSD reads it back via
//  G4VTouchable::GetCopyNumber(0).
//
//  Materials come from the header-only materials:: helpers (Materials.h), so no
//  MaterialManager is required.
//
//  Logical-volume naming convention (used by DetectorConstruction to attach the
//  sensitive detector and visualisation attributes):
//      "ScoringPlane_Air"  /  "ScoringPlane_Fe"   -> scoring planes
//      "IronBlock"                                -> the iron target
//      "DepartureVolume"                          -> the gun-origin marker
//  ===========================================================================

#include "SimConfig.h"

class GeoPhysVol;

class IronTargetBuilder
{
public:
    /// Build the geometry inside @p world.  @p world must be air-filled.
    static void build(GeoPhysVol*      world,
                      const SimConfig& cfg);
};
