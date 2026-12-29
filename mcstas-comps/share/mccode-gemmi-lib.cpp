/*******************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright (C) 1997-2026, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*
* Library: share/mccode-gemmi-lib.cpp
*
* %Identification
* Written by: Peter Willendrup
* Date: December 2026
* Origin: DTU
*
* C interface to the structure factors of gemmi (https://gemmi.readthedocs.io), for
* MX_crystal, which loads this library at run time. Other cross sections are taken from
* NCrystal. Optional, built by CMake with -DENABLE_GEMMI=ON, or by hand in this folder,
* e.g. in a conda environment with gemmi (.dylib on macOS):
*   c++ -O2 -std=c++17 -shared -fPIC mccode-gemmi-lib.cpp -o libmccode_gemmi.so
*     -I$CONDA_PREFIX/include -L$CONDA_PREFIX/lib -Wl,-rpath,$CONDA_PREFIX/lib -lgemmi_cpp -lNCrystal
*
*******************************************************************************/
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <gemmi/dencalc.hpp>
#include <gemmi/fourier.hpp>
#include <gemmi/mmcif.hpp>
#include <gemmi/mmread_gz.hpp>
#include <gemmi/neutron92.hpp>
#include <gemmi/read_cif.hpp>
#include <gemmi/sfcalc.hpp>
#include <gemmi/smcif.hpp>
#include <gemmi/solmask.hpp>
#include <NCrystal/ncrystal.h>

typedef gemmi::Neutron92<float> Neutron;

/* Check an atom, and add its absorption (2200 m/s) and incoherent cross sections [barn] */
static void add_atom(double sigma[2], const std::string& name, gemmi::Element el, double occ, double x, double y, double z) {
  if (!Neutron::has(el.elem))
    throw std::runtime_error("no neutron scattering length for atom " + name);
  if (!std::isfinite(x + y + z))
    throw std::runtime_error("no position for atom " + name);
  ncrystal_atomdata_t atom = ncrystal_create_atomdata_fromdb(el.atomic_number(), el == gemmi::El::D ? 2 : 0);
  if (!ncrystal_valid(&atom))
    throw std::runtime_error("no neutron cross sections for atom " + name);
  const char *label, *descr;
  double mass, inc, coh, abs;
  unsigned ncomp, Z, A;
  ncrystal_atomdata_getfields(atom, &label, &descr, &mass, &inc, &coh, &abs, &ncomp, &Z, &A);
  ncrystal_unref(&atom);
  sigma[0] += occ * abs;
  sigma[1] += occ * inc;
}

/* Give hydrogens with zero occupancy that of the atom they are bound to: "gemmi h" writes
   zero where the position is not unique. Then, for d2o >= 0, replace this fraction of the
   hydrogens bound to N, O and S by deuterium. */
static void prepare_h(gemmi::Residue& res, float d2o) {
  size_t n = res.atoms.size();
  for (size_t i = 0; i < n; i++) {
    gemmi::Atom h = res.atoms[i];
    if (h.element != gemmi::El::H)
      continue;
    const gemmi::Atom* bound = nullptr;
    for (const gemmi::Atom& a : res.atoms)
      if (!a.is_hydrogen() && (!a.altloc || !h.altloc || a.altloc == h.altloc)
          && (!bound || a.pos.dist_sq(h.pos) < bound->pos.dist_sq(h.pos)))
        bound = &a;
    if (bound && h.occ == 0)
      res.atoms[i].occ = h.occ = bound->occ;
    if (d2o < 0 || !bound || (bound->element != gemmi::El::N && bound->element != gemmi::El::O && bound->element != gemmi::El::S))
      continue;
    res.atoms[i].occ = h.occ * (1 - d2o);
    h.element = gemmi::El::D;
    h.occ *= d2o;
    res.atoms.push_back(h);
  }
}

/* Write all reflections with d >= dmin, both Friedel mates included */
template <typename FCalc>
static long fill_rows(const gemmi::UnitCell& u, double dmin, double cell[6], double** rows, FCalc F) {
  const double c[6] = {u.a, u.b, u.c, u.alpha, u.beta, u.gamma};
  std::copy(c, c + 6, cell);
  gemmi::Miller m = u.get_hkl_limits(dmin);
  size_t size = (size_t)(2 * m[0] + 1) * (2 * m[1] + 1) * (2 * m[2] + 1);
  double* r = (double*)malloc(size * 4 * sizeof(double));
  if (!r)
    throw std::runtime_error("can not allocate the reflections");
  long n = 0, kept = 0;
  double F2max = 0;
  for (int h = -m[0]; h <= m[0]; h++)
    for (int k = -m[1]; k <= m[1]; k++)
      for (int l = -m[2]; l <= m[2]; l++) {
        gemmi::Miller hkl = {{h, k, l}};
        if ((!h && !k && !l) || u.calculate_1_d2(hkl) > 1 / (dmin * dmin))
          continue;
        double* q = r + 4 * n++;
        q[0] = h;
        q[1] = k;
        q[2] = l;
        q[3] = std::norm(F(hkl));
        F2max = std::max(F2max, q[3]);
      }
  /* Drop systematic absences, which are only zero to rounding */
  for (long i = 0; i < n; i++)
    if (r[4 * i + 3] > 1e-10 * F2max) {
      std::copy(r + 4 * i, r + 4 * i + 4, r + 4 * kept);
      kept++;
    }
  *rows = r;
  return kept;
}

