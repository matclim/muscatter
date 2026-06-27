#include "EventAction.hh"
#include "RunAction.hh"
#include "EventStore.hh"
#include "ScoringHit.h"
#include "ScoringPlaneSD.h"

#include "G4Event.hh"
#include "G4HCofThisEvent.hh"
#include "G4SDManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4ios.hh"

// ---------------------------------------------------------------------------

EventAction::EventAction(EventStore* store, RunAction* runAction)
    : m_store(store), m_runAction(runAction)
{}

// ---------------------------------------------------------------------------

void EventAction::BeginOfEventAction(const G4Event* event)
{
    m_store->reset();
    m_store->eventID = event->GetEventID();
}

// ---------------------------------------------------------------------------

void EventAction::EndOfEventAction(const G4Event* event)
{
    auto* hce = event->GetHCofThisEvent();
    auto* ra  = m_runAction;

    if (m_spHCID < 0) {
        m_spHCID = G4SDManager::GetSDMpointer()
                       ->GetCollectionID(ScoringPlaneSD::CollectionName());
        if (m_spHCID < 0)
            G4cerr << "[EventAction] WARNING: ScoringHitsCollection not found.\n";
    }

    // --- event header ---
    *ra->fEventID       = m_store->eventID;
    *ra->fWeight        = m_store->weight;
    *ra->fPrimaryPDG    = m_store->primaryPDG;
    *ra->fPrimaryP_MeV  = m_store->primaryP_MeV;
    *ra->fPrimaryPx_MeV = m_store->primaryPx_MeV;
    *ra->fPrimaryPy_MeV = m_store->primaryPy_MeV;
    *ra->fPrimaryPz_MeV = m_store->primaryPz_MeV;
    *ra->fPrimaryX_mm   = m_store->primaryX_mm;
    *ra->fPrimaryY_mm   = m_store->primaryY_mm;
    *ra->fPrimaryZ_mm   = m_store->primaryZ_mm;

    // --- scoring crossings ---
    ra->fSpPlane   ->clear();
    ra->fSpTrackID ->clear();
    ra->fSpParentID->clear();
    ra->fSpPDG     ->clear();
    ra->fSpX_mm    ->clear();
    ra->fSpY_mm    ->clear();
    ra->fSpZ_mm    ->clear();
    ra->fSpPx_MeV  ->clear();
    ra->fSpPy_MeV  ->clear();
    ra->fSpPz_MeV  ->clear();

    if (hce && m_spHCID >= 0) {
        if (auto* hc =
                dynamic_cast<ScoringHitsCollection*>(hce->GetHC(m_spHCID)))
        {
            const std::size_t n = hc->GetSize();
            ra->fSpPlane   ->reserve(n);
            ra->fSpTrackID ->reserve(n);
            ra->fSpParentID->reserve(n);
            ra->fSpPDG     ->reserve(n);
            ra->fSpX_mm    ->reserve(n);
            ra->fSpY_mm    ->reserve(n);
            ra->fSpZ_mm    ->reserve(n);
            ra->fSpPx_MeV  ->reserve(n);
            ra->fSpPy_MeV  ->reserve(n);
            ra->fSpPz_MeV  ->reserve(n);

            for (std::size_t i = 0; i < n; ++i) {
                const ScoringHit* h = (*hc)[i];
                const G4ThreeVector x = h->GetPosition();
                const G4ThreeVector p = h->GetMomentum();

                ra->fSpPlane   ->push_back(h->GetPlaneID());
                ra->fSpTrackID ->push_back(h->GetTrackID());
                ra->fSpParentID->push_back(h->GetParentID());
                ra->fSpPDG     ->push_back(h->GetPDG());
                ra->fSpX_mm    ->push_back(x.x() / mm);
                ra->fSpY_mm    ->push_back(x.y() / mm);
                ra->fSpZ_mm    ->push_back(x.z() / mm);
                ra->fSpPx_MeV  ->push_back(p.x() / MeV);
                ra->fSpPy_MeV  ->push_back(p.y() / MeV);
                ra->fSpPz_MeV  ->push_back(p.z() / MeV);
            }
        }
    }

    ra->GetWriter()->Fill();

    if (event->GetEventID() % 100 == 0) {
        G4cout << "[EventAction] Event " << event->GetEventID()
               << "  crossings = " << ra->fSpPlane->size() << G4endl;
    }
}
