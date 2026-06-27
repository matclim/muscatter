#pragma once
//  ===========================================================================
//  EventAction.hh
//  ---------------------------------------------------------------------------
//  Drains the ScoringHitsCollection into the RNTuple at end-of-event.
//  ===========================================================================

#include "G4UserEventAction.hh"

class EventStore;
class RunAction;

class EventAction : public G4UserEventAction
{
public:
    EventAction(EventStore* store, RunAction* runAction);

    void BeginOfEventAction(const G4Event*) override;
    void EndOfEventAction  (const G4Event*) override;

private:
    EventStore* m_store;
    RunAction*  m_runAction;
    int         m_spHCID = -1;   // scoring-hit collection ID (cached)
};
