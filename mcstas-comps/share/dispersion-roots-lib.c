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
* Written by: Henrik Jacobsen
* Date: December 2026
* Origin: ESS
*
* Root search for dispersion components; see dispersion-roots-lib.h.
*
*******************************************************************************/

#ifndef DISPERSION_ROOTS_LIB_H
#include "dispersion-roots-lib.h"
#endif

enum { DR_START, DR_WINDOW, DR_SPLIT, DR_MID, DR_DONE, DR_POLISH, DR_POLISHED };

#pragma acc routine seq
static void
dr_request (dr_search* S, double v) {
  for (int k = 0; k < 3; k++)
    S->Q[k] = V2K * (S->vin[k] - v * S->u[k]);
}

/* g at the window edge or midpoint v, from omega^2 there */
#pragma acc routine seq
static double
dr_g (const dr_search* S, double v, double w2) {
  double d = S->vi * S->vi - v * v;
  return w2 - VS2E * VS2E * d * d;
}

/* No root in [a,c] if the lower bound g >= ga + (gc-ga) t - K t (1-t), t in [0,1],
 * K = M h^2/2, stays positive (ga, gc of the same sign; mirrored if negative). */
#pragma acc routine seq
static int
dr_no_root (double ga, double gc, double K) {
  if (ga < 0) {
    ga = -ga;
    gc = -gc;
  }
  double b = K - (gc - ga); /* lower bound = ga - b t + K t^2, least at t = b/2K */
  if (b <= 0 || b >= 2 * K)
    return fmin (ga, gc) > 0;
  return ga - b * b / (4 * K) > 0;
}

#pragma acc routine seq
void
dr_start (dr_search* S, const dr_bounds* b, const double vin[3], const double u[3]) {
  S->b = *b;
  S->vi = sqrt (vin[0] * vin[0] + vin[1] * vin[1] + vin[2] * vin[2]);
  for (int k = 0; k < 3; k++) {
    S->vin[k] = vin[k];
    S->u[k] = u[k];
  }
  S->n = 0;
  S->overflow = 0;
  S->state = DR_START;
}

/* Returns 1 while it needs S->w2 = omega^2(S->Q), then 0 with the S->n roots isolated. */
#pragma acc routine seq
int
dr_isolate (dr_search* S) {
  const double E2 = VS2E * VS2E, vi2 = S->vi * S->vi;
  double w2max = S->b.wmax * S->b.wmax;

  for (;;) {
    switch (S->state) {
    case DR_START: /* (re)start with the current bounds */
      S->lo = sqrt (fmax (0, vi2 - S->b.wmax / VS2E));
      S->hi = sqrt (vi2 + S->b.wmax / VS2E);
      S->n = 0;
      S->overflow = 0;
      S->k = 0;
      S->state = DR_WINDOW;
      dr_request (S, S->lo);
      return 1;

    case DR_WINDOW: /* omega^2 at lo, v_i and hi */
      if (S->w2 > w2max) { /* window too small */
        S->b.wmax = 1.05 * sqrt (S->w2);
        S->state = DR_START;
        break;
      }
      S->w2w[S->k++] = S->w2;
      if (S->k < 3) {
        dr_request (S, S->k == 1 ? S->vi : S->hi);
        return 1;
      }
      S->side = -1; /* energy loss (0), then energy gain (1) */
      S->sp = 0;
      S->state = DR_SPLIT;
      break;

    case DR_SPLIT:
      if (S->sp == 0) {
        if (++S->side == 2) {
          if (S->n > DR_MAXROOTS) {
            S->overflow = 1;
            S->n = DR_MAXROOTS;
          }
          S->state = DR_DONE;
          return 0;
        }
        double a = S->side ? S->vi : S->lo, c = S->side ? S->hi : S->vi;
        S->st[S->sp].a = a;
        S->st[S->sp].c = c;
        S->st[S->sp].ga = S->w2w[S->side] - E2 * (vi2 - a * a) * (vi2 - a * a);
        S->st[S->sp].gc = S->w2w[S->side + 1] - E2 * (vi2 - c * c) * (vi2 - c * c);
        S->sp++;
      }
      {
        dr_bracket iv = S->st[--S->sp];
        double h = iv.c - iv.a;
        double ME = E2 * fmax (fabs (12 * iv.a * iv.a - 4 * vi2), fabs (12 * iv.c * iv.c - 4 * vi2));
        double M = V2K * V2K * S->b.Hd + ME; /* bound on |g''| on [a,c] */

        if (iv.ga * iv.gc > 0 && dr_no_root (iv.ga, iv.gc, M * h * h / 2))
          break; /* no root */

        if (fabs (iv.gc - iv.ga) > M * h * h / 2 || h < DR_HMIN || S->sp + 2 > DR_DEPTH) {
          /* g monotone: one root if the sign changes */
          if (iv.ga * iv.gc < 0 || iv.ga == 0) {
            if (S->n < DR_MAXROOTS)
              S->br[S->n] = iv;
            S->n++;
          }
          break;
        }
        S->cur = iv;
        S->mid = 0.5 * (iv.a + iv.c);
        S->state = DR_MID;
        dr_request (S, S->mid);
        return 1;
      }

    case DR_MID: {
      dr_bracket iv = S->cur;
      double h = iv.c - iv.a, gm = dr_g (S, S->mid, S->w2);
      double ME = E2 * fmax (fabs (12 * iv.a * iv.a - 4 * vi2), fabs (12 * iv.c * iv.c - 4 * vi2));
      double M = V2K * V2K * S->b.Hd + ME;
      if (S->w2 > w2max) { /* window too small */
        S->b.wmax = 1.05 * sqrt (S->w2);
        S->state = DR_START;
        break;
      }
      /* |g''| somewhere in [a,c]; the second term is the largest rounding error of g */
      double g2 = fabs (iv.ga - 2 * gm + iv.gc) / (h * h / 4), noise = 16 * DBL_EPSILON * w2max / (h * h);
      if (g2 > M + noise) { /* curvature bound too small */
        S->b.Hd += 1.5 * (g2 - ME) / (V2K * V2K);
        S->state = DR_START;
        break;
      }
      S->st[S->sp].a = S->mid;
      S->st[S->sp].c = iv.c;
      S->st[S->sp].ga = gm;
      S->st[S->sp].gc = iv.gc;
      S->sp++;
      S->st[S->sp].a = iv.a;
      S->st[S->sp].c = S->mid;
      S->st[S->sp].ga = iv.ga;
      S->st[S->sp].gc = gm;
      S->sp++;
      S->state = DR_SPLIT;
      break;
    }

    default:
      return 0;
    }
    w2max = S->b.wmax * S->b.wmax;
  }
}

