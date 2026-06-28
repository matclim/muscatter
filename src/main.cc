//  ===========================================================================
//  main.cc  -  Muon multiple-scattering on an iron block (GeoModel + Geant4)
//  ---------------------------------------------------------------------------
//  A single muon is fired straight along +Z from the departure point through a
//  long iron block; thin scoring planes record (x,y,z,px,py,pz) of every
//  crossing so the angular/positional deviation from multiple scattering can be
//  reconstructed downstream.
//
//  Usage examples
//  --------------
//    # 10000 muons at 100 GeV/c, batch
//    ./run_muscatter --n-events 10000 --momentum-GeV 100 --output run100.root
//
//    # interactive viewer
//    ./run_muscatter --visualize
//
//    # export geometry to GDML
//    ./run_muscatter --write-gdml --gdml-out muscatter.gdml --n-events 0
//
//  Options
//  -------
//    --n-events <N>            events to simulate            (default 0)
//    --momentum-GeV <p>        muon momentum |p| [GeV/c]     (default 100)
//    --particle <name>         Geant4 particle name          (default mu-)
//    --pos-mm <x> <y> <z>      gun position [mm]             (default 0 0 2100)
//    --dir <px> <py> <pz>      direction vector              (default 0 0 1)
//    --output <file>           ROOT output file              (default muscatter.root)
//    --seed <N>                random seed; 0 = time-based   (default 0)
//    --visualize               open the interactive viewer
//    --write-gdml              export geometry to GDML
//    --gdml-out <file>         GDML filename                 (default muscatter.gdml)
//    --help                    print this message
//  ===========================================================================

#include "EventStore.hh"
#include "DetectorConstruction.hh"
#include "PrimaryGeneratorAction.hh"
#include "RunAction.hh"
#include "EventAction.hh"

#include "G4RunManagerFactory.hh"
#include "G4UImanager.hh"
#include "G4UIExecutive.hh"
#include "G4VisExecutive.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "FTFP_BERT.hh"

#include <iostream>
#include <memory>
#include <string>
#include <stdexcept>

struct Options {
    bool        visualize  = false;
    int         nEvents    = 0;
    double      momentumGeV = 100.0;
    std::string particle   = "mu-";
    double      posX_mm    = 0.0;
    double      posY_mm    = 0.0;
    double      posZ_mm    = SimConfig{}.departure_z_mm;  // = iron face (2100), both modes
    double      dirX       = 0.0;
    double      dirY       = 0.0;
    double      dirZ       = 1.0;
    std::string outFile    = "muscatter.root";
    long        seed       = 0;
    bool        writeGdml  = false;
    std::string gdmlOut    = "muscatter.gdml";
    // flux-file input
    std::string fluxFile   = "";            // empty => fixed gun
    std::string fluxTree   = "PlaneHAPoint";
    long        fluxStart  = 0;
    std::string fluxPosUnit = "cm";         // cm | mm
    std::string fluxMomUnit = "GeV";        // GeV | MeV
    bool        fluxIgnorePdg = false;      // force --particle even if fPdgCode present
};

static void printUsage(const char* prog)
{
    std::cout <<
        "Usage: " << prog << " [options]\n"
        "  --n-events <N>          events to simulate          (default 0)\n"
        "  --momentum-GeV <p>      muon momentum |p| [GeV/c]   (default 100)\n"
        "  --particle <name>       Geant4 particle name        (default mu-)\n"
        "  --pos-mm <x> <y> <z>    gun position [mm]           (default 0 0 2100)\n"
        "  --dir <px> <py> <pz>    direction vector            (default 0 0 1)\n"
        "  --output <file>         ROOT output file            (default muscatter.root)\n"
        "  --seed <N>              random seed; 0=time-based   (default 0)\n"
        "  --visualize             open the interactive viewer\n"
        "  --write-gdml            export geometry to GDML\n"
        "  --gdml-out <file>       GDML filename               (default muscatter.gdml)\n"
        "  --flux-file <file>      read primaries from a ROOT TTree (e.g. PlaneHAPoint)\n"
        "  --flux-tree <name>      TTree name                  (default PlaneHAPoint)\n"
        "  --flux-start <N>        first entry to read         (default 0)\n"
        "  --flux-pos-unit <u>     file position unit: cm|mm   (default cm)\n"
        "  --flux-mom-unit <u>     file momentum unit: GeV|MeV  (default GeV)\n"
        "  --flux-ignore-pdg       ignore fPdgCode; use --particle for all entries\n"
        "  --help                  print this message\n";
}

