/*******************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright (C) 1997-2026, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Library: share/dispersion-roots-lib.c
*
* %Identification
* Written by: Henrik Jacobsen, refined by Daniel Lomholt Christensen.
* Based on the work by Kim Lefmann and subsequently Anders Komar Ravn.
* Date: December 2026
* Origin: ESS
*
* Root search for dispersion components; see dispersion-roots-lib.h.
*
*******************************************************************************/

#ifndef DISPERSION_ROOTS_LIB_H
#include "dispersion-roots-lib.h"
#endif

// Scattering vector Q = V2K (v_i - v u) [1/AA] at final speed v
#pragma acc routine seq
Coords
scattering_vector (const dispersion_root_search* search, double speed) {
  return coords_scale (coords_sub (search->velocity_in, coords_scale (search->direction_out, speed)), V2K);
}

// Sets search->Q to Q at final speed v, where the component is to evaluate omega^2 next
#pragma acc routine seq
static void
request_speed (dispersion_root_search* search, double speed) {
  search->Q = scattering_vector (search, speed);
}

// Energy mismatch g = omega^2 - dE^2 at final speed v, from omega^2 there
#pragma acc routine seq
static double
mismatch (const dispersion_root_search* search, double speed, double omega2) {
  double diff = search->speed_in * search->speed_in - speed * speed;
  return omega2 - VS2E * VS2E * diff * diff;
}

// Bound M on |g''| on the interval: V2K^2 bounds.curvature for omega^2, plus
// |d^2 dE^2 / dv^2| = VS2E^2 |12 v^2 - 4 v_i^2|, which is monotone in v >= 0 and so
// largest at one of the ends
#pragma acc routine seq
static double
curvature_bound (const dispersion_root_search* search, const dispersion_interval* interval) {
  double vi2 = search->speed_in * search->speed_in;
  double at_low = fabs (12 * interval->v_low * interval->v_low - 4 * vi2);
  double at_high = fabs (12 * interval->v_high * interval->v_high - 4 * vi2);
  return V2K * V2K * search->bounds.curvature + VS2E * VS2E * fmax (at_low, at_high);
}

// 1 if g has no root on an interval where g(a) = ga and g(c) = gc have the same sign:
// with t in [0,1] and K = M h^2/2, the lower bound g >= ga + (gc-ga) t - K t (1-t)
// stays positive (for negative ga, gc the same holds for -g)
#pragma acc routine seq
static int
root_excluded (double ga, double gc, double K) {
  if (ga < 0) {
    ga = -ga;
    gc = -gc;
  }
  // lower bound = ga - b t + K t^2, least at t = b/2K
  double b = K - (gc - ga);
  if (b <= 0 || b >= 2 * K)
    return fmin (ga, gc) > 0;
  return ga - b * b / (4 * K) > 0;
}

#pragma acc routine seq
static void
push_interval (dispersion_root_search* search, double v_low, double v_high, double g_low, double g_high) {
  dispersion_interval* interval = &search->stack[search->stack_size];
  interval->v_low = v_low;
  interval->v_high = v_high;
  interval->g_low = g_low;
  interval->g_high = g_high;
  search->stack_size += 1;
}

// Stops the simulation (on GPU: leaves the neutron without roots) when the search
// cannot be trusted, with found > limit as the evidence
#pragma acc routine seq
static void
fail_search (dispersion_root_search* search, const char* reason, double found, double limit) {
  printf ("dispersion-roots-lib: %s (%g > %g). Check the component's bounds (omega_max,\n"
          "curvature), and that omega^2 is twice differentiable in Q.\n",
          reason, found, limit);
  search->n_roots = 0;
  search->state = DISPERSION_FAILED;
#ifndef OPENACC
  exit (-1);
#endif
}

#pragma acc routine seq
void
search_start (dispersion_root_search* search, const dispersion_bounds* bounds, Coords velocity_in, Coords direction_out) {
  search->min_width = 1e-6;
  search->speed_accuracy = 1e-8;
  search->max_steps = 50;

  search->bounds = *bounds;
  search->velocity_in = velocity_in;
  search->direction_out = direction_out;
  search->speed_in = coords_len (velocity_in);

  search->n_roots = 0;
  search->roots_truncated = 0;
  search->state = DISPERSION_START;
}