/* Choose root number index (0 <= index < S->n) for dr_polish. */
#pragma acc routine seq
void
dr_select (dr_search* S, int index) {
  S->pol = S->br[index];
  S->x = S->pol.a;
  S->last = 0;
  S->it = 0;
  S->state = DR_POLISH;
}

/* Illinois (modified regula falsi): one omega^2 per step. Returns 1 while it needs
 * S->w2 = omega^2(S->Q), then 0 with the root in S->v. */
#pragma acc routine seq
int
dr_polish (dr_search* S) {
  dr_bracket* pol = &S->pol;

  if (S->state == DR_POLISHED) {
    double gx = dr_g (S, S->x, S->w2);
    if (fabs (S->x - S->xold) < DR_XACC || gx == 0 || ++S->it >= 100) {
      S->v = S->x;
      S->state = DR_DONE;
      return 0;
    }
    if ((gx > 0) == (pol->gc > 0)) {
      pol->c = S->x;
      pol->gc = gx;
      if (S->last == -1)
        pol->ga *= 0.5;
      S->last = -1;
    } else {
      pol->a = S->x;
      pol->ga = gx;
      if (S->last == +1)
        pol->gc *= 0.5;
      S->last = +1;
    }
  } else if (S->state == DR_POLISH && pol->ga == 0) {
    S->v = pol->a;
    S->state = DR_DONE;
    return 0;
  } else if (S->state != DR_POLISH)
    return 0;

  S->xold = S->x;
  S->x = (pol->a * pol->gc - pol->c * pol->ga) / (pol->gc - pol->ga);
  S->state = DR_POLISHED;
  dr_request (S, S->x);
  return 1;
}

/* INITIALIZE: estimate wmax and Hd from n random (point, direction) pairs in the
 * ball |Q| < Qmax. The estimates get a margin, and a search raises them for a
 * neutron where they prove too small. */
void
dr_scan_start (dr_scan_state* sc, double Qmax, int n) {
  sc->Qmax = Qmax;
  sc->n = n;
  sc->i = 0;
  sc->k = 0;
  sc->s = 12345;
  sc->w2max = 0;
  sc->d2max = 0;
}

static double
dr_scan_rnd (dr_scan_state* sc) { /* uniform in [-1, 1) */
  sc->s = sc->s * 6364136223846793005ULL + 1442695040888963407ULL;
  return (sc->s >> 11) * (2.0 / 9007199254740992.0) - 1;
}

/* Returns 1 while it needs sc->w2 = omega^2(sc->Q), then 0 with the bounds set in b. */
int
dr_scan (dr_scan_state* sc, dr_bounds* b) {
  const double step = 1e-2; /* [1/AA] */
  double q2, u2;

  switch (sc->k) {
  case 1:
    sc->w0 = sc->w2;
    for (int k = 0; k < 3; k++)
      sc->Q[k] = sc->Q0[k] + step * sc->u[k];
    sc->k = 2;
    return 1;
  case 2:
    sc->wp = sc->w2;
    for (int k = 0; k < 3; k++)
      sc->Q[k] = sc->Q0[k] - step * sc->u[k];
    sc->k = 3;
    return 1;
  case 3:
    sc->w2max = fmax (sc->w2max, sc->w0);
    sc->d2max = fmax (sc->d2max, fabs (sc->wp - 2 * sc->w0 + sc->w2) / (step * step));
    sc->i++;
    break;
  }
  if (sc->i == sc->n) {
    b->wmax = 1.05 * sqrt (sc->w2max);
    b->Hd = 1.5 * sc->d2max;
    sc->k = 0;
    return 0;
  }
  do {
    q2 = 0;
    for (int k = 0; k < 3; k++) {
      sc->Q[k] = sc->Qmax * dr_scan_rnd (sc);
      q2 += sc->Q[k] * sc->Q[k];
    }
  } while (q2 > sc->Qmax * sc->Qmax);
  do {
    u2 = 0;
    for (int k = 0; k < 3; k++) {
      sc->u[k] = dr_scan_rnd (sc);
      u2 += sc->u[k] * sc->u[k];
    }
  } while (u2 > 1 || u2 < 1e-6);
  for (int k = 0; k < 3; k++) {
    sc->u[k] /= sqrt (u2);
    sc->Q0[k] = sc->Q[k];
  }
  sc->k = 1;
  return 1;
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
      for (int it = 0; it < 200 && (c - a) * h > DR_XACC; it++) {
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
