/*******************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright (C) 1997-2026, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Library: share/dispersion-roots-lib.h
*
* %Identification
* Written by: Henrik Jacobsen, refined by Daniel Lomholt Christensen.
* Based on the work by Kim Lefmann and subsequently Anders Komar Ravn.
* Date: December 2026
* Origin: ESS
*
* Final speeds v_f of a neutron scattered by one dispersion branch: every root
* of omega(Q) = E_i - E_f along a chosen final direction, with Q = k_i - k_f.
* There is no step count to choose, and two roots close together are both found.
*
* The component supplies omega^2(Q) [meV^2, Q in 1/AA], which must be bounded
* and twice differentiable in Q (omega^2 is smooth also where omega has a cone,
* as for acoustic phonons and antiferromagnetic magnons). Two other kinds of
* dispersion are described at the end: one of several eigenvalues sorted by energy,
* which has kinks where they cross, and a dispersion interpolated from a table.
*
* Along the final direction u, Q(v) = V2K (v_i - v u) and the search solves the
* energy mismatch
*   g(v) = omega^2(Q(v)) - dE(v)^2 = 0,   dE(v) = VS2E (v_i^2 - v^2),
* in the speed window where |dE| <= omega_max. With M a bound on |g''| over a
* speed interval [a,c] of width h:
*   - if g(a) and g(c) have the same sign and the quadratic lower bound
*     |g| >= linear interpolant - M (x-a)(c-x)/2 stays away from 0, there is no root;
*   - if |g(c) - g(a)| > M h^2/2, g' keeps its sign and there is at most one root;
*   - otherwise the interval is halved.
* M = V2K^2 bounds.curvature + the exact curvature of dE^2, where
* bounds.curvature bounds the second derivative of omega^2 along any
* straight line in Q. A bound found too small during a search stops the
* simulation with an error (on GPU the neutron gets no root): the component's
* bounds are then wrong, or omega^2 is not twice differentiable and needs a
* different search. The root that is used is then refined
* with Ridders' method.
*
* The search never calls the dispersion itself: it asks for omega^2 at
* search.Q, so the same code runs on CPU and GPU and several components can use
* it at once. The component sets the bounds in INITIALIZE, from its model.
*
* Usage:
*   SHARE       %include "dispersion-roots-lib"
*   DECLARE     dispersion_bounds bounds;
*   INITIALIZE  bounds.omega_max = ...; bounds.curvature = ...;
*   TRACE       dispersion_root_search search;
*               search_start (&search, &bounds, velocity_in, direction_out);
*               while (isolate_roots (&search))
*                 search.omega2 = my_omega2 (search.Q);
*               // search.n_roots roots isolated; pick one, 0 <= root_index < search.n_roots
*               while (refine_root (&search, root_index))
*                 search.omega2 = my_omega2 (search.Q);
*               // final speed in search.root_speed; scattering_vector (&search, v) gives Q at any v
*
* If omega^2 is eigenvalue number m, sorted by size, of a Hermitian matrix D(Q), it has a
* kink where it meets another eigenvalue, but x^H D x is smooth for every fixed vector x.
* Let S be the space of the eigenvectors m and above at one end of an interval. The
* smallest eigenvalue of D restricted to S equals omega^2 at that end, and nowhere on the
* interval is it above omega^2 (min-max theorem). So the test above proves that omega^2
* stays above dE^2 if g at the other end is taken from the restricted D. For omega^2
* below dE^2 the same holds with the eigenvectors m and below and the largest eigenvalue.
* bounds.curvature then bounds the norm of the second derivative of D along any line in Q.
* The search can not detect that it is too small, which loses roots.
* An interval with a sign change is split close to its root until it is narrower than
* min_width.
*
* Usage, as above but with
*               search_start (&search, &bounds, velocity_in, direction_out);
*               search.sorted_eigenvalue = 1;
*               while (isolate_roots (&search))
*                 if (search.restricted == 0)
*                   search.omega2 = eigenvalue m of D(search.Q); keep the eigenvectors
*                 else
*                   search.omega2 = the smallest eigenvalue of D(search.Q) restricted to the
*                     kept eigenvectors m and above if search.restricted == 1, or the
*                     largest one for m and below if search.restricted == -1
*
* A dispersion interpolated trilinearly from a table on a regular grid over one unit
* cell has kinks at the cell faces, so it needs the other search, dispersion_table_roots.
* Along the line Q(v) through one grid cell omega is a cubic in v, whose roots are found
* exactly. Most cells hold no root and are never visited: a bounding hierarchy over the
* table keeps the smallest and largest omega of every grid cell (level 0) and of blocks of
* 2x2x2, 4x4x4, ... cells (levels 1, 2, ...), up to one block over the whole table. While
* the line crosses a block in which |E_i - E_f| stays outside the block's range of omega,
* there is no root, and the search steps past the block at once; otherwise it looks at the
* smaller blocks inside.
*
* Usage:
*   DECLARE     dispersion_table table;
*   INITIALIZE  dispersion_table_init (&table, energies, stride, n_points, n_cells, axes);
*   TRACE       double roots[DISPERSION_TABLE_MAX_ROOTS];
*               int n_roots = dispersion_table_roots (&table, velocity_in, direction_out, roots);
*
* Dispersion_relation and Dispersion_relation_process read such tables, and the cross
* sections, from files in the format described in Dispersion_relation.
*
* Usage:
*   DECLARE     dispersion_modes modes;
*   INITIALIZE  dispersion_lattice (vectors, a, b, c, aa, bb, cc, NAME_CURRENT_COMP);
*               dispersion_modes_load (&modes, folder_path, vectors, T, NAME_CURRENT_COMP);
*   TRACE       int n_roots = dispersion_table_roots (&modes.tables[mode], velocity_in, direction_out, roots);
*               dispersion_cross_section (&modes, mode, velocity_in, direction_out, roots[i]);
*
*******************************************************************************/