/* Calculate |F|^2 [fm^2] from a PDB, mmCIF or small molecule CIF file. Returns the
   number of reflections, or -1. rows is allocated and holds h,k,l,|F|^2 for each.
   cell is a,b,c [AA], alpha,beta,gamma [deg]. sigma is absorption at 2200 m/s and
   incoherent [barn], per unit cell. d2o is the D2O fraction of the solvent, for H/D
   exchange and bulk solvent, or -1 for none. no_h is set if hydrogen seems to be missing. */
extern "C"
#ifdef _WIN32
__declspec(dllexport)
#endif
long mccode_gemmi_reflections(const char* file, double dmin, double d2o, double cell[6], double sigma[2],
                                         int* no_h, double** rows) {
  sigma[0] = sigma[1] = 0;
  *no_h = 0;
  try {
    gemmi::Structure st;
    gemmi::SmallStructure sm;
    if (gemmi::coor_format_from_ext_gz(file) == gemmi::CoorFormat::Mmcif) {
      gemmi::cif::Document doc = gemmi::read_cif_gz(file, 0); /* 0: accept duplicate tags */
      if (doc.blocks.empty())
        throw std::runtime_error("empty file");
      sm = gemmi::make_small_structure_from_block(doc.blocks[0]);
      if (sm.sites.empty())
        st = gemmi::make_structure(std::move(doc));
    } else
      st = gemmi::read_structure_gz(file);
    if (sm.sites.empty()) {
      if (st.models.empty() || st.models[0].chains.empty())
        throw std::runtime_error("no atoms");
      if (!st.cell.is_crystal() || !st.find_spacegroup())
        throw std::runtime_error("no unit cell or space group");
      bool has_c = false, has_h = false, has_d = false;
      for (const gemmi::Chain& chain : st.models[0].chains)
        for (const gemmi::Residue& res : chain.residues)
          for (const gemmi::Atom& a : res.atoms) {
            has_c |= a.element == gemmi::El::C;
            has_h |= a.element == gemmi::El::H;
            has_d |= a.element == gemmi::El::D;
          }
      *no_h = has_c && !has_h && !has_d;
      if (!has_d)
        for (gemmi::Chain& chain : st.models[0].chains)
          for (gemmi::Residue& res : chain.residues)
            prepare_h(res, d2o);
      for (const gemmi::Chain& chain : st.models[0].chains)
        for (const gemmi::Residue& res : chain.residues)
          for (const gemmi::Atom& a : res.atoms)
            add_atom(sigma, chain.name + "/" + res.str() + "/" + a.name, a.element, a.occ, a.pos.x, a.pos.y, a.pos.z);
      for (int i = 0; i < 2; i++)
        sigma[i] *= st.find_spacegroup()->operations().order();
      gemmi::DensityCalculator<Neutron, float> dc;
      dc.d_min = dmin;
      dc.grid.setup_from(st);
      dc.set_refmac_compatible_blur(st.models[0]);
      dc.put_model_density_on_grid(st.models[0]);
      auto F = gemmi::transform_map_to_f_phi(dc.grid, /*half_l=*/true);
      if (d2o < 0)
        return fill_rows(st.cell, dmin, cell, rows,
                         [&](const gemmi::Miller& hkl) { return F.get_value_by_hkl(hkl, dc.blur); });

      /* Flat bulk solvent, with the usual smoothing of its edge, B = 46 AA^2 */
      gemmi::Grid<float> mask;
      mask.setup_from(st, std::min(0.4, dmin / 3)); /* fine enough for the radii of the mask */
      gemmi::SolventMasker(gemmi::AtomicRadiiSet::Refmac).put_mask_on_grid(mask, st.models[0]);
      double sum = 0;
      for (float m : mask.data)
        sum += m;
      const double v_water = 29.9; /* AA^3 per molecule */
      double n_water = sum / mask.data.size() * st.cell.volume / v_water;
      add_atom(sigma, "solvent", gemmi::El::O, n_water, 0, 0, 0);
      add_atom(sigma, "solvent", gemmi::El::H, 2 * (1 - d2o) * n_water, 0, 0, 0);
      add_atom(sigma, "solvent", gemmi::El::D, 2 * d2o * n_water, 0, 0, 0);
      float rho = (Neutron::get_(gemmi::El::O) + 2 * (1 - d2o) * Neutron::get_(gemmi::El::H)
                   + 2 * d2o * Neutron::get_(gemmi::El::D)) / v_water;
      auto M = gemmi::transform_map_to_f_phi(mask, /*half_l=*/true);
      return fill_rows(st.cell, dmin, cell, rows, [&](const gemmi::Miller& hkl) {
        float smooth = std::exp(-46 * st.cell.calculate_stol_sq(hkl));
        return F.get_value_by_hkl(hkl, dc.blur) + rho * smooth * M.get_value_by_hkl(hkl);
      });
    }
    if (d2o >= 0)
      throw std::runtime_error("d2o is only for PDB and mmCIF files");
    if (!sm.cell.is_crystal() || (!sm.spacegroup && sm.cell.images.empty()))
      throw std::runtime_error("no unit cell or space group");
    sm.change_occupancies_to_crystallographic();
    for (const gemmi::SmallStructure::Site& s : sm.sites)
      add_atom(sigma, s.label, s.element, s.occ, s.fract.x, s.fract.y, s.fract.z);
    for (int i = 0; i < 2; i++)
      sigma[i] *= sm.cell.images.size() + 1;
    gemmi::StructureFactorCalculator<Neutron> calc(sm.cell);
    return fill_rows(sm.cell, dmin, cell, rows,
                     [&](const gemmi::Miller& hkl) { return calc.calculate_sf_from_small_structure(sm, hkl); });
  } catch (std::exception& e) {
    fprintf(stderr, "mccode-gemmi-lib: %s: %s\n", file, e.what());
    return -1;
  }
}
