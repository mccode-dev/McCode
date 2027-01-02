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

#ifndef _MSC_EXTENSIONS
#include <dirent.h> // With MSVC the McCode runtime includes its own windirent.h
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
  search->restricted = 0;
  search->eigenvector_speed = speed;
}

// Asks for the eigenvalue restricted to the eigenvectors at one end of split_interval, at its other end
#pragma acc routine seq
static void
request_restricted (dispersion_root_search* search) {
  const dispersion_interval* interval = &search->split_interval;
  double speed = interval->v_low;
  if (search->eigenvector_speed == interval->v_low)
    speed = interval->v_high;
  search->Q = scattering_vector (search, speed);
  search->restricted = -1;
  if (interval->g_low > 0)
    search->restricted = 1;
  search->state = DISPERSION_RESTRICTED;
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

// Asks for omega^2 where split_interval is to be split: at its midpoint, or, if a sorted
// eigenvalue changes sign on it, near the root estimated from a straight line, so that the root
// ends up in a narrow interval. The split is a little past the estimate as seen from the nearer end
// of the interval. Every third split is at the midpoint, so that the width always shrinks.
#pragma acc routine seq
static void
request_split (dispersion_root_search* search) {
  const dispersion_interval* interval = &search->split_interval;
  double width = interval->v_high - interval->v_low;
  search->split_speed = 0.5 * (interval->v_low + interval->v_high);
  search->n_splits += 1;
  if (search->sorted_eigenvalue && interval->g_low * interval->g_high < 0 && search->n_splits % 3 != 0) {
    double from_low = width * interval->g_low / (interval->g_low - interval->g_high);
    double from_high = width - from_low;
    double smallest_step = 0.45 * search->min_width;
    if (from_low < 0.25 * width)
      search->split_speed = interval->v_low + fmax (1.5 * from_low, smallest_step);
    else if (from_high < 0.25 * width)
      search->split_speed = interval->v_high - fmax (1.5 * from_high, smallest_step);
    else
      search->split_speed = interval->v_low + from_low;
  }
  search->state = DISPERSION_MIDPOINT;
  request_speed (search, search->split_speed);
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

  search->sorted_eigenvalue = 0;
  search->n_splits = 0;
  search->n_roots = 0;
  search->roots_truncated = 0;
  search->root_speed = 0;
  search->state = DISPERSION_START;
}

// Root isolation, run as a state machine so that the component evaluates omega^2:
// each call advances the search until it needs omega^2 at search->Q (returns 1)
// or has isolated all roots (returns 0). The steps are
//   1. omega^2 at the low end of the speed window, at v_i and at the high end;
//   2. the energy loss [low, v_i] and energy gain [v_i, high] intervals go on a
//      stack, and each interval taken from it is discarded (no root), kept (one
//      root) or split in two, which needs omega^2 at the split;
//   3. when the stack is empty, search->n_roots intervals with one root each are
//      in search->root_intervals, in order of increasing speed.
// Evidence in steps 1 or 2 that a bound is too small stops the simulation. For a sorted
// eigenvalue only omega_max is checked, as the curvature seen is unbounded at a kink.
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
      if (same_sign && root_excluded (ga, gc, K)) {
        if (!search->sorted_eigenvalue)
          break;
        // This holds only if there is no kink on the interval: test the restricted eigenvalue
        search->split_interval = interval;
        if (search->eigenvector_speed == interval.v_low || search->eigenvector_speed == interval.v_high) {
          request_restricted (search);
        } else {
          search->state = DISPERSION_EIGENVECTORS;
          request_speed (search, interval.v_low);
        }
        return 1;
      }

      int monotone = !search->sorted_eigenvalue && fabs (gc - ga) > K;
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

      // g may turn on this interval, so it is split
      search->split_interval = interval;
      request_split (search);
      return 1;
    }

    case DISPERSION_EIGENVECTORS:
      request_restricted (search);
      return 1;

    case DISPERSION_RESTRICTED: {
      dispersion_interval interval = search->split_interval;
      double width = interval.v_high - interval.v_low;
      double K = curvature_bound (search, &interval) * width * width / 2;
      if (search->eigenvector_speed == interval.v_low)
        interval.g_high = mismatch (search, interval.v_high, search->omega2);
      else
        interval.g_low = mismatch (search, interval.v_low, search->omega2);
      int same_sign = interval.g_low * interval.g_high > 0;
      int stack_full = search->stack_size + 2 > DISPERSION_STACK_SIZE;
      if ((same_sign && root_excluded (interval.g_low, interval.g_high, K)) || width < search->min_width || stack_full) {
        search->state = DISPERSION_CLASSIFY;
        break;
      }
      request_split (search);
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
      if (curvature_seen > limit && !search->sorted_eigenvalue) {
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

// ---- Search through a table ----

// Number of blocks along an axis at a level
#pragma acc routine seq
static int
blocks_on_axis (const dispersion_table* table, int level, int axis) {
  return ((table->n_cells[axis] - 1) >> level) + 1;
}

// Range of omega in the block that holds a grid cell
#pragma acc routine seq
static dispersion_range*
block_range (const dispersion_table* table, int level, int i, int j, int k) {
  int block = ((i >> level) * blocks_on_axis (table, level, 1) + (j >> level)) * blocks_on_axis (table, level, 2) + (k >> level);
  return &table->ranges[table->first_block[level] + block];
}

// omega at the 8 corners of a grid cell; bit k of the corner number is the side on axis k
#pragma acc routine seq
static void
cell_corners (const dispersion_table* table, int i, int j, int k, double corners[8]) {
  const int* n = table->n_points;
  for (int corner = 0; corner < 8; corner++) {
    long i_point = (i + (corner & 1)) % n[0];
    long j_point = (j + ((corner >> 1) & 1)) % n[1];
    long k_point = (k + ((corner >> 2) & 1)) % n[2];
    corners[corner] = table->energies[((i_point * n[1] + j_point) * n[2] + k_point) * table->stride];
  }
}

void
dispersion_table_init (dispersion_table* table, const double* energies, int stride, const int n_points[3], const int n_cells[3], const double axes[3][3]) {
  table->energies = energies;
  table->stride = stride;
  for (int axis = 0; axis < 3; axis++) {
    if (n_cells[axis] < 1 || n_points[axis] < n_cells[axis] || n_points[axis] > n_cells[axis] + 1) {
      fprintf (stderr, "dispersion-roots-lib: %d points do not make %d cells on axis %d of the table\n", n_points[axis], n_cells[axis], axis);
      exit (-1);
    }
    table->n_points[axis] = n_points[axis];
    table->n_cells[axis] = n_cells[axis];
    for (int i = 0; i < 3; i++)
      table->axes[axis][i] = axes[axis][i];
  }

  // Levels, until one block covers the table
  long n_blocks = 0, blocks_in_level;
  table->n_levels = 0;
  do {
    int level = table->n_levels;
    blocks_in_level = (long)blocks_on_axis (table, level, 0) * blocks_on_axis (table, level, 1) * blocks_on_axis (table, level, 2);
    table->first_block[level] = n_blocks;
    n_blocks += blocks_in_level;
    table->n_levels += 1;
  } while (blocks_in_level > 1);

  table->ranges = (dispersion_range*)malloc (n_blocks * sizeof (dispersion_range));
  if (!table->ranges) {
    fprintf (stderr, "dispersion-roots-lib: out of memory for the hierarchy of a table\n");
    exit (-1);
  }
  for (long block = 0; block < n_blocks; block++) {
    table->ranges[block].low = DBL_MAX;
    table->ranges[block].high = -DBL_MAX;
  }

  // Interpolated values lie between the corner values, so these give the range of a cell
  for (int i = 0; i < n_cells[0]; i++)
    for (int j = 0; j < n_cells[1]; j++)
      for (int k = 0; k < n_cells[2]; k++) {
        double corners[8];
        cell_corners (table, i, j, k, corners);
        for (int level = 0; level < table->n_levels; level++) {
          dispersion_range* range = block_range (table, level, i, j, k);
          for (int corner = 0; corner < 8; corner++) {
            range->low = fmin (range->low, corners[corner]);
            range->high = fmax (range->high, corners[corner]);
          }
        }
      }
}

#pragma acc routine seq
static double
cubic (const double p[4], double t) {
  return ((p[3] * t + p[2]) * t + p[1]) * t + p[0];
}

// Appends v_low + t width to roots for each root t in [0, 1) of the cubic p. Returns the new number of roots.
#pragma acc routine seq
static int
add_cubic_roots (const double p[4], double v_low, double width, double roots[DISPERSION_TABLE_MAX_ROOTS], int n_roots) {
  const double speed_accuracy = 1e-8; // [m/s]

  // Between 0, the turning points A t^2 + B t + C = 0 in (0, 1), and 1 the cubic is monotone
  double cuts[4] = { 0 };
  int n_cuts = 1;
  double A = 3 * p[3], B = 2 * p[2], C = p[1];
  double discriminant = B * B - 4 * A * C;
  if (discriminant > 0) {
    double root_term = sqrt (discriminant);
    if (B < 0)
      root_term = -root_term;
    double q = -0.5 * (B + root_term);
    double turn_1 = 0, turn_2 = 0;
    if (A != 0)
      turn_1 = q / A;
    if (q != 0)
      turn_2 = C / q;
    double first = fmin (turn_1, turn_2), last = fmax (turn_1, turn_2);
    if (first > 0 && first < 1)
      cuts[n_cuts++] = first;
    if (last > 0 && last < 1)
      cuts[n_cuts++] = last;
  }
  cuts[n_cuts++] = 1;

  for (int i_cut = 0; i_cut + 1 < n_cuts; i_cut++) {
    double low = cuts[i_cut], high = cuts[i_cut + 1];
    double g_low = cubic (p, low), g_high = cubic (p, high);
    if (g_low == 0)
      high = low;
    else if (g_low * g_high >= 0)
      continue;
    const int max_halvings = 200;
    for (int i = 0; i < max_halvings && (high - low) * width > speed_accuracy; i++) {
      double mid = 0.5 * (low + high);
      if ((cubic (p, mid) < 0) == (g_low < 0))
        low = mid;
      else
        high = mid;
    }
    if (n_roots >= DISPERSION_TABLE_MAX_ROOTS) {
      printf ("dispersion-roots-lib: more than %d final speeds along one direction\n", DISPERSION_TABLE_MAX_ROOTS);
#ifndef OPENACC
      exit (-1);
#endif
      return n_roots;
    }
    roots[n_roots] = v_low + 0.5 * (low + high) * width;
    n_roots += 1;
  }
  return n_roots;
}

// The line is followed from the lowest to the highest speed with |dE| <= omega_max, in grid
// units: position[k] = start[k] + slope[k] v is n_cells[k] times reduced coordinate k. The
// grid cell the line is in is kept as integers, with origin[k] the position of the unit cell
// it belongs to, so that rounding can not make the line skip a cell or get stuck.
#pragma acc routine seq
int
dispersion_table_roots (const dispersion_table* table, const double velocity_in[3], const double direction_out[3], double roots[DISPERSION_TABLE_MAX_ROOTS]) {
  const int* n_cells = table->n_cells;
  const int top_level = table->n_levels - 1;
  // The margin keeps roots at the largest omega, as in a flat band, off the ends of the search
  const double omega_max = 1.0001 * fmax (0, block_range (table, top_level, 0, 0, 0)->high);
  const double vi2 = velocity_in[0] * velocity_in[0] + velocity_in[1] * velocity_in[1] + velocity_in[2] * velocity_in[2];
  const double speed_in = sqrt (vi2);
  const double v_end = sqrt (vi2 + omega_max / VS2E);
  double v = sqrt (fmax (0, vi2 - omega_max / VS2E));

  double start[3], slope[3], origin[3];
  int cell[3];
  for (int axis = 0; axis < 3; axis++) {
    const double* a = table->axes[axis];
    start[axis] = n_cells[axis] * V2K * (a[0] * velocity_in[0] + a[1] * velocity_in[1] + a[2] * velocity_in[2]);
    slope[axis] = -n_cells[axis] * V2K * (a[0] * direction_out[0] + a[1] * direction_out[1] + a[2] * direction_out[2]);
    double position = start[axis] + slope[axis] * v;
    origin[axis] = floor (position / n_cells[axis]) * n_cells[axis];
    cell[axis] = (int)fmin (fmax (floor (position - origin[axis]), 0), n_cells[axis] - 1);
  }

  int n_roots = 0;
  int level = top_level;
  while (v < v_end) {
    // The line leaves the block at v_exit through a face on exit_axis; -1 if it first
    // comes to v_i, where |dE| has a kink, or to v_end
    int first[3], last[3]; // grid cells in the block
    int exit_axis = -1;
    double v_exit = v_end;
    if (v < speed_in)
      v_exit = speed_in;
    for (int axis = 0; axis < 3; axis++) {
      first[axis] = (cell[axis] >> level) << level;
      last[axis] = first[axis] + (1 << level) - 1;
      if (last[axis] > n_cells[axis] - 1)
        last[axis] = n_cells[axis] - 1;
      if (slope[axis] == 0)
        continue;
      double face = origin[axis] + first[axis];
      if (slope[axis] > 0)
        face = origin[axis] + last[axis] + 1;
      double v_face = (face - start[axis]) / slope[axis];
      if (v_face < v_exit) {
        v_exit = v_face;
        exit_axis = axis;
      }
    }
    v_exit = fmax (v_exit, v);

    // |dE| is monotone in v on either side of v_i
    const dispersion_range* range = block_range (table, level, cell[0], cell[1], cell[2]);
    double transfer_in = VS2E * fabs (vi2 - v * v);
    double transfer_out = VS2E * fabs (vi2 - v_exit * v_exit);
    int root_possible = fmax (transfer_in, transfer_out) >= range->low && fmin (transfer_in, transfer_out) <= range->high;
    if (root_possible && level > 0) {
      level -= 1;
      continue;
    }

    double width = v_exit - v;
    if (root_possible && width > 0) {
      // omega = p[0] + p[1] t + p[2] t^2 + p[3] t^3 at v + t width, by linear
      // interpolation between the corners along one axis after the other
      double corners[8], p[8][4] = { { 0 } };
      cell_corners (table, cell[0], cell[1], cell[2], corners);
      for (int corner = 0; corner < 8; corner++)
        p[corner][0] = corners[corner];
      for (int axis = 0; axis < 3; axis++) {
        double fraction = start[axis] + slope[axis] * v - origin[axis] - cell[axis];
        double fraction_slope = slope[axis] * width;
        for (int pair = 0; pair < 4 >> axis; pair++) {
          const double *lower = p[2 * pair], *upper = p[2 * pair + 1];
          for (int power = 3; power > 0; power--)
            p[pair][power] = lower[power] + fraction * (upper[power] - lower[power]) + fraction_slope * (upper[power - 1] - lower[power - 1]);
          p[pair][0] = lower[0] + fraction * (upper[0] - lower[0]);
        }
      }
      // Minus |dE| = side VS2E (v_i^2 - (v + t width)^2)
      double side = -1;
      if (v < speed_in)
        side = 1;
      p[0][0] -= side * VS2E * (vi2 - v * v);
      p[0][1] += side * VS2E * 2 * v * width;
      p[0][2] += side * VS2E * width * width;
      n_roots = add_cubic_roots (p[0], v, width, roots, n_roots);
    }

    // To the grid cell the line is in at v_exit
    for (int axis = 0; axis < 3; axis++) {
      if (axis != exit_axis) {
        double position = floor (start[axis] + slope[axis] * v_exit - origin[axis]);
        cell[axis] = (int)fmin (fmax (position, first[axis]), last[axis]);
      } else if (slope[axis] > 0) {
        cell[axis] = last[axis] + 1;
        if (cell[axis] == n_cells[axis]) {
          cell[axis] = 0;
          origin[axis] += n_cells[axis];
        }
      } else {
        cell[axis] = first[axis] - 1;
        if (cell[axis] < 0) {
          cell[axis] = n_cells[axis] - 1;
          origin[axis] -= n_cells[axis];
        }
      }
    }
    v = v_exit;
    if (level < top_level)
      level += 1;
  }
  return n_roots;
}

// ---- Tables and cross sections from files ----

double
dispersion_lattice (double vectors[3][3], double a, double b, double c, double alpha, double beta, double gamma, const char* component_name) {
  int vectors_given = 0;
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 3; j++)
      vectors_given = vectors_given || vectors[i][j] != 0;
  if (!vectors_given) {
    double cos_alpha = cos (alpha * DEG2RAD), cos_beta = cos (beta * DEG2RAD);
    double cos_gamma = cos (gamma * DEG2RAD), sin_gamma = sin (gamma * DEG2RAD);
    vectors[0][0] = a;
    vectors[1][0] = b * cos_gamma;
    vectors[1][1] = b * sin_gamma;
    vectors[2][0] = c * cos_beta;
    vectors[2][1] = c * (cos_alpha - cos_beta * cos_gamma) / sin_gamma;
    vectors[2][2] = sqrt (c * c - vectors[2][0] * vectors[2][0] - vectors[2][1] * vectors[2][1]);
  }
  double volume = fabs (vectors[0][0] * (vectors[1][1] * vectors[2][2] - vectors[1][2] * vectors[2][1])
                        - vectors[0][1] * (vectors[1][0] * vectors[2][2] - vectors[1][2] * vectors[2][0])
                        + vectors[0][2] * (vectors[1][0] * vectors[2][1] - vectors[1][1] * vectors[2][0]));
  double box_volume = 1; // |a| |b| |c|
  for (int i = 0; i < 3; i++)
    box_volume *= sqrt (vectors[i][0] * vectors[i][0] + vectors[i][1] * vectors[i][1] + vectors[i][2] * vectors[i][2]);
  // Written so that NaN, from angles that form no cell, also fails
  if (!(volume > 1e-6 * box_volume)) {
    fprintf (stderr, "%s: The lattice parameters do not form a unit cell. Give a, b, c > 0 with aa, bb, cc, or the vectors ax ... cz.\n", component_name);
    exit (-1);
  }
  return volume;
}

void
dispersion_modes_load (dispersion_modes* modes, const char* folder_path, double vectors[3][3], double T, const char* component_name) {
  double axes[3][3]; // (h, k, l) = axes . Q
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 3; j++)
      axes[i][j] = vectors[i][j] / (2 * PI);

  modes->n_modes = 0;
  modes->tables = NULL;
  modes->cross_section = NULL;
  modes->kT = T / 11.605; // Kelvin to meV
  DIR* folder = opendir (folder_path);
  if (!folder) {
    fprintf (stderr, "%s: Could not open the folder '%s'.\n", component_name, folder_path);
    exit (-1);
  }
  struct dirent* entry;
  while ((entry = readdir (folder)) != NULL) {
    if (entry->d_name[0] == '.')
      continue;
    char full_path[4096];
    snprintf (full_path, sizeof (full_path), "%s/%s", folder_path, entry->d_name);
    struct interpolator_struct* grid = interpolator_load (full_path, 3, 2, "regular");
    if (!grid || !grid->gridx || !grid->gridy) {
      fprintf (stderr, "%s: Could not load '%s' as a regular grid.\n", component_name, full_path);
      exit (-1);
    }
    int n_points[3], n_cells[3];
    for (int axis = 0; axis < 3; axis++) {
      n_points[axis] = grid->bin[axis];
      n_cells[axis] = (int)floor (1 / grid->step[axis] + 0.5);
      double tolerance = 1e-3 * grid->step[axis];
      double last_point = 1 - (n_cells[axis] - n_points[axis] + 1) * grid->step[axis];
      if (fabs (grid->min[axis]) > tolerance || fabs (grid->max[axis] - last_point) > tolerance || n_points[axis] < n_cells[axis]) {
        fprintf (stderr, "%s: Column %d of '%s' must run from 0 to 1, or to one step before 1.\n", component_name, axis + 1, full_path);
        exit (-1);
      }
    }
    modes->tables = (dispersion_table*)realloc (modes->tables, (modes->n_modes + 1) * sizeof (dispersion_table));
    modes->cross_section = (const double**)realloc (modes->cross_section, (modes->n_modes + 1) * sizeof (double*));
    if (!modes->tables || !modes->cross_section) {
      fprintf (stderr, "%s: Out of memory.\n", component_name);
      exit (-1);
    }
    dispersion_table_init (&modes->tables[modes->n_modes], grid->gridx, 1, n_points, n_cells, axes);
    modes->cross_section[modes->n_modes] = grid->gridy;
    modes->n_modes++;
  }
  closedir (folder);
  if (modes->n_modes == 0) {
    fprintf (stderr, "%s: No dispersion files in '%s'.\n", component_name, folder_path);
    exit (-1);
  }
}

