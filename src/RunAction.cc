#include "RunAction.hh"
#include "EventStore.hh"

#include "G4Run.hh"
#include "G4ios.hh"

#include <ROOT/RNTupleModel.hxx>

// ---------------------------------------------------------------------------

RunAction::RunAction(EventStore* store, const std::string& outFile)
    : m_store(store), m_outFile(outFile)
{}

// ---------------------------------------------------------------------------

void RunAction::BeginOfRunAction(const G4Run* run)
{
    G4cout << "[RunAction] Begin run " << run->GetRunID()
           << " -> output: " << m_outFile << G4endl;

    auto model = ROOT::RNTupleModel::Create();

    // --- event header ---
    fEventID       = model->MakeField<int>   ("eventID");
    fWeight        = model->MakeField<double>("weight");
    fPrimaryPDG    = model->MakeField<int>   ("primaryPDG");
    fPrimaryP_MeV  = model->MakeField<double>("primaryP_MeV");
    fPrimaryPx_MeV = model->MakeField<double>("primaryPx_MeV");
    fPrimaryPy_MeV = model->MakeField<double>("primaryPy_MeV");
    fPrimaryPz_MeV = model->MakeField<double>("primaryPz_MeV");
    fPrimaryX_mm   = model->MakeField<double>("primaryX_mm");
    fPrimaryY_mm   = model->MakeField<double>("primaryY_mm");
    fPrimaryZ_mm   = model->MakeField<double>("primaryZ_mm");

    // --- scoring-plane crossings ---
    fSpPlane    = model->MakeField<std::vector<int>>   ("sp_plane");
    fSpTrackID  = model->MakeField<std::vector<int>>   ("sp_trackID");
    fSpParentID = model->MakeField<std::vector<int>>   ("sp_parentID");
    fSpPDG      = model->MakeField<std::vector<int>>   ("sp_pdg");
    fSpX_mm     = model->MakeField<std::vector<double>>("sp_x_mm");
    fSpY_mm     = model->MakeField<std::vector<double>>("sp_y_mm");
    fSpZ_mm     = model->MakeField<std::vector<double>>("sp_z_mm");
    fSpPx_MeV   = model->MakeField<std::vector<double>>("sp_px_MeV");
    fSpPy_MeV   = model->MakeField<std::vector<double>>("sp_py_MeV");
    fSpPz_MeV   = model->MakeField<std::vector<double>>("sp_pz_MeV");

    m_writer = ROOT::RNTupleWriter::Recreate(std::move(model),
                                             "muScatter", m_outFile);

    G4cout << "[RunAction] RNTuple 'muScatter' created in " << m_outFile << G4endl;
}

// ---------------------------------------------------------------------------

void RunAction::EndOfRunAction(const G4Run* run)
{
    m_writer.reset();   // flush + close
    G4cout << "[RunAction] End run " << run->GetRunID()
           << " - " << run->GetNumberOfEvent()
           << " events written to " << m_outFile << G4endl;
}