static const char* nextArg(int i, int argc, char** argv)
{
    if (i >= argc || argv[i][0] == '-')
        throw std::runtime_error(std::string("Missing value for ") + argv[i-1]);
    return argv[i];
}

static Options parseArgs(int argc, char** argv)
{
    Options o;
    for (int i = 1; i < argc; ++i) {
        std::string a(argv[i]);
        if      (a == "--help" || a == "-h") { printUsage(argv[0]); std::exit(0); }
        else if (a == "--visualize" || a == "--vis") o.visualize = true;
        else if (a == "--n-events")     o.nEvents     = std::stoi(nextArg(++i, argc, argv));
        else if (a == "--momentum-GeV") o.momentumGeV = std::stod(nextArg(++i, argc, argv));
        else if (a == "--particle")     o.particle    = nextArg(++i, argc, argv);
        else if (a == "--output")       o.outFile     = nextArg(++i, argc, argv);
        else if (a == "--seed")         o.seed        = std::stol(nextArg(++i, argc, argv));
        else if (a == "--write-gdml")   o.writeGdml   = true;
        else if (a == "--gdml-out")     o.gdmlOut     = nextArg(++i, argc, argv);
        else if (a == "--flux-file")    o.fluxFile    = nextArg(++i, argc, argv);
        else if (a == "--flux-tree")    o.fluxTree    = nextArg(++i, argc, argv);
        else if (a == "--flux-start")   o.fluxStart   = std::stol(nextArg(++i, argc, argv));
        else if (a == "--flux-pos-unit")o.fluxPosUnit = nextArg(++i, argc, argv);
        else if (a == "--flux-mom-unit")o.fluxMomUnit = nextArg(++i, argc, argv);
        else if (a == "--flux-ignore-pdg") o.fluxIgnorePdg = true;
        else if (a == "--pos-mm") {
            o.posX_mm = std::stod(nextArg(++i, argc, argv));
            o.posY_mm = std::stod(nextArg(++i, argc, argv));
            o.posZ_mm = std::stod(nextArg(++i, argc, argv));
        }
        else if (a == "--dir") {
            o.dirX = std::stod(nextArg(++i, argc, argv));
            o.dirY = std::stod(nextArg(++i, argc, argv));
            o.dirZ = std::stod(nextArg(++i, argc, argv));
        }
        else throw std::runtime_error("Unknown option: " + a);
    }
    return o;
}

