# MuScatter — muon multiple scattering on an iron block

GeoModel geometry → Geant4 (via `GeoModel2G4`) simulation of muon multiple
scattering through a long iron block. Thin scoring planes record the phase
space `(x, y, z, px, py, pz)` of every particle that crosses them, so the
positional/angular deviation built up along the block (and downstream) can be
reconstructed.

The project follows the same architecture as the SND example you provided:
pure GeoModel builders → `ExtParameterisedVolumeBuilder` → Geant4, a shared
`EventStore`, sensitive detectors writing hit collections, and a ROOT
`RNTuple` written by `RunAction` / `EventAction`.

## Geometry (all in `include/SimConfig.h`)

| Element              | Default                                  |
|----------------------|------------------------------------------|
| Departure point (gun)| z = 4000 mm, dir (0,0,1)                  |
| Iron block           | z = 2100 → 32720 mm, 3 m (x) × 2 m (y) transverse|
| Scoring planes       | z = 10 mm, then every 1000 mm up to one plane just past the iron (33010 mm), plus z = 83120 mm and z = 96420 mm |

### Two things to check before a physics run

1. **The default gun (z = 4000) sits inside the iron block (2100 → 32720).**
   This is taken straight from the spec. The builder handles it correctly: any
   scoring plane or the departure marker whose z falls inside the iron is placed
   as a *daughter of the iron volume* and given the iron material, so it adds a
   geometry boundary (for scoring) but no extra scattering and no overlap. If
   you actually want the muons to start in air upstream of the iron, change
   `departure_z_mm` in `SimConfig.h` **and** the `--pos-mm` default / argument.

2. **"Origin plane" was read as z = 0**, so the first scoring plane is at
   z = 10 mm. With the gun at z = 4000 firing +z, the planes at z < 4000 are
   never crossed by the primary muon (they will simply be empty for it). If the
   intended origin is the departure point, set `scoring_first_z_mm = 4010` (or
   whatever offset you want) in `SimConfig.h`.

Every number above is a field in `SimConfig`; nothing else needs editing to
change the layout. `SimConfig::scoringPlaneZ()` returns the full ordered list.

## Build

Needs GeoModel (Core + G4 bridge), Geant4 (with `gdml`, `vis_all`, `ui_all`),
and ROOT (with `ROOTNTuple`) — the same stack the SND example builds against.

```bash
cd muscatter
cmake -S . -B build
cmake --build build -j
```

## Run

```bash
# 10000 muons at 100 GeV/c
./build/run_muscatter --n-events 10000 --momentum-GeV 100 --output run100.root

# different momentum / particle
./build/run_muscatter --n-events 10000 --momentum-GeV 50 --particle mu+ --output run50.root

# interactive geometry view (fires a few muons)
./build/run_muscatter --visualize

# export the geometry to GDML for inspection
./build/run_muscatter --n-events 0 --write-gdml --gdml-out muscatter.gdml
```

The muon gun is configured by **momentum** (`--momentum-GeV`, the magnitude of
`p`), applied along `--dir`.

### Flux-file input

Instead of the fixed gun, primaries can be read entry-by-entry from a ROOT
TTree (e.g. `PlaneHAPoint`) with `Double_t` branches
`fX, fY, fZ, fPx, fPy, fPz, fW`:

```bash
# fire one muon per tree entry; --n-events omitted => all entries
./build/run_muscatter --flux-file muonflux.root --output bg.root

# choose tree, a starting entry, and an event cap
./build/run_muscatter --flux-file muonflux.root --flux-tree PlaneHAPoint \
                      --flux-start 0 --n-events 100000 --output bg.root
```

`--flux-start <N>` begins reading at entry `N`, and `--n-events <M>` caps how
many are read, so `--flux-start N --n-events M` processes entries `[N, N+M)`.
This is how you start from different points in the file — e.g. to split one
large flux file across parallel jobs (job 0: `--flux-start 0 --n-events 1e6`,
job 1: `--flux-start 1000000 --n-events 1e6`, …). With `--n-events` omitted it
reads from `N` to the end.

Per entry: the transverse position `(fX, fY)` and the full momentum vector
`(fPx, fPy, fPz)` are taken from the file; **`fZ` is ignored** and replaced by
the origin z (the z component of `--pos-mm`, default 4000 mm); **`fW` is written
to the output** as the `weight` branch.

**Particle type.** If the tree has an `fPdgCode` branch, the particle is set
per entry from it (the leaf type is auto-detected — `Int_t`, `Double_t`,
`Float_t`, or `Long64_t`). Entries with a PDG code Geant4 doesn't know, and
trees without an `fPdgCode` branch, fall back to `--particle` (default `mu-`).
Pass `--flux-ignore-pdg` to force `--particle` for every entry. The actual
fired PDG is recorded in the `primaryPDG` output branch.

**Units.** File units default to FairShip conventions — position in **cm**,
momentum in **GeV/c**. Override with `--flux-pos-unit cm|mm` and
`--flux-mom-unit GeV|MeV` if your file differs. Getting this wrong silently
mis-scales everything, so confirm it against your file.

## Output (RNTuple `muScatter`)

One entry per event.

Event header: `eventID`, `weight`, `primaryPDG`, `primaryP_MeV`,
`primaryPx/Py/Pz_MeV`, `primaryX/Y/Z_mm`.

Scoring crossings (parallel `std::vector` branches, one element per crossing):
`sp_plane` (plane index, = its order in `scoringPlaneZ()`), `sp_trackID`,
`sp_parentID`, `sp_pdg`, `sp_x_mm`, `sp_y_mm`, `sp_z_mm`,
`sp_px_MeV`, `sp_py_MeV`, `sp_pz_MeV`.

Select the primary muon at each plane with `sp_trackID == 1`. Positions are at
the upstream face of each plane in the world frame; momenta carry the full
`|p|`, so the scattering angle at a plane is
`theta = atan2(sqrt(px^2+py^2), pz)`.

## Quick analysis sketch (uproot)

```python
import uproot, numpy as np

ev = uproot.open("run100.root")["muScatter"].arrays(library="np")

# flatten crossings, keep the primary muon only
import awkward as ak
t = uproot.open("run100.root")["muScatter"].arrays(
        ["sp_plane","sp_trackID","sp_z_mm","sp_px_MeV","sp_py_MeV","sp_pz_MeV"])
prim = t.sp_trackID == 1
z   = ak.flatten(t.sp_z_mm[prim])
px  = ak.flatten(t.sp_px_MeV[prim])
py  = ak.flatten(t.sp_py_MeV[prim])
pz  = ak.flatten(t.sp_pz_MeV[prim])
theta = np.arctan2(np.hypot(px, py), pz)          # scattering angle [rad]

# RMS scattering angle vs plane z
import numpy as np
for zz in np.unique(np.asarray(z)):
    m = np.asarray(z) == zz
    print(f"z = {zz:8.1f} mm   theta_RMS = {np.std(np.asarray(theta)[m])*1e3:7.3f} mrad")
```
