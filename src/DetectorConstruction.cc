#include "DetectorConstruction.hh"
#include "IronTargetBuilder.h"
#include "Materials.h"
#include "ScoringPlaneSD.h"
#include "EventStore.hh"

#include "GeoModelKernel/GeoBox.h"
#include "GeoModelKernel/GeoLogVol.h"
#include "GeoModelKernel/GeoPhysVol.h"
#include "GeoModelKernel/Units.h"

#include "GeoModel2G4/ExtParameterisedVolumeBuilder.h"

#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4SDManager.hh"
#include "G4LogicalVolumeStore.hh"
#include "G4SystemOfUnits.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "G4GDMLParser.hh"
#include "G4Threading.hh"
#include "G4AutoLock.hh"
#include "G4ios.hh"

#include <cstdlib>

// NOTE: do NOT pull in `using namespace GeoModelKernelUnits;` here — this file
// also includes Geant4 headers (G4SystemOfUnits.hh -> `using namespace CLHEP;`),
// and both namespaces define `mm`, `cm`, etc., which makes the bare names
// ambiguous. GeoModel units are qualified explicitly below.

// ---------------------------------------------------------------------------

DetectorConstruction::DetectorConstruction(EventStore* store,
                                           SimConfig   cfg,
                                           bool        writeGdml,
                                           std::string gdmlOut)
    : m_store(store), m_cfg(cfg),
      m_writeGdml(writeGdml), m_gdmlOut(std::move(gdmlOut))
{}

// ---------------------------------------------------------------------------

GeoPhysVol* DetectorConstruction::buildGeoModelWorld()
{
    const double wHalfXY = m_cfg.worldHalfXY_mm();
    const double wHalfZ  = m_cfg.worldHalfZ_mm();

    constexpr double GMmm = GeoModelKernelUnits::mm;
    auto* worldShape = new GeoBox(wHalfXY * GMmm, wHalfXY * GMmm, wHalfZ * GMmm);
    auto* worldLog   = new GeoLogVol("World", worldShape, materials::air());
    auto* worldPhys  = new GeoPhysVol(worldLog);

    IronTargetBuilder::build(worldPhys, m_cfg);

    G4cout << "[DetectorConstruction] world half-size = ("
           << wHalfXY << ", " << wHalfXY << ", " << wHalfZ << ") mm, "
           << "children = " << worldPhys->getNChildVols() << G4endl;

    return worldPhys;
}

// ---------------------------------------------------------------------------

G4VPhysicalVolume* DetectorConstruction::Construct()
{
    m_geoWorld = buildGeoModelWorld();

    ExtParameterisedVolumeBuilder vb("MuScatterWorld");
    G4LogicalVolume* g4WorldLV = vb.Build(m_geoWorld);

    if (!g4WorldLV)
        G4Exception("DetectorConstruction::Construct", "Geo2G4BuildFailed",
                    FatalException,
                    "ExtParameterisedVolumeBuilder::Build returned null.");

    auto* pvWorld = new G4PVPlacement(nullptr, {}, g4WorldLV,
                                      "WorldPV", nullptr, false, 0);

    // ================================================================
    //  Sensitive detector on the scoring planes
    // ================================================================
    auto* sdman = G4SDManager::GetSDMpointer();
    auto* spSD  = new ScoringPlaneSD("ScoringPlaneSD");
    sdman->AddNewDetector(spSD);

    int nSens = 0;
    for (auto* lv : *G4LogicalVolumeStore::GetInstance()) {
        if (lv->GetName().rfind("ScoringPlane", 0) == 0) {  // starts with
            lv->SetSensitiveDetector(spSD);
            ++nSens;
        }
    }
    G4cout << "[DetectorConstruction] scoring-plane LVs made sensitive = "
           << nSens << G4endl;

    // ================================================================
    //  Visualisation attributes
    // ================================================================
    auto makeVis = [](double r, double g, double b, double a, bool solid)
    {
        auto* v = new G4VisAttributes(G4Colour(r, g, b, a));
        v->SetVisibility(true);
        v->SetForceSolid(solid);
        return v;
    };

    auto* visIron  = makeVis(0.55, 0.30, 0.12, 0.30, true);   // translucent brown
    auto* visPlane = makeVis(0.10, 0.70, 1.00, 0.60, false);  // blue wireframe
    auto* visDep   = makeVis(1.00, 0.20, 0.20, 0.80, true);   // red marker
    auto* visInvis = makeVis(1.00, 1.00, 1.00, 0.00, false);

    for (auto* lv : *G4LogicalVolumeStore::GetInstance()) {
        const G4String& n = lv->GetName();
        if      (n == "IronBlock")                       lv->SetVisAttributes(visIron);
        else if (n.rfind("ScoringPlane", 0) == 0)        lv->SetVisAttributes(visPlane);
        else if (n == "DepartureVolume")                 lv->SetVisAttributes(visDep);
        else if (n == "World")                           lv->SetVisAttributes(visInvis);
    }

    // ================================================================
    //  Optional GDML export
    // ================================================================
    if (m_writeGdml) {
        static G4Mutex gdmlMtx  = G4MUTEX_INITIALIZER;
        static bool    gdmlDone = false;
        G4AutoLock lock(&gdmlMtx);
        if (!gdmlDone && G4Threading::IsMasterThread()) {
            const char* envOut = std::getenv("G4_GDML_OUT");
            std::string fname  = envOut ? envOut : m_gdmlOut;
            G4GDMLParser parser;
            parser.SetStripFlag(false);
            parser.Write(fname, pvWorld, true);
            G4cout << "[DetectorConstruction] GDML written to: " << fname << G4endl;
            gdmlDone = true;
        }
    }

    return pvWorld;
}
