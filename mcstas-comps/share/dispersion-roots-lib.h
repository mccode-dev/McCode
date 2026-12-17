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
* as for acoustic phonons and antiferromagnetic magnons). A branch with a kink,
* such as one of several eigenvalues sorted by energy where they cross, or a
* dispersion interpolated linearly from a table, needs a different search.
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
* A dispersion interpolated multilinearly from a table on a regular grid has kinks at
* the cell faces, so it needs the other search, dr_walk. Give, for each grid axis k,
* the row R[k] with h_k = R[k] . Q the coordinate the table is indexed by, gmin[k] and
* gstep[k] its first grid point and spacing, and wmax the largest |omega| in the table.
* The line is cut where any h_k crosses a grid plane or an integer (where a table over
* one unit cell is folded) and at v_i; on each piece omega is a polynomial of degree at
* most 3 in v, fitted from four values, and its roots are found exactly:
*               dr_walk_state W;
*               dr_walk_start (&W, wmax, v_i_vector, unit_final_direction, R, gmin, gstep);
*               while (dr_walk (&W)) W.w = my_interpolated_omega (W.Q);   // W.n roots in W.v
*
*******************************************************************************/

#ifndef DISPERSION_ROOTS_LIB_H
#define DISPERSION_ROOTS_LIB_H "$Revision$"
#include <float.h>
#include <math.h>

// Sizes of the per-neutron arrays. The subdivision depth stays near
// log2(speed window / min_width) ~ 30, below the stack size.
enum { DISPERSION_MAX_ROOTS = 64, DISPERSION_STACK_SIZE = 64 };

// dr_walk: roots kept per neutron, and their accuracy [m/s]
#define DR_WALK_MAXROOTS 256
#define DR_WALK_XACC 1e-8

typedef struct {
  double omega_max; // [meV] largest omega to cover
  double curvature; // [meV^2 AA^2] bound on |d^2 omega^2 / ds^2| along any line in Q
} dispersion_bounds;

// A speed interval and the energy mismatch g at its two ends
typedef struct {
  double v_low, v_high; // [m/s]
  double g_low, g_high; // [meV^2]
} dispersion_interval;

// Where the search is; the WINDOW_, MIDPOINT and RIDDERS_ states wait for
// omega^2 at the speed they requested
enum dispersion_search_state {
  DISPERSION_START,
  DISPERSION_WINDOW_LOW,
  DISPERSION_WINDOW_IN,
  DISPERSION_WINDOW_HIGH,
  DISPERSION_CLASSIFY,
  DISPERSION_MIDPOINT,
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
  int n_roots;         // out: number of roots, after isolate_roots
  int roots_truncated; // out: 1 if more than DISPERSION_MAX_ROOTS roots were found and only those were kept
  double root_speed;   // out: the refined root [m/s], after refine_root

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

/* Search through a dispersion interpolated multilinearly from a table (see the end of the
   header comment); the roots are exact, so no polishing step follows. */
typedef struct {
  double Q[3]; /* out: where omega is needed [1/AA]                      */
  double w;    /* in:  omega at Q [meV], as the component interpolates it */
  int n;       /* out: number of roots kept, after dr_walk returns 0      */
  double v[DR_WALK_MAXROOTS]; /* out: the roots [m/s], ascending          */
  int overflow; /* out: 1 if there were more than DR_WALK_MAXROOTS roots  */
  long segments; /* out: number of pieces the line was cut into          */
  /* internal */
  double vi, vin[3], u[3], c0[3], c1[3], gmin[3], gstep[3], lo, hi, x, b, f[4];
  int k;
} dr_walk_state;

#pragma acc routine seq
void dr_walk_start (dr_walk_state* W, double wmax, const double vin[3], const double u[3], const double R[3][3], const double gmin[3], const double gstep[3]);
#pragma acc routine seq
int dr_walk (dr_walk_state* W);

#endif
