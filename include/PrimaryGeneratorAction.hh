#pragma once
//  ===========================================================================
//  PrimaryGeneratorAction.hh
//  ---------------------------------------------------------------------------
//  Two generation modes:
//
//   1) FIXED GUN (default)
//        One muon per event along a fixed direction from the departure point,
//        with a momentum magnitude given on the command line.
//
//   2) FLUX FILE  (enabled with SetFluxFile)
//        One muon per event, read entry-by-entry from a ROOT TTree such as
//        "PlaneHAPoint" with branches:
//            fX, fY, fZ, fPx, fPy, fPz, fW   (all Double_t)
//        The transverse position (fX, fY) and the full momentum vector
//        (fPx, fPy, fPz) are taken from the file; fZ is IGNORED and replaced by
//        our origin z (the z set via SetPositionMM).  fW is the event weight,
//        forwarded to the output via EventStore::weight.
//
//        File units are configurable (SetFluxUnits): FairShip-style ntuples
//        store position in cm and momentum in GeV/c, which are the defaults.
//
//        If the tree has an `fPdgCode` branch, the particle type is taken from
//        it per entry (the leaf type is auto-detected: Int_t/Double_t/Float_t/
//        Long64_t).  Entries whose PDG code is unknown to Geant4, and trees
//        with no fPdgCode branch, fall back to the SetParticle type (default
//        mu-).  Use SetIgnoreFluxPdg(true) to force the fallback for all.
//  ===========================================================================

#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4ParticleGun.hh"
#include "G4ThreeVector.hh"

#include <memory>
#include <string>

class EventStore;
class TFile;
class TTree;
class G4ParticleDefinition;

class PrimaryGeneratorAction : public G4VUserPrimaryGeneratorAction
{
public:
    explicit PrimaryGeneratorAction(EventStore* store);
    ~PrimaryGeneratorAction() override;

    void GeneratePrimaries(G4Event* event) override;

    // ---- fixed-gun configuration ----
    void SetParticle  (const std::string& name);
    void SetMomentumGeV(double pGeV);
    void SetDirection (const G4ThreeVector& dir);
    void SetPositionMM(const G4ThreeVector& posMM);   // also sets the origin z

    // ---- flux-file configuration ----
    /// Multipliers converting file units to the simulation's units.
    ///   posToMm : file position unit -> mm   (cm => 10.0, mm => 1.0)
    ///   momToGeV: file momentum unit -> GeV  (GeV => 1.0, MeV => 1e-3)
    void SetFluxUnits(double posToMm, double momToGeV);

    /// If true, ignore any fPdgCode branch and use the SetParticle type for all
    /// flux entries.  Call before SetFluxFile.
    void SetIgnoreFluxPdg(bool b) { m_ignorePdg = b; }

    /// Open @p file and attach to TTree @p tree, starting at entry @p start.
    /// Returns false (and stays in fixed-gun mode) on any failure.
    bool SetFluxFile(const std::string& file,
                     const std::string& tree  = "PlaneHAPoint",
                     long               start = 0);

    /// Number of entries available from the start entry to the end of the tree.
    long GetFluxAvailable() const;
    bool UsingFlux() const { return m_useFlux; }

    const G4ParticleGun* GetGun() const { return m_gun.get(); }

private:
    void applyGun();                       // push fixed p/dir into the gun
    void generateFixed(G4Event* event);
    void generateFromFlux(G4Event* event);
    void cachePrimary(G4Event* event);     // copy fired primary into EventStore
    int  currentFluxPdg() const;           // decode the bound fPdgCode buffer

    std::unique_ptr<G4ParticleGun> m_gun;
    EventStore*   m_store;

    // fixed gun
    double        m_momentumGeV = 100.0;
    G4ThreeVector m_dir         = {0, 0, 1};
    double        m_originZ_mm  = 2100.0;   // overridden by SetPositionMM (main uses
                                            // SimConfig::departure_z_mm = iron face)

    // flux file
    bool   m_useFlux    = false;
    TFile* m_fluxFile   = nullptr;
    TTree* m_fluxTree   = nullptr;
    long   m_entry      = 0;
    long   m_startEntry = 0;
    long   m_nEntries   = 0;
    double m_posToMm    = 10.0;   // default: cm -> mm
    double m_momToGeV   = 1.0;    // default: GeV -> GeV
    bool   m_warnedEnd  = false;

    // branch buffers
    double m_fX = 0, m_fY = 0, m_fZ = 0;
    double m_fPx = 0, m_fPy = 0, m_fPz = 0;
    double m_fW = 1.0;

    // per-entry particle type from an optional fPdgCode branch
    bool   m_ignorePdg  = false;   // user forced the fallback particle
    bool   m_useFluxPdg = false;   // a usable fPdgCode branch is bound
    bool   m_warnedPdg  = false;
    int    m_pdgKind    = 0;       // 0=none 1=Int 2=Double 3=Float 4=Long64
    int        m_fPdgI = 0;
    double     m_fPdgD = 0.0;
    float      m_fPdgF = 0.0f;
    long long  m_fPdgL = 0;
    int                   m_lastPdg = 0;        // tiny lookup cache
    G4ParticleDefinition* m_lastDef = nullptr;
    G4ParticleDefinition* m_fallbackDef = nullptr;  // from SetParticle (default mu-)
};
