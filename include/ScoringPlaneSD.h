#pragma once
//  ===========================================================================
//  ScoringPlaneSD.h
//  ---------------------------------------------------------------------------
//  Sensitive detector attached to every "ScoringPlane_*" logical volume.
//  It records the phase space (x,y,z,px,py,pz) of every particle that enters a
//  plane and otherwise does nothing — the track is neither stopped nor altered.
//
//  Each crossing is registered exactly once, on the step whose pre-step point
//  lies on the plane's upstream geometry boundary.
//  ===========================================================================

#include "ScoringHit.h"
#include "G4VSensitiveDetector.hh"

class G4Step;
class G4HCofThisEvent;
class G4TouchableHistory;

class ScoringPlaneSD : public G4VSensitiveDetector
{
public:
    explicit ScoringPlaneSD(const G4String& name);
    ~ScoringPlaneSD() override = default;

    void   Initialize (G4HCofThisEvent* hce)             override;
    G4bool ProcessHits(G4Step* step, G4TouchableHistory*) override;

    static const char* CollectionName() { return "ScoringHitsCollection"; }

private:
    ScoringHitsCollection* m_hitsCollection = nullptr;
    int                    m_hcID           = -1;
};
