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
| Departure point (gun)| z = 2100 mm (iron upstream face), dir (0,0,1)  |
| Iron block           | z = 2100 → 32720 mm, 3 m (x) × 2 m (y) transverse|
| Scoring planes       | z = 10 mm, then every 1000 mm up to one plane just past the iron (33010 mm), plus z = 83120 mm and z = 96420 mm; all 10 m × 10 m, 1 µm thick (in-iron ones fill 1 µm gaps cut between iron segments) |

### Two things to check before a physics run

1. **Muons originate at the iron upstream face (z = 2100), in both run modes.**
   `departure_z_mm = iron_z0_mm = 2100`, and the gun `--pos-mm` default in
   `main.cc` is taken from `departure_z_mm`, so the fixed gun and the flux
   reader both fire from z = 2100 and the muon traverses the full 30.62 m of
   iron. The iron is split into segments separated by 1 µm gaps at every
   in-iron scoring-plane z, and each scoring plane is a full-size (10 × 10 m)
   world daughter slotted into its gap, so the planes never overlap the iron.
   Total iron removed by the gaps is ~0.03 mm out of 30.6 m — negligible. To
   move the origin, change `departure_z_mm` in `SimConfig.h` (the gun default
   follows automatically) or pass `--pos-mm 0 0 <z>`.

2. **Scoring planes are at fixed lab z** (z = 10, then every metre). With the
   muon origin at z = 2100, the three planes upstream of it (z = 10, 1010,
   2010) sit in the air before the iron and are never crossed by the primary
   (they stay empty for it). The muon's initial state at the origin is recorded
   in the event header (`primary*` branches), and the first plane it reaches is
   z = 3010 (910 mm into the iron). If you want a plane exactly at entry, add
   2100 to `scoring_extra_z_mm`.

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
the origin z (the z component of `--pos-mm`, default 2100 mm = iron face); **`fW` is written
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