#ifndef DISPERSION_ROOTS_LIB_H
#define DISPERSION_ROOTS_LIB_H "$Revision$"
%include "read_table-lib"
%include "interpolation-lib"
#include <float.h>
#include <math.h>
#include <stdlib.h>

// Sizes of the per-neutron arrays. The subdivision depth stays near
// log2(speed window / min_width) ~ 30, below the stack size.
enum { DISPERSION_MAX_ROOTS = 64, DISPERSION_STACK_SIZE = 64 };

// Largest number of roots of a table search, and of levels in its hierarchy
enum { DISPERSION_TABLE_MAX_ROOTS = 256, DISPERSION_TABLE_MAX_LEVELS = 32 };

typedef struct {
  double omega_max; // [meV] largest omega to cover
  double curvature; // [meV^2 AA^2] bound on |d^2 omega^2 / ds^2| along any line in Q
} dispersion_bounds;

// A speed interval and the energy mismatch g at its two ends
typedef struct {
  double v_low, v_high; // [m/s]
  double g_low, g_high; // [meV^2]
} dispersion_interval;

// Where the search is; the WINDOW_, MIDPOINT, EIGENVECTORS, RESTRICTED and
// RIDDERS_ states wait for omega^2 at the speed they requested
enum dispersion_search_state {
  DISPERSION_START,
  DISPERSION_WINDOW_LOW,
  DISPERSION_WINDOW_IN,
  DISPERSION_WINDOW_HIGH,
  DISPERSION_CLASSIFY,
  DISPERSION_MIDPOINT,
  DISPERSION_EIGENVECTORS,
  DISPERSION_RESTRICTED,
  DISPERSION_ISOLATED,
  DISPERSION_RIDDERS_MID,
  DISPERSION_RIDDERS_ESTIMATE,
  DISPERSION_REFINED,
  DISPERSION_FAILED
};

typedef struct {
  // Exchanged with the component
  Coords Q;            // out: where omega^2 is needed [1/AA]
  double omega2;       // in:  omega^2 at Q [meV^2]
  int restricted;      // out: 0 for omega^2 itself, 1 or -1 for the restricted eigenvalue, see above
  int n_roots;         // out: number of roots, after isolate_roots
  int roots_truncated; // out: 1 if more than DISPERSION_MAX_ROOTS roots were found and only those were kept
  double root_speed;   // out: the refined root [m/s], after refine_root

  int sorted_eigenvalue; // in: 1 if omega^2 is one of several eigenvalues sorted by size; search_start sets 0

  // Tolerances, set by search_start
  double min_width;      // [m/s] narrower intervals are not split; a closer root pair counts as no root
  double speed_accuracy; // [m/s] accuracy of the refined root
  int max_steps;         // Ridders iterations before the refinement gives up

  // Neutron and bounds for this search
  dispersion_bounds bounds; // copy of the component's bounds
  Coords velocity_in;       // [m/s]
  Coords direction_out;     // unit vector
  double speed_in;          // [m/s]

  // Root isolation
  enum dispersion_search_state state;
  double window_low, window_high;                           // [m/s] speeds where |dE| <= omega_max
  double omega2_low, omega2_in, omega2_high;                // omega^2 at window_low, speed_in and window_high
  int stack_size;                                           // intervals left to classify
  dispersion_interval stack[DISPERSION_STACK_SIZE];
  dispersion_interval split_interval;                       // interval waiting for omega^2 at its midpoint
  double split_speed;                                       // [m/s] midpoint of split_interval
  double eigenvector_speed;                                 // [m/s] where omega^2, and so the eigenvectors, were last evaluated
  int n_splits;                                             // intervals split so far
  dispersion_interval root_intervals[DISPERSION_MAX_ROOTS]; // one root in each

  // Root refinement (Ridders' method)
  dispersion_interval bracket;    // shrinking interval around the root
  double mid, g_mid;              // [m/s], [meV^2] midpoint of bracket
  double estimate, last_estimate; // [m/s]
  int n_steps;
} dispersion_root_search;

