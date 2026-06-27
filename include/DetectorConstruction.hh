#pragma once
//  ===========================================================================
//  DetectorConstruction.hh
//  ---------------------------------------------------------------------------
//  Builds the GeoModel world, converts it to Geant4 with the GeoModel2G4
//  bridge, then attaches ScoringPlaneSD to every scoring-plane logical volume.
//  ===========================================================================

#include "SimConfig.h"
#include "G4VUserDetectorConstruction.hh"

#include <string>

class GeoPhysVol;
class EventStore;

class DetectorConstruction : public G4VUserDetectorConstruction
{
public:
    DetectorConstruction(EventStore*      store,
                         SimConfig        cfg       = SimConfig{},
                         bool             writeGdml = false,
                         std::string      gdmlOut   = "muscatter.gdml");

    G4VPhysicalVolume* Construct() override;

private:
    GeoPhysVol* buildGeoModelWorld();

    EventStore* m_store;
    SimConfig   m_cfg;
    bool        m_writeGdml;
    std::string m_gdmlOut;
    GeoPhysVol* m_geoWorld = nullptr;
};