// Root isolation, run as a state machine so that the component evaluates omega^2:
// each call advances the search until it needs omega^2 at search->Q (returns 1)
// or has isolated all roots (returns 0). The steps are
//   1. omega^2 at the low end of the speed window, at v_i and at the high end;
//   2. the energy loss [low, v_i] and energy gain [v_i, high] intervals go on a
//      stack, and each interval taken from it is discarded (no root), kept (one
//      root) or split at its midpoint, which needs omega^2 there;
//   3. when the stack is empty, search->n_roots intervals with one root each are
//      in search->root_intervals, in order of increasing speed.
// Evidence in steps 1 or 2 that a bound is too small stops the simulation.
#pragma acc routine seq
int
isolate_roots (dispersion_root_search* search) {
  const double vi2 = search->speed_in * search->speed_in;
  const double omega2_max = search->bounds.omega_max * search->bounds.omega_max;

  int received = search->state == DISPERSION_WINDOW_LOW || search->state == DISPERSION_WINDOW_IN
                        || search->state == DISPERSION_WINDOW_HIGH || search->state == DISPERSION_MIDPOINT;
  if (received && search->omega2 > omega2_max) {
    fail_search (search, "omega above omega_max", sqrt (search->omega2), search->bounds.omega_max);
    return 0;
  }

  // Each pass through the loop either returns or takes an interval from the stack
  // without a new omega^2, so a call needs at most about DISPERSION_STACK_SIZE passes
  const int max_passes = 1000;

  for (int pass = 0; pass < max_passes; pass++) {
    switch (search->state) {
    case DISPERSION_START:
      // Final speeds with |dE| = VS2E |v_i^2 - v^2| <= omega_max
      search->window_low = sqrt (fmax (0, vi2 - search->bounds.omega_max / VS2E));
      search->window_high = sqrt (vi2 + search->bounds.omega_max / VS2E);
      search->stack_size = 0;
      search->state = DISPERSION_WINDOW_LOW;
      request_speed (search, search->window_low);
      return 1;

    case DISPERSION_WINDOW_LOW:
      search->omega2_low = search->omega2;
      search->state = DISPERSION_WINDOW_IN;
      request_speed (search, search->speed_in);
      return 1;

    case DISPERSION_WINDOW_IN:
      search->omega2_in = search->omega2;
      search->state = DISPERSION_WINDOW_HIGH;
      request_speed (search, search->window_high);
      return 1;

    case DISPERSION_WINDOW_HIGH: {
      search->omega2_high = search->omega2;
      double g_low = mismatch (search, search->window_low, search->omega2_low);
      double g_in = mismatch (search, search->speed_in, search->omega2_in);
      double g_high = mismatch (search, search->window_high, search->omega2_high);
      // Energy gain below energy loss on the stack, so that energy loss is searched first
      push_interval (search, search->speed_in, search->window_high, g_in, g_high);
      push_interval (search, search->window_low, search->speed_in, g_low, g_in);
      search->state = DISPERSION_CLASSIFY;
      break;
    }

    case DISPERSION_CLASSIFY: {
      if (search->stack_size == 0) {
        // root_intervals holds the first DISPERSION_MAX_ROOTS roots; n_roots counted all
        if (search->n_roots > DISPERSION_MAX_ROOTS) {
          search->roots_truncated = 1;
          search->n_roots = DISPERSION_MAX_ROOTS;
        }
        search->state = DISPERSION_ISOLATED;
        return 0;
      }
      search->stack_size -= 1;
      dispersion_interval interval = search->stack[search->stack_size];
      double width = interval.v_high - interval.v_low;
      // Largest gap between g and its linear interpolant on the interval is K/4, K = M h^2/2
      double K = curvature_bound (search, &interval) * width * width / 2;
      double ga = interval.g_low, gc = interval.g_high;

      int same_sign = ga * gc > 0;
      if (same_sign && root_excluded (ga, gc, K))
        break;

      int monotone = fabs (gc - ga) > K;
      int too_narrow = width < search->min_width;
      int stack_full = search->stack_size + 2 > DISPERSION_STACK_SIZE;
      if (monotone || too_narrow || stack_full) {
        // At most one root; it is there if the sign changes or g(a) = 0
        int has_root = ga * gc < 0 || ga == 0;
        if (has_root) {
          if (search->n_roots < DISPERSION_MAX_ROOTS)
            search->root_intervals[search->n_roots] = interval;
          search->n_roots += 1;
        }
        break;
      }

      // g may turn on this interval, so it is split at the midpoint
      search->split_interval = interval;
      search->split_speed = 0.5 * (interval.v_low + interval.v_high);
      search->state = DISPERSION_MIDPOINT;
      request_speed (search, search->split_speed);
      return 1;
    }

    case DISPERSION_MIDPOINT: {
      dispersion_interval interval = search->split_interval;
      double width = interval.v_high - interval.v_low;
      double g_mid = mismatch (search, search->split_speed, search->omega2);
      // |g''| at some speed in the interval, from the second difference. Each g has a
      // rounding error up to about 100 eps (omega_max^2 + 2 omega_max E), with E the
      // largest neutron energy in the window (the error of dE^2 = (VS2E (v_i^2 - v^2))^2);
      // the second difference multiplies it by 16 / h^2
      double curvature_seen = fabs (interval.g_low - 2 * g_mid + interval.g_high) / (width * width / 4);
      double e_high = VS2E * search->window_high * search->window_high;
      double rounding = 1600 * DBL_EPSILON * (omega2_max + 2 * search->bounds.omega_max * e_high) / (width * width);
      double limit = curvature_bound (search, &interval) + rounding;
      if (curvature_seen > limit) {
        fail_search (search, "|g''| above its bound", curvature_seen, limit);
        return 0;
      }
      // Upper half below lower half on the stack, so that roots come in order of speed
      push_interval (search, search->split_speed, interval.v_high, g_mid, interval.g_high);
      push_interval (search, interval.v_low, search->split_speed, interval.g_low, g_mid);
      search->state = DISPERSION_CLASSIFY;
      break;
    }

    default:
      return 0;
    }
  }
  fail_search (search, "root isolation made no progress: passes in one call", max_passes, max_passes - 1);
  return 0;
}

