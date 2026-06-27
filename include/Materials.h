#pragma once
//  ===========================================================================
//  Materials.h
//  ---------------------------------------------------------------------------
//  Header-only GeoModel material definitions for the muon-scattering setup.
//  No class, no separate translation unit — just inline functions returning
//  shared GeoMaterial singletons.
//
//     materials::air()     world / downstream region
//     materials::iron()    the scattering block (and in-iron scoring planes)
//     materials::vacuum()  optional non-interacting filler
//
//  IMPORTANT — units are written as `GMU::mm`, `GMU::g`, etc. using a namespace
//  *alias* (not `using namespace GeoModelKernelUnits;`).  A using-directive would
//  bring GeoModel's unit names into scope and clash with CLHEP's identically
//  named units (`mm`, `g`, `cm3`, ...) in any translation unit that also pulls
//  in Geant4 headers, producing "reference to 'mm' is ambiguous" errors.  A
//  namespace alias introduces no names, so it is safe regardless of what else
//  the including file has dragged in or in what order.
//  ===========================================================================

#include "GeoModelKernel/GeoMaterial.h"
#include "GeoModelKernel/GeoElement.h"
#include "GeoModelKernel/Units.h"

namespace materials {

namespace GMU = GeoModelKernelUnits;

// ---- elements -------------------------------------------------------------
inline const GeoElement* elN()
{
    static const GeoElement* e =
        new GeoElement("Nitrogen", "N", 7, 14.007 * (GMU::g / GMU::mole));
    return e;
}
inline const GeoElement* elO()
{
    static const GeoElement* e =
        new GeoElement("Oxygen", "O", 8, 15.999 * (GMU::g / GMU::mole));
    return e;
}
inline const GeoElement* elFe()
{
    static const GeoElement* e =
        new GeoElement("Iron", "Fe", 26, 55.845 * (GMU::g / GMU::mole));
    return e;
}

// ---- materials ------------------------------------------------------------

// Air (N2 ~80 %, O2 ~20 % by mass), rho = 1.2929e-3 g/cm3 (STP)
inline const GeoMaterial* air()
{
    static GeoMaterial* mat = []{
        auto* m = new GeoMaterial("Air", 1.2929e-3 * (GMU::g / GMU::cm3));
        m->add(const_cast<GeoElement*>(elN()), 0.8);
        m->add(const_cast<GeoElement*>(elO()), 0.2);
        m->lock();
        return m;
    }();
    return mat;
}

// Iron Fe, rho = 7.874 g/cm3
inline const GeoMaterial* iron()
{
    static GeoMaterial* mat = []{
        auto* m = new GeoMaterial("Iron", 7.874 * (GMU::g / GMU::cm3));
        m->add(const_cast<GeoElement*>(elFe()), 1.0);
        m->lock();
        return m;
    }();
    return mat;
}

// Vacuum: near-zero-density nitrogen (GeoModel needs rho > 0 and >= 1 element)
inline const GeoMaterial* vacuum()
{
    static GeoMaterial* mat = []{
        auto* m = new GeoMaterial("Vacuum", 1.0e-25 * (GMU::g / GMU::cm3));
        m->add(const_cast<GeoElement*>(elN()), 1.0);
        m->lock();
        return m;
    }();
    return mat;
}

} // namespace materials
