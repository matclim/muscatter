#pragma once
//  ===========================================================================
//  RunAction.hh
//  ---------------------------------------------------------------------------
//  Owns the ROOT RNTuple writer.  One entry per event; the scoring-plane
//  crossings are stored as parallel std::vector branches.
//
//  Branches
//  --------
//    Event header:
//      eventID, primaryPDG, primary{P,Px,Py,Pz}_MeV, primary{X,Y,Z}_mm
//    Scoring crossings (one element per plane crossing):
//      sp_plane, sp_trackID, sp_parentID, sp_pdg,
//      sp_x_mm, sp_y_mm, sp_z_mm, sp_px_MeV, sp_py_MeV, sp_pz_MeV
//  ===========================================================================

#include "G4UserRunAction.hh"

#include <ROOT/RNTupleWriter.hxx>
#include <ROOT/RNTupleModel.hxx>

#include <memory>
#include <string>
#include <vector>

class EventStore;

class RunAction : public G4UserRunAction
{
public:
    RunAction(EventStore* store, const std::string& outFile = "muscatter.root");

    void BeginOfRunAction(const G4Run*) override;
    void EndOfRunAction  (const G4Run*) override;

    ROOT::RNTupleWriter* GetWriter() { return m_writer.get(); }

    // --- event header ---
    std::shared_ptr<int>    fEventID;
    std::shared_ptr<double> fWeight;
    std::shared_ptr<int>    fPrimaryPDG;
    std::shared_ptr<double> fPrimaryP_MeV;
    std::shared_ptr<double> fPrimaryPx_MeV;
    std::shared_ptr<double> fPrimaryPy_MeV;
    std::shared_ptr<double> fPrimaryPz_MeV;
    std::shared_ptr<double> fPrimaryX_mm;
    std::shared_ptr<double> fPrimaryY_mm;
    std::shared_ptr<double> fPrimaryZ_mm;

    // --- scoring-plane crossings ---
    std::shared_ptr<std::vector<int>>    fSpPlane;
    std::shared_ptr<std::vector<int>>    fSpTrackID;
    std::shared_ptr<std::vector<int>>    fSpParentID;
    std::shared_ptr<std::vector<int>>    fSpPDG;
    std::shared_ptr<std::vector<double>> fSpX_mm;
    std::shared_ptr<std::vector<double>> fSpY_mm;
    std::shared_ptr<std::vector<double>> fSpZ_mm;
    std::shared_ptr<std::vector<double>> fSpPx_MeV;
    std::shared_ptr<std::vector<double>> fSpPy_MeV;
    std::shared_ptr<std::vector<double>> fSpPz_MeV;

private:
    EventStore* m_store;
    std::string m_outFile;
    std::unique_ptr<ROOT::RNTupleWriter> m_writer;
};
