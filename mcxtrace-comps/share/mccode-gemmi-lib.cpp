/*******************************************************************************
*
* McXtrace, X-ray tracing package
*         Copyright (C) 1997-2027, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*
* Library: share/mccode-gemmi-lib.cpp
*
* %Identification
* Written by: Peter Willendrup
* Date: January 2027
* Origin: DTU
*
* C interface to the X-ray structure factors and the absorption of gemmi
* (https://gemmi.readthedocs.io), for MX_crystal, which loads this library at run time.
* McStas has its own version, for neutrons. Optional, built by CMake with
* -DENABLE_GEMMI=ON, or by hand in this folder, e.g. in a conda environment with gemmi
* (.dylib on macOS):
*   c++ -O2 -std=c++17 -shared -fPIC mccode-gemmi-lib.cpp -o libmccode_gemmi.so
*     -I$CONDA_PREFIX/include -L$CONDA_PREFIX/lib -Wl,-rpath,$CONDA_PREFIX/lib -lgemmi_cpp
*
*******************************************************************************/
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <gemmi/dencalc.hpp>
#include <gemmi/fourier.hpp>
#include <gemmi/fprime.hpp>
#include <gemmi/it92.hpp>
#include <gemmi/mmcif.hpp>
#include <gemmi/mmread_gz.hpp>
#include <gemmi/read_cif.hpp>
#include <gemmi/sfcalc.hpp>
#include <gemmi/smcif.hpp>
#include <gemmi/solmask.hpp>

typedef gemmi::IT92<float> Xray;
static const double RE_FM = 2.8179403; /* Classical electron radius [fm] */
static const double KEV_AA = 12.398420;

typedef std::map<int, double> Atoms; /* Number of atoms of each element in the unit cell */

static void add_atom(Atoms& atoms, const std::string& name, gemmi::Element el, double occ, double x, double y, double z) {
  if (!Xray::has(el.elem))
    throw std::runtime_error("no form factor for atom " + name);
  if (!std::isfinite(x + y + z))
    throw std::runtime_error("no position for atom " + name);
  atoms[el.atomic_number()] += occ;
}

/* f' of the elements present, at the energy E0 [keV] */
static void add_fprime(gemmi::Addends& addends, const Atoms& atoms, double E0) {
  if (E0 > 0)
    for (const auto& a : atoms)
      addends.set((gemmi::El)a.first, (float)gemmi::cromer_liberman(a.first, 1000 * E0, nullptr));
}

/* Photoelectric absorption of the unit cell [barn], sigma = 2 r_e lambda f'' */
static void absorption(const Atoms& atoms, double n_sym, int nE, const double* E, double* sigma_abs) {
  for (int i = 0; i < nE; i++) {
    sigma_abs[i] = 0;
    for (const auto& a : atoms) {
      double fpp = 0;
      gemmi::cromer_liberman(a.first, 1000 * E[i], &fpp);
      sigma_abs[i] += n_sym * a.second * 2 * RE_FM * KEV_AA / E[i] * fpp * 1e3; /* fm AA -> barn */
    }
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
        q[3] = RE_FM * RE_FM * std::norm(F(hkl));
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

/* Calculate |F|^2 [fm^2], including r_e^2, from a PDB, mmCIF or small molecule CIF file.
   Returns the number of reflections, or -1. rows is allocated and holds h,k,l,|F|^2 for
   each. cell is a,b,c [AA], alpha,beta,gamma [deg]. E0 [keV] is the energy for f', 0: no
   f'. solvent fills the space between the molecules with water. sigma_abs is set to the
   absorption cross section [barn] per unit cell at the nE energies E [keV]. */
extern "C"
#ifdef _WIN32
__declspec(dllexport)
#endif
long mccode_gemmi_xray(const char* file, double dmin, double E0, int solvent, int nE, const double* E, double* sigma_abs,
                       double cell[6], double** rows) {
  try {
    gemmi::Structure st;
    gemmi::SmallStructure sm;
    Atoms atoms;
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
      for (const gemmi::Chain& chain : st.models[0].chains)
        for (const gemmi::Residue& res : chain.residues)
          for (const gemmi::Atom& a : res.atoms)
            add_atom(atoms, chain.name + "/" + res.str() + "/" + a.name, a.element, a.occ, a.pos.x, a.pos.y, a.pos.z);
      double n_sym = st.find_spacegroup()->operations().order();
      gemmi::DensityCalculator<Xray, float> dc;
      add_fprime(dc.addends, atoms, E0);
      dc.d_min = dmin;
      dc.grid.setup_from(st);
      dc.set_refmac_compatible_blur(st.models[0]);
      dc.put_model_density_on_grid(st.models[0]);
      auto F = gemmi::transform_map_to_f_phi(dc.grid, /*half_l=*/true);
      if (!solvent) {
        absorption(atoms, n_sym, nE, E, sigma_abs);
        return fill_rows(st.cell, dmin, cell, rows,
                         [&](const gemmi::Miller& hkl) { return F.get_value_by_hkl(hkl, dc.blur); });
      }

      /* Flat bulk solvent, with the usual smoothing of its edge, B = 46 AA^2 */
      gemmi::Grid<float> mask;
      mask.setup_from(st, std::min(0.4, dmin / 3)); /* fine enough for the radii of the mask */
      gemmi::SolventMasker(gemmi::AtomicRadiiSet::Refmac).put_mask_on_grid(mask, st.models[0]);
      double sum = 0;
      for (float m : mask.data)
        sum += m;
      const double v_water = 29.9; /* AA^3 per molecule */
      double n_water = sum / mask.data.size() * st.cell.volume / v_water;
      atoms[8] += n_water / n_sym;
      atoms[1] += 2 * n_water / n_sym;
      absorption(atoms, n_sym, nE, E, sigma_abs);
      const float rho = 10 / v_water; /* electrons / AA^3 */
      auto M = gemmi::transform_map_to_f_phi(mask, /*half_l=*/true);
      return fill_rows(st.cell, dmin, cell, rows, [&](const gemmi::Miller& hkl) {
        float smooth = std::exp(-46 * st.cell.calculate_stol_sq(hkl));
        return F.get_value_by_hkl(hkl, dc.blur) + rho * smooth * M.get_value_by_hkl(hkl);
      });
    }
    if (solvent)
      throw std::runtime_error("solvent is only for PDB and mmCIF files");
    if (!sm.cell.is_crystal() || (!sm.spacegroup && sm.cell.images.empty()))
      throw std::runtime_error("no unit cell or space group");
    sm.change_occupancies_to_crystallographic();
    for (const gemmi::SmallStructure::Site& s : sm.sites)
      add_atom(atoms, s.label, s.element, s.occ, s.fract.x, s.fract.y, s.fract.z);
    absorption(atoms, sm.cell.images.size() + 1, nE, E, sigma_abs);
    gemmi::StructureFactorCalculator<Xray> calc(sm.cell);
    add_fprime(calc.addends, atoms, E0);
    return fill_rows(sm.cell, dmin, cell, rows,
                     [&](const gemmi::Miller& hkl) { return calc.calculate_sf_from_small_structure(sm, hkl); });
  } catch (std::exception& e) {
    fprintf(stderr, "mccode-gemmi-lib: %s: %s\n", file, e.what());
    return -1;
  }
}
