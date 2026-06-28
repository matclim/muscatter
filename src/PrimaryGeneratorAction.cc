#include "PrimaryGeneratorAction.hh"
#include "EventStore.hh"

#include "G4ParticleTable.hh"
#include "G4ParticleDefinition.hh"
#include "G4SystemOfUnits.hh"
#include "G4Event.hh"
#include "G4PrimaryVertex.hh"
#include "G4PrimaryParticle.hh"
#include "G4ios.hh"

#include "TFile.h"
#include "TTree.h"
#include "TBranch.h"
#include "TLeaf.h"

#include <cmath>
#include <string>

// ---------------------------------------------------------------------------

PrimaryGeneratorAction::PrimaryGeneratorAction(EventStore* store)
    : m_store(store)
{
    m_gun = std::make_unique<G4ParticleGun>(1 /*nParticles*/);

    auto* table = G4ParticleTable::GetParticleTable();
    m_fallbackDef = table->FindParticle("mu-");
    m_gun->SetParticleDefinition(m_fallbackDef);

    // Default origin = iron upstream face (0, 0, 2100) mm; main overrides it
    // from SimConfig::departure_z_mm via SetPositionMM, for both run modes.
    m_gun->SetParticlePosition(G4ThreeVector(0, 0, m_originZ_mm * mm));

    applyGun();
}

// ---------------------------------------------------------------------------

PrimaryGeneratorAction::~PrimaryGeneratorAction()
{
    if (m_fluxFile) {
        m_fluxFile->Close();
        delete m_fluxFile;          // also deletes the owned TTree
        m_fluxFile = nullptr;
        m_fluxTree = nullptr;
    }
}

// ---------------------------------------------------------------------------
//  Fixed-gun configuration
// ---------------------------------------------------------------------------

void PrimaryGeneratorAction::SetParticle(const std::string& name)
{
    if (auto* def = G4ParticleTable::GetParticleTable()->FindParticle(name)) {
        m_fallbackDef = def;
        m_gun->SetParticleDefinition(def);
    }
}

void PrimaryGeneratorAction::SetMomentumGeV(double pGeV)
{
    m_momentumGeV = pGeV;
    applyGun();
}

void PrimaryGeneratorAction::SetDirection(const G4ThreeVector& dir)
{
    if (dir.mag() > 0) m_dir = dir.unit();
    applyGun();
}

void PrimaryGeneratorAction::SetPositionMM(const G4ThreeVector& posMM)
{
    m_originZ_mm = posMM.z() / mm;          // remembered as the origin plane z
    m_gun->SetParticlePosition(posMM);
}

void PrimaryGeneratorAction::applyGun()
{
    // SetParticleMomentum sets direction and magnitude (KE derived from mass).
    m_gun->SetParticleMomentum(m_dir.unit() * (m_momentumGeV * GeV));
}

// ---------------------------------------------------------------------------
//  Flux-file configuration
// ---------------------------------------------------------------------------

void PrimaryGeneratorAction::SetFluxUnits(double posToMm, double momToGeV)
{
    m_posToMm  = posToMm;
    m_momToGeV = momToGeV;
}

bool PrimaryGeneratorAction::SetFluxFile(const std::string& file,
                                         const std::string& tree,
                                         long               start)
{
    m_fluxFile = TFile::Open(file.c_str(), "READ");
    if (!m_fluxFile || m_fluxFile->IsZombie()) {
        G4cerr << "[PrimaryGenerator] ERROR: cannot open flux file '"
               << file << "'\n";
        return false;
    }

    m_fluxTree = dynamic_cast<TTree*>(m_fluxFile->Get(tree.c_str()));
    if (!m_fluxTree) {
        G4cerr << "[PrimaryGenerator] ERROR: TTree '" << tree
               << "' not found in '" << file << "'\n";
        return false;
    }

    auto need = [&](const char* bn, double* buf) -> bool {
        if (!m_fluxTree->GetBranch(bn)) {
            G4cerr << "[PrimaryGenerator] ERROR: branch '" << bn
                   << "' missing in tree '" << tree << "'\n";
            return false;
        }
        m_fluxTree->SetBranchAddress(bn, buf);
        return true;
    };

    bool ok = true;
    ok = need("fX",  &m_fX)  && ok;
    ok = need("fY",  &m_fY)  && ok;
    ok = need("fPx", &m_fPx) && ok;
    ok = need("fPy", &m_fPy) && ok;
    ok = need("fPz", &m_fPz) && ok;
    ok = need("fW",  &m_fW)  && ok;
    if (!ok) return false;

    // fZ is deliberately ignored, but bind it if present so GetEntry is clean.
    if (m_fluxTree->GetBranch("fZ"))
        m_fluxTree->SetBranchAddress("fZ", &m_fZ);

    // Optional per-entry PDG code.  Bind a buffer matching the on-disk leaf
    // type (ROOT does NOT convert fundamental types in SetBranchAddress).
    m_useFluxPdg = false;
    m_pdgKind    = 0;
    if (!m_ignorePdg) {
        if (TBranch* pb = m_fluxTree->GetBranch("fPdgCode")) {
            TLeaf* lf = pb->GetLeaf("fPdgCode");
            const std::string tn = lf ? std::string(lf->GetTypeName()) : "";
            if      (tn == "Int_t")     { m_pdgKind = 1; m_fluxTree->SetBranchAddress("fPdgCode", &m_fPdgI); }
            else if (tn == "Double_t")  { m_pdgKind = 2; m_fluxTree->SetBranchAddress("fPdgCode", &m_fPdgD); }
            else if (tn == "Float_t")   { m_pdgKind = 3; m_fluxTree->SetBranchAddress("fPdgCode", &m_fPdgF); }
            else if (tn == "Long64_t" ||
                     tn == "Long_t")    { m_pdgKind = 4; m_fluxTree->SetBranchAddress("fPdgCode", &m_fPdgL); }
            else {
                G4cerr << "[PrimaryGenerator] WARNING: fPdgCode leaf type '" << tn
                       << "' unsupported; falling back to the fixed particle.\n";
            }
            m_useFluxPdg = (m_pdgKind != 0);
            if (m_useFluxPdg)
                G4cout << "[PrimaryGenerator]   per-entry PDG from 'fPdgCode' ("
                       << tn << ")\n";
        } else {
            G4cout << "[PrimaryGenerator]   no fPdgCode branch; using the fixed "
                      "particle for all entries\n";
        }
    }

    m_nEntries   = static_cast<long>(m_fluxTree->GetEntries());
    m_startEntry = (start > 0) ? start : 0;
    m_entry      = m_startEntry;
    m_useFlux    = true;

    G4cout << "[PrimaryGenerator] Flux mode: '" << file << "' tree '" << tree
           << "', " << m_nEntries << " entries, starting at " << m_startEntry
           << "\n[PrimaryGenerator]   pos x,y * " << m_posToMm
           << " -> mm,  p * " << m_momToGeV << " -> GeV,  z forced to origin "
           << m_originZ_mm << " mm\n";
    return true;
}

