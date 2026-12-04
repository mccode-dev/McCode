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
* Written by: Henrik Jacobsen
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
* On the line Q(v) = V2K (v_i - v u_f) the search solves
*   g(v) = omega^2(Q(v)) - dE(v)^2 = 0,   dE(v) = VS2E (v_i^2 - v^2),
* for |dE| <= wmax. With M a bound on |g''| over an interval [a,c] of width h:
*   - if g(a) and g(c) have the same sign and the quadratic lower bound
*     |g| >= linear interpolant - M (x-a)(c-x)/2 stays away from 0, there is no root;
*   - if |g(c) - g(a)| > M h^2/2, g' keeps its sign and there is at most one root;
*   - otherwise the interval is halved.
* M = V2K^2 Hd + the exact curvature of dE^2, where Hd bounds the second
* derivative of omega^2 along any straight line in Q. A bound found too small
* during a search is raised for that neutron and the search repeated.
*
* The search never calls the dispersion itself: it asks for omega^2 at S.Q, so
* the same code runs on CPU and GPU and several components can use it at once.
*
* Usage:
*   SHARE       %include "dispersion-roots-lib"
*   DECLARE     dr_bounds bounds;
*   INITIALIZE  bounds.wmax and bounds.Hd from the model, or estimated:
*                 dr_scan_start (&scan, Qmax, 20000);
*                 while (dr_scan (&scan, &bounds)) scan.w2 = my_w2 (scan.Q);
*   TRACE       dr_search S;
*               dr_start (&S, &bounds, v_i_vector, unit_final_direction);
*               while (dr_isolate (&S)) S.w2 = my_w2 (S.Q);   // S.n roots
*               dr_select (&S, index);                       // pick one, 0 <= index < S.n
*               while (dr_polish (&S)) S.w2 = my_w2 (S.Q);    // v_f = S.v
*
*******************************************************************************/

#ifndef DISPERSION_ROOTS_LIB_H
#define DISPERSION_ROOTS_LIB_H "$Revision$"
#include <float.h>
#include <math.h>

#define DR_MAXROOTS 64 /* roots kept per neutron                                 */
#define DR_DEPTH 64    /* subdivision stack; depth <= log2(window / DR_HMIN) ~ 30 */
#define DR_HMIN 1e-6   /* [m/s] closer root pairs count as one tangency          */
#define DR_XACC 1e-8   /* [m/s] root accuracy                                    */

typedef struct {
  double wmax; /* [meV] largest omega to cover                                 */
  double Hd;   /* [meV^2 AA^2] bound on |d^2 omega^2 / ds^2| along a line in Q  */
} dr_bounds;

typedef struct {
  double a, c, ga, gc; /* interval and g at its ends */
} dr_bracket;

typedef struct {
  double Q[3]; /* out: where omega^2 is needed [1/AA]                          */
  double w2;   /* in:  omega^2 at Q [meV^2]                                     */
  int n;       /* out: number of roots, after dr_isolate                        */
  double v;    /* out: the selected root [m/s], after dr_polish                 */
  int overflow; /* out: 1 if there were more than DR_MAXROOTS roots             */
  /* internal */
  dr_bounds b;
  double vi, vin[3], u[3], lo, hi, w2w[3], mid, x, xold;
  int state, k, side, sp, last, it;
  dr_bracket cur, pol, st[DR_DEPTH], br[DR_MAXROOTS];
} dr_search;

typedef struct {
  double Q[3]; /* out: where omega^2 is needed [1/AA] */
  double w2;   /* in:  omega^2 at Q [meV^2]           */
  /* internal */
  double Qmax, Q0[3], u[3], w2max, d2max, w0, wp;
  unsigned long long s;
  int n, i, k;
} dr_scan_state;

#pragma acc routine seq
void dr_start (dr_search* S, const dr_bounds* b, const double vin[3], const double u[3]);
#pragma acc routine seq
int dr_isolate (dr_search* S);
#pragma acc routine seq
void dr_select (dr_search* S, int index);
#pragma acc routine seq
int dr_polish (dr_search* S);
void dr_scan_start (dr_scan_state* sc, double Qmax, int n);
int dr_scan (dr_scan_state* sc, dr_bounds* b);

#endif