int main(int argc, char** argv)
{
    Options opt;
    try { opt = parseArgs(argc, argv); }
    catch (const std::exception& e) {
        std::cerr << "[muscatter] Error: " << e.what() << "\n";
        printUsage(argv[0]);
        return 1;
    }

    std::cout << "[muscatter] Configuration:\n"
              << "  n-events   : " << opt.nEvents     << "\n"
              << "  particle   : " << opt.particle    << "\n"
              << "  momentum   : " << opt.momentumGeV << " GeV/c\n"
              << "  position   : (" << opt.posX_mm << ", " << opt.posY_mm
              << ", " << opt.posZ_mm << ") mm\n"
              << "  direction  : (" << opt.dirX << ", " << opt.dirY
              << ", " << opt.dirZ << ")\n"
              << "  output     : " << opt.outFile     << "\n"
              << "  seed       : " << opt.seed        << "\n";

    std::unique_ptr<G4UIExecutive> ui;
    if (opt.visualize)
        ui = std::make_unique<G4UIExecutive>(argc, argv);

    auto store = std::make_unique<EventStore>();

    auto* runManager =
        G4RunManagerFactory::CreateRunManager(G4RunManagerType::SerialOnly);

    if (opt.seed != 0)
        G4Random::setTheSeed(opt.seed);

    if (opt.writeGdml)
        ::setenv("G4_GDML_OUT", opt.gdmlOut.c_str(), 1);

    auto* det = new DetectorConstruction(store.get(), SimConfig{},
                                         opt.writeGdml, opt.gdmlOut);
    runManager->SetUserInitialization(det);

    auto* pl = new FTFP_BERT;
    pl->SetVerboseLevel(0);
    runManager->SetUserInitialization(pl);

    auto* runAction   = new RunAction(store.get(), opt.outFile);
    auto* eventAction = new EventAction(store.get(), runAction);
    auto* primaryGen  = new PrimaryGeneratorAction(store.get());

    // Configure the gun from the CLI.
    primaryGen->SetParticle(opt.particle);
    primaryGen->SetPositionMM(G4ThreeVector(opt.posX_mm * mm,
                                            opt.posY_mm * mm,
                                            opt.posZ_mm * mm));
    primaryGen->SetDirection(G4ThreeVector(opt.dirX, opt.dirY, opt.dirZ));
    primaryGen->SetMomentumGeV(opt.momentumGeV);

    // ── optional flux-file input ───────────────────────────────────────────
    if (!opt.fluxFile.empty()) {
        const double posScale = (opt.fluxPosUnit == "mm")  ? 1.0   : 10.0;   // cm default
        const double momScale = (opt.fluxMomUnit == "MeV") ? 1.0e-3 : 1.0;   // GeV default
        primaryGen->SetFluxUnits(posScale, momScale);
        primaryGen->SetIgnoreFluxPdg(opt.fluxIgnorePdg);

        if (!primaryGen->SetFluxFile(opt.fluxFile, opt.fluxTree, opt.fluxStart)) {
            std::cerr << "[muscatter] Error: could not set up flux file '"
                      << opt.fluxFile << "'\n";
            delete runManager;
            return 1;
        }

        const long avail = primaryGen->GetFluxAvailable();
        if (opt.nEvents <= 0 || opt.nEvents > avail)
            opt.nEvents = static_cast<int>(avail);   // process all available

        std::cout << "[muscatter] Flux input enabled: " << avail
                  << " entries available, will process " << opt.nEvents << "\n";
    }

    runManager->SetUserAction(primaryGen);
    runManager->SetUserAction(runAction);
    runManager->SetUserAction(eventAction);

    auto visManager = std::make_unique<G4VisExecutive>("Quiet");
    visManager->Initialize();

    auto* UI = G4UImanager::GetUIpointer();
    UI->ApplyCommand("/run/initialize");

    if (opt.nEvents > 0)
        UI->ApplyCommand("/run/beamOn " + std::to_string(opt.nEvents));

    if (opt.visualize) {
        UI->ApplyCommand("/vis/open OGL 1024x768");
        UI->ApplyCommand("/vis/drawVolume");
        UI->ApplyCommand("/vis/viewer/set/viewpointThetaPhi 70 20");
        UI->ApplyCommand("/vis/viewer/zoom 1.2");
        UI->ApplyCommand("/vis/scene/add/axes 0 0 0 1000 mm");
        UI->ApplyCommand("/vis/scene/add/trajectories smooth");
        UI->ApplyCommand("/vis/modeling/trajectories/create/drawByParticleID");
        UI->ApplyCommand("/vis/scene/endOfEventAction accumulate");
        if (opt.nEvents == 0)
            UI->ApplyCommand("/run/beamOn 5");
        ui->SessionStart();
    }

    delete runManager;
    return 0;
}