#pragma acc routine seq
static int
set_root (dispersion_root_search* search, double speed) {
  search->root_speed = speed;
  search->state = DISPERSION_REFINED;
  return 0;
}

#pragma acc routine seq
static int
request_midpoint (dispersion_root_search* search) {
  search->mid = 0.5 * (search->bracket.v_low + search->bracket.v_high);
  search->state = DISPERSION_RIDDERS_MID;
  request_speed (search, search->mid);
  return 1;
}

// Refines root number root_index (0 <= root_index < search->n_roots) with Ridders'
// method, two omega^2 per step. Returns 1 while it needs omega^2 at search->Q, then 0
// with the root in search->root_speed. root_index is read on the first call only.
//
// Ridders' method: with g(a), g(m), g(c) at the ends and midpoint m, the function
// g(x) e^(k x) is a straight line through the three points for one k. Its zero,
//   x = m + (m - a) sign(g(a) - g(c)) g(m) / sqrt(g(m)^2 - g(a) g(c)),
// lies in [a,c] and is the next estimate. The interval then shrinks to the part
// between m, x, a and c in which g changes sign.
#pragma acc routine seq
int
refine_root (dispersion_root_search* search, int root_index) {
  dispersion_interval* bracket = &search->bracket;

  switch (search->state) {
  case DISPERSION_ISOLATED:
  case DISPERSION_REFINED:
    if (root_index < 0 || root_index >= search->n_roots) {
      printf ("dispersion-roots-lib: root_index %d outside 0..%d\n", root_index, search->n_roots - 1);
      return 0;
    }
    *bracket = search->root_intervals[root_index];
    search->n_steps = 0;
    if (bracket->g_low == 0)
      return set_root (search, bracket->v_low);
    return request_midpoint (search);

  case DISPERSION_RIDDERS_MID: {
    double g_mid = mismatch (search, search->mid, search->omega2);
    if (g_mid == 0)
      return set_root (search, search->mid);
    double scale = sqrt (g_mid * g_mid - bracket->g_low * bracket->g_high);
    double step = (search->mid - bracket->v_low) * g_mid / scale;
    if (bracket->g_low < bracket->g_high)
      step = -step;
    search->g_mid = g_mid;
    search->estimate = search->mid + step;
    search->state = DISPERSION_RIDDERS_ESTIMATE;
    request_speed (search, search->estimate);
    return 1;
  }

  case DISPERSION_RIDDERS_ESTIMATE: {
    double estimate = search->estimate, mid = search->mid;
    double g_estimate = mismatch (search, estimate, search->omega2);
    double g_mid = search->g_mid;

    if (g_mid * g_estimate < 0) {
      // Root between the mid and the estimate
      bracket->v_low = fmin (mid, estimate);
      bracket->v_high = fmax (mid, estimate);
      if (mid < estimate) {
        bracket->g_low = g_mid;
        bracket->g_high = g_estimate;
      } else {
        bracket->g_low = g_estimate;
        bracket->g_high = g_mid;
      }
    } else if (bracket->g_low * g_estimate < 0) {
      bracket->v_high = estimate;
      bracket->g_high = g_estimate;
    } else {
      bracket->v_low = estimate;
      bracket->g_low = g_estimate;
    }

    int converged = g_estimate == 0 || bracket->v_high - bracket->v_low < search->speed_accuracy;
    if (search->n_steps > 0 && fabs (estimate - search->last_estimate) < search->speed_accuracy)
      converged = 1;
    if (converged)
      return set_root (search, estimate);

    search->n_steps += 1;
    if (search->n_steps >= search->max_steps) {
      printf ("dispersion-roots-lib: root not converged after %d Ridders steps\n", search->max_steps);
      return set_root (search, estimate);
    }
    search->last_estimate = estimate;
    return request_midpoint (search);
  }

  default:
    return 0;
  }
}

