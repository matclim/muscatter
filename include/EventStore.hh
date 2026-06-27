#pragma once
//  ===========================================================================
//  EventStore.hh
//  ---------------------------------------------------------------------------
//  Lightweight per-event container.  PrimaryGeneratorAction fills the primary
//  fields; EventAction reads them and drains the scoring-hit collection into
//  the RNTuple.
//  ===========================================================================

struct EventStore
{
    int    eventID      = 0;

    // Event weight (1.0 for the fixed gun; fW from the flux file otherwise)
    double weight       = 1.0;

    // Primary particle (the fired muon)
    int    primaryPDG   = 0;
    double primaryX_mm  = 0.0;
    double primaryY_mm  = 0.0;
    double primaryZ_mm  = 0.0;
    double primaryPx_MeV = 0.0;
    double primaryPy_MeV = 0.0;
    double primaryPz_MeV = 0.0;
    double primaryP_MeV   = 0.0;   // |p|

    void reset()
    {
        eventID      = 0;
        weight       = 1.0;
        primaryPDG   = 0;
        primaryX_mm  = primaryY_mm  = primaryZ_mm  = 0.0;
        primaryPx_MeV = primaryPy_MeV = primaryPz_MeV = 0.0;
        primaryP_MeV  = 0.0;
    }
};