long PrimaryGeneratorAction::GetFluxAvailable() const
{
    return m_useFlux ? (m_nEntries - m_startEntry) : 0;
}

int PrimaryGeneratorAction::currentFluxPdg() const
{
    switch (m_pdgKind) {
        case 1: return m_fPdgI;
        case 2: return static_cast<int>(std::lround(m_fPdgD));
        case 3: return static_cast<int>(std::lround(m_fPdgF));
        case 4: return static_cast<int>(m_fPdgL);
        default: return 0;
    }
}

// ---------------------------------------------------------------------------
//  Generation
// ---------------------------------------------------------------------------

void PrimaryGeneratorAction::GeneratePrimaries(G4Event* event)
{
    if (m_useFlux) generateFromFlux(event);
    else           generateFixed(event);

    cachePrimary(event);
}

void PrimaryGeneratorAction::generateFixed(G4Event* event)
{
    m_gun->GeneratePrimaryVertex(event);   // position/momentum already applied
    if (m_store) m_store->weight = 1.0;
}

void PrimaryGeneratorAction::generateFromFlux(G4Event* event)
{
    if (m_entry >= m_nEntries) {
        if (!m_warnedEnd) {
            G4cerr << "[PrimaryGenerator] WARNING: flux file exhausted at entry "
                   << m_entry << "; further events will have no primary.\n";
            m_warnedEnd = true;
        }
        return;
    }

    m_fluxTree->GetEntry(m_entry++);

    // Per-entry particle type from fPdgCode (if available).  Must be set before
    // SetParticleMomentum, since the kinetic energy is derived from the mass.
    // Every flux entry is given a definite particle: the PDG one when known,
    // otherwise the fallback (--particle, default mu-).
    if (m_useFluxPdg) {
        const int pdg = currentFluxPdg();
        G4ParticleDefinition* def = nullptr;
        if (pdg != 0) {
            def = (pdg == m_lastPdg) ? m_lastDef
                                     : G4ParticleTable::GetParticleTable()
                                           ->FindParticle(pdg);
            m_lastPdg = pdg;
            m_lastDef = def;
            if (!def && !m_warnedPdg) {
                G4cerr << "[PrimaryGenerator] WARNING: PDG " << pdg
                       << " unknown to Geant4; using the fallback particle for "
                          "such entries.\n";
                m_warnedPdg = true;
            }
        }
        if (!def) def = m_fallbackDef;
        if (def)  m_gun->SetParticleDefinition(def);
    }

    // Transverse position from the file; z forced to our origin plane.
    const G4ThreeVector pos(m_fX * m_posToMm * mm,
                            m_fY * m_posToMm * mm,
                            m_originZ_mm * mm);

    // Full momentum vector from the file.
    const G4ThreeVector p(m_fPx * m_momToGeV * GeV,
                          m_fPy * m_momToGeV * GeV,
                          m_fPz * m_momToGeV * GeV);

    m_gun->SetParticlePosition(pos);
    m_gun->SetParticleMomentum(p);
    m_gun->GeneratePrimaryVertex(event);

    if (m_store) m_store->weight = m_fW;
}

void PrimaryGeneratorAction::cachePrimary(G4Event* event)
{
    if (!m_store) return;

    auto* vtx = event->GetPrimaryVertex();
    auto* prt = vtx ? vtx->GetPrimary() : nullptr;

    m_store->primaryX_mm = vtx ? vtx->GetX0() / mm : 0.0;
    m_store->primaryY_mm = vtx ? vtx->GetY0() / mm : 0.0;
    m_store->primaryZ_mm = vtx ? vtx->GetZ0() / mm : 0.0;

    if (prt) {
        const double px = prt->GetPx(), py = prt->GetPy(), pz = prt->GetPz();
        m_store->primaryPDG    = prt->GetPDGcode();
        m_store->primaryPx_MeV = px / MeV;
        m_store->primaryPy_MeV = py / MeV;
        m_store->primaryPz_MeV = pz / MeV;
        m_store->primaryP_MeV  = std::sqrt(px*px + py*py + pz*pz) / MeV;
    }
}