/* ---- search through a table interpolated multilinearly (dr_walk) ---- */

/* The next v after x where h = c0 + c1 v crosses an integer, or a grid plane n + gmin + j gstep
   of the unit cell [n, n+1) it is in: the table is folded into one cell before it is read */
#pragma acc routine seq
static double
dr_walk_next (double c0, double c1, double gmin, double gstep, double x) {
  double best = DBL_MAX, h = c0 + c1 * x;
  if (c1 == 0)
    return best;
  /* the cell the line is moving through; on a cell edge, within rounding, the one ahead */
  double edge = floor (h + 0.5), cell = fabs (h - edge) < 1e-9 * fmax (1, fabs (h)) ? (c1 > 0 ? edge : edge - 1) : floor (h);
  for (int pass = 0; pass < 2; pass++) {
    double origin = pass ? 0 : cell + gmin, step = pass ? 1 : gstep, dir = c1 > 0 ? 1 : -1;
    double s = (h - origin) / step, j = c1 > 0 ? floor (s) + 1 : ceil (s) - 1;
    double xb = (origin + j * step - c0) / c1;
    if (xb <= x) /* rounding put the plane behind x */
      xb = (origin + (j + dir) * step - c0) / c1;
    best = fmin (best, xb);
  }
  return best;
}

/* Roots in [0, 1) of p0 + p1 t + p2 t^2 + p3 t^3, appended to W->v as x + t h */
#pragma acc routine seq
static void
dr_walk_cubic (dr_walk_state* W, const double* p, double x, double h) {
  double cut[4], r[2];
  int nc = 0, nr = 0;
  double A = 3 * p[3], B = 2 * p[2], C = p[1]; /* critical points: A t^2 + B t + C = 0 */
  cut[nc++] = 0;
  if (A != 0) {
    double D = B * B - 4 * A * C;
    if (D > 0) {
      double sq = sqrt (D), q = -0.5 * (B + (B >= 0 ? sq : -sq));
      r[nr++] = q / A;
      if (q != 0)
        r[nr++] = C / q;
    }
  } else if (B != 0)
    r[nr++] = -C / B;
  if (nr == 2 && r[0] > r[1]) {
    double tmp = r[0];
    r[0] = r[1];
    r[1] = tmp;
  }
  for (int j = 0; j < nr; j++)
    if (r[j] > 0 && r[j] < 1)
      cut[nc++] = r[j];
  cut[nc++] = 1;
  for (int j = 0; j + 1 < nc; j++) { /* the cubic is monotone between cuts */
    double a = cut[j], c = cut[j + 1];
    double fa = ((p[3] * a + p[2]) * a + p[1]) * a + p[0], fc = ((p[3] * c + p[2]) * c + p[1]) * c + p[0];
    if (fa != 0 && fa * fc >= 0)
      continue;
    if (fa != 0)
      for (int it = 0; it < 200 && (c - a) * h > DR_WALK_XACC; it++) {
        double m = 0.5 * (a + c), fm = ((p[3] * m + p[2]) * m + p[1]) * m + p[0];
        if ((fm < 0) == (fa < 0)) {
          a = m;
          fa = fm;
        } else
          c = m;
      }
    else
      c = a;
    if (W->n < DR_WALK_MAXROOTS)
      W->v[W->n] = x + 0.5 * (a + c) * h;
    else
      W->overflow = 1;
    W->n++;
  }
}