#pragma acc routine seq
void search_start (dispersion_root_search* search, const dispersion_bounds* bounds, Coords velocity_in, Coords direction_out);
#pragma acc routine seq
int isolate_roots (dispersion_root_search* search);
#pragma acc routine seq
int refine_root (dispersion_root_search* search, int root_index);
#pragma acc routine seq
Coords scattering_vector (const dispersion_root_search* search, double speed);

// Smallest and largest omega [meV] in a block of grid cells
typedef struct {
  double low, high;
} dispersion_range;

// A dispersion tabulated over one unit cell, and its bounding hierarchy
typedef struct {
  const double* energies;                         // [meV] the component's table, not copied
  int stride;                                     // distance in energies between neighbouring points on axis 2
  int n_points[3];                                // table points per axis
  int n_cells[3];                                 // grid cells per axis
  double axes[3][3];                              // [AA] reduced coordinate k of Q is axes[k] . Q
  int n_levels;                                   // the block at level n_levels - 1 covers the table
  dispersion_range* ranges;                       // the blocks of all levels, level 0 first
  int first_block[DISPERSION_TABLE_MAX_LEVELS];   // where each level starts in ranges
} dispersion_table;

// Builds the hierarchy. energies[((i n_points[1] + j) n_points[2] + k) stride] is omega at
// the reduced coordinates (i / n_cells[0], j / n_cells[1], k / n_cells[2]). Per axis,
// n_cells = n_points - 1 if the last point lies on the far edge of the unit cell, and
// n_cells = n_points if it lies one step before it (the last cell then wraps to the first point).
void dispersion_table_init (dispersion_table* table, const double* energies, int stride, const int n_points[3], const int n_cells[3],
                            const double axes[3][3]);
// Finds every final speed v along the unit vector direction_out with omega(Q) = |E_i - E_f|.
// Returns their number, with the speeds [m/s] in roots, ascending.
#pragma acc routine seq
int dispersion_table_roots (const dispersion_table* table, const double velocity_in[3], const double direction_out[3], double roots[DISPERSION_TABLE_MAX_ROOTS]);

typedef struct {
  int n_modes;
  dispersion_table* tables;     // energies [meV] of each mode
  const double** cross_section; // [barn/sr per unit cell] of each mode, on the grid of its table
  double kT;                    // [meV]
} dispersion_modes;

// If all lattice vectors a, b, c [AA] are zero, sets them from their lengths [AA] and angles
// [deg], with a along x, b in the x-y plane and c completing a right handed set.
// Returns the volume of the unit cell [AA^3]; exits if there is none.
double dispersion_lattice (double vectors[3][3], double a, double b, double c, double alpha, double beta, double gamma, const char* component_name);

// Reads one mode from each file in the folder
void dispersion_modes_load (dispersion_modes* modes, const char* folder_path, double vectors[3][3], double T, const char* component_name);

// Trilinear interpolation of values, given on the grid of table, at the scattering vector
// for final velocity speed * direction
#pragma acc routine seq
double dispersion_interpolate (const dispersion_table* table, const double* values, const double velocity_in[3], const double direction[3], double speed);

// Cross section [barn/sr per unit cell] of a mode integrated over the final energy around
// final_speed, one of its roots: k_f/k_i * I * Bose factor * Jacobian of the delta function
#pragma acc routine seq
double dispersion_cross_section (const dispersion_modes* modes, int mode, const double velocity_in[3], const double direction[3], double final_speed);

#endif
