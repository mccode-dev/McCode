/*******************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright (C) 1997-2026, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Library: share/dispersion-relation-lib.c
*
* %Identification
* Written by: Daniel Lomholt Christensen
* Date: December 2026
* Origin: NBI
*
* Dispersion relations read from files; see dispersion-relation-lib.h.
*
*******************************************************************************/

#ifndef DISPERSION_RELATION_LIB_H
#include "dispersion-relation-lib.h"
#endif

#ifndef _MSC_EXTENSIONS
#include <dirent.h> // With MSVC the McCode runtime includes its own windirent.h
#endif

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