#pragma acc routine seq
void
dr_walk_start (dr_walk_state* W, double wmax, const double vin[3], const double u[3], const double R[3][3], const double gmin[3], const double gstep[3]) {
  W->vi = sqrt (vin[0] * vin[0] + vin[1] * vin[1] + vin[2] * vin[2]);
  for (int k = 0; k < 3; k++) {
    W->vin[k] = vin[k];
    W->u[k] = u[k];
    W->c0[k] = V2K * (R[k][0] * vin[0] + R[k][1] * vin[1] + R[k][2] * vin[2]);
    W->c1[k] = -V2K * (R[k][0] * u[0] + R[k][1] * u[1] + R[k][2] * u[2]);
    W->gmin[k] = gmin[k];
    W->gstep[k] = gstep[k];
  }
  W->lo = sqrt (fmax (0, W->vi * W->vi - wmax / VS2E));
  W->hi = sqrt (W->vi * W->vi + wmax / VS2E);
  W->x = W->lo;
  W->n = 0;
  W->overflow = 0;
  W->segments = 0;
  W->k = -1; /* no piece started */
}

/* Returns 1 while it needs W->w = omega(W->Q), then 0 with the W->n roots in W->v. */
#pragma acc routine seq
int
dr_walk (dr_walk_state* W) {
  /* the four sample points, interior Chebyshev nodes on [0, 1] */
  const double tn[4] = { 0.038060233744356624, 0.30865828381745508, 0.69134171618254492, 0.96193976625564337 }; /* (1 - cos ((2 i + 1) pi / 8)) / 2 */

  if (W->k >= 0) /* a sample of the current piece has arrived */
    W->f[W->k++] = W->w;

  for (;;) {
    if (W->k < 0) { /* start the next piece [x, b] */
      if (W->x >= W->hi) {
        if (W->n > DR_WALK_MAXROOTS)
          W->n = DR_WALK_MAXROOTS;
        return 0;
      }
      double b = W->x < W->vi ? W->vi : W->hi;
      for (int k = 0; k < 3; k++)
        b = fmin (b, dr_walk_next (W->c0[k], W->c1[k], W->gmin[k], W->gstep[k], W->x));
      if (b <= W->x) /* no progress possible in floating point */
        b = W->x < W->vi ? W->vi : W->hi;
      W->b = b;
      W->segments++;
      W->k = 0;
    }
    if (W->k < 4) { /* ask for omega at the next sample */
      double v = W->x + tn[W->k] * (W->b - W->x);
      for (int k = 0; k < 3; k++)
        W->Q[k] = V2K * (W->vin[k] - v * W->u[k]);
      return 1;
    }
    /* omega on the piece is the cubic through the four samples: Newton form, then monomials in t */
    double h = W->b - W->x, d[4], p[4];
    for (int j = 0; j < 4; j++)
      d[j] = W->f[j];
    for (int lev = 1; lev < 4; lev++)
      for (int j = 3; j >= lev; j--)
        d[j] = (d[j] - d[j - 1]) / (tn[j] - tn[j - lev]);
    p[0] = d[3];
    p[1] = p[2] = p[3] = 0;
    for (int j = 2; j >= 0; j--) { /* p <- p (t - tn[j]) + d[j] */
      p[3] = p[2];
      p[2] = p[1] - tn[j] * p[2];
      p[1] = p[0] - tn[j] * p[1];
      p[0] = d[j] - tn[j] * p[0];
    }
    /* minus |dE| = side VS2E (vi^2 - (x + t h)^2), side = +1 below vi (energy loss), -1 above */
    double side = W->x < W->vi ? 1 : -1, x = W->x, vi2 = W->vi * W->vi;
    p[0] -= side * VS2E * (vi2 - x * x);
    p[1] += side * VS2E * 2 * x * h;
    p[2] += side * VS2E * h * h;
    dr_walk_cubic (W, p, x, h);
    W->x = W->b;
    W->k = -1;
  }
}