#pragma acc routine seq
double
dispersion_interpolate (const dispersion_table* table, const double* values, const double velocity_in[3], const double direction[3], double speed) {
  int cell[3];
  double fraction[3];
  for (int axis = 0; axis < 3; axis++) {
    double reduced = 0;
    for (int i = 0; i < 3; i++)
      reduced += table->axes[axis][i] * V2K * (velocity_in[i] - speed * direction[i]);
    double position = (reduced - floor (reduced)) * table->n_cells[axis];
    cell[axis] = (int)fmin (floor (position), table->n_cells[axis] - 1);
    fraction[axis] = position - cell[axis];
  }
  double value = 0;
  for (int corner = 0; corner < 8; corner++) {
    double weight = 1;
    long offset = 0;
    for (int axis = 0; axis < 3; axis++) {
      int upper = (corner >> axis) & 1;
      if (upper)
        weight *= fraction[axis];
      else
        weight *= 1 - fraction[axis];
      offset = offset * table->n_points[axis] + (cell[axis] + upper) % table->n_points[axis];
    }
    value += weight * values[offset];
  }
  return value;
}

#pragma acc routine seq
double
dispersion_cross_section (const dispersion_modes* modes, int mode, const double velocity_in[3], const double direction[3], double final_speed) {
  const dispersion_table* table = &modes->tables[mode];
  const double dv = 0.001; // [m/s] step of the numerical derivative
  double vi2 = velocity_in[0] * velocity_in[0] + velocity_in[1] * velocity_in[1] + velocity_in[2] * velocity_in[2];
  double omega = VS2E * (vi2 - final_speed * final_speed); // positive for neutron energy loss
  if (omega == 0)
    return 0; // the Bose factor diverges
  double bose = 0;
  if (modes->kT > 0)
    bose = 1 / expm1 (fabs (omega) / modes->kT);
  if (omega > 0)
    bose += 1;

  // |dE_f / d(E(q) - |E_i - E_f|)|
  double v_low = final_speed - dv, v_high = final_speed + dv;
  double g_low = dispersion_interpolate (table, table->energies, velocity_in, direction, v_low) - fabs (VS2E * (vi2 - v_low * v_low));
  double g_high = dispersion_interpolate (table, table->energies, velocity_in, direction, v_high) - fabs (VS2E * (vi2 - v_high * v_high));
  double jacobian = 2 * VS2E * final_speed * 2 * dv / fabs (g_high - g_low);

  return final_speed / sqrt (vi2) * dispersion_interpolate (table, modes->cross_section[mode], velocity_in, direction, final_speed) * bose * jacobian;
}
