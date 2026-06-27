#pragma once
//  ===========================================================================
//  ScoringHit.h
//  ---------------------------------------------------------------------------
//  One record of a particle crossing a scoring plane.
//  Stores position (mm) and momentum (MeV/c) at the upstream face of the plane,
//  plus identifying information so the analysis can select e.g. the primary
//  muon (trackID == 1) at each plane.
//  ===========================================================================

#include "G4VHit.hh"
#include "G4THitsCollection.hh"
#include "G4ThreeVector.hh"
#include "G4Allocator.hh"

class ScoringHit : public G4VHit
{
public:
    ScoringHit()           = default;
    ~ScoringHit() override = default;

    inline void* operator new(size_t);
    inline void  operator delete(void* h);

    // --- setters ---
    void SetPlaneID (int p)                  { m_plane    = p; }
    void SetTrackID (int t)                  { m_trackID  = t; }
    void SetParentID(int p)                  { m_parentID = p; }
    void SetPDG     (int p)                  { m_pdg      = p; }
    void SetPosition(const G4ThreeVector& x) { m_pos      = x; }
    void SetMomentum(const G4ThreeVector& p) { m_mom      = p; }

    // --- getters ---
    int           GetPlaneID()  const { return m_plane;    }
    int           GetTrackID()  const { return m_trackID;  }
    int           GetParentID() const { return m_parentID; }
    int           GetPDG()      const { return m_pdg;      }
    G4ThreeVector GetPosition() const { return m_pos;      }
    G4ThreeVector GetMomentum() const { return m_mom;      }

private:
    int           m_plane    = -1;
    int           m_trackID  = -1;
    int           m_parentID = -1;
    int           m_pdg      = 0;
    G4ThreeVector m_pos      = {0, 0, 0};   // mm  (G4 internal units)
    G4ThreeVector m_mom      = {0, 0, 0};   // MeV (G4 internal units)
};

using ScoringHitsCollection = G4THitsCollection<ScoringHit>;

extern G4ThreadLocal G4Allocator<ScoringHit>* gScoringHitAllocator;

inline void* ScoringHit::operator new(size_t)
{
    if (!gScoringHitAllocator)
        gScoringHitAllocator = new G4Allocator<ScoringHit>;
    return gScoringHitAllocator->MallocSingle();
}

inline void ScoringHit::operator delete(void* h)
{
    gScoringHitAllocator->FreeSingle(static_cast<ScoringHit*>(h));
}
