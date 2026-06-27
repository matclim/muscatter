#include "ScoringPlaneSD.h"

#include "G4HCofThisEvent.hh"
#include "G4SDManager.hh"
#include "G4Step.hh"
#include "G4StepPoint.hh"
#include "G4VTouchable.hh"
#include "G4Track.hh"
#include "G4SystemOfUnits.hh"

// ===========================================================================

ScoringPlaneSD::ScoringPlaneSD(const G4String& name)
    : G4VSensitiveDetector(name)
{
    collectionName.insert(CollectionName());
}

// ---------------------------------------------------------------------------

void ScoringPlaneSD::Initialize(G4HCofThisEvent* hce)
{
    m_hitsCollection =
        new ScoringHitsCollection(SensitiveDetectorName, CollectionName());

    if (m_hcID < 0)
        m_hcID = G4SDManager::GetSDMpointer()->GetCollectionID(m_hitsCollection);

    hce->AddHitsCollection(m_hcID, m_hitsCollection);
}

// ---------------------------------------------------------------------------

G4bool ScoringPlaneSD::ProcessHits(G4Step* step, G4TouchableHistory*)
{
    G4StepPoint* pre = step->GetPreStepPoint();

    // Record once per crossing: only when the particle has just entered the
    // plane (its pre-step point is on the plane's upstream boundary).
    if (pre->GetStepStatus() != fGeomBoundary)
        return false;

    // Plane index = copy number assigned by the GeoModel builder.
    const int planeID = pre->GetTouchable()->GetCopyNumber(0);

    const G4Track* trk = step->GetTrack();

    auto* hit = new ScoringHit();
    hit->SetPlaneID (planeID);
    hit->SetTrackID (trk->GetTrackID());
    hit->SetParentID(trk->GetParentID());
    hit->SetPDG     (trk->GetParticleDefinition()->GetPDGEncoding());
    hit->SetPosition(pre->GetPosition());   // mm  (world frame)
    hit->SetMomentum(pre->GetMomentum());   // MeV (px,py,pz with magnitude |p|)

    m_hitsCollection->insert(hit);

    // Return value does not stop the track; the particle continues unmodified.
    return true;
}
