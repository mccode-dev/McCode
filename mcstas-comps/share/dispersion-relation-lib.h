/*******************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright (C) 1997-2026, All rights reserved
*         DTU Physics, Kongens Lyngby, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Library: share/dispersion-relation-lib.h
*
* %Identification
* Written by: Daniel Lomholt Christensen
* Date: December 2026
* Origin: NBI
*
* Dispersion relations read from files, for Dispersion_relation and
* Dispersion_relation_process. The file format is described in Dispersion_relation.
*
* Usage:
*   SHARE       %include "dispersion-relation-lib"
*   DECLARE     dispersion_modes modes;
*   INITIALIZE  dispersion_lattice (vectors, a, b, c, aa, bb, cc, NAME_CURRENT_COMP);
*               dispersion_modes_load (&modes, folder_path, vectors, T, NAME_CURRENT_COMP);
*   TRACE       int n = dispersion_table_roots (&modes.tables[mode], velocity_in, direction, speeds);
*               dispersion_cross_section (&modes, mode, velocity_in, direction, speeds[i]);
*
*******************************************************************************/

#ifndef DISPERSION_RELATION_LIB_H
#define DISPERSION_RELATION_LIB_H "$Revision$"

%include "read_table-lib"
%include "interpolation-lib"
%include "dispersion-roots-lib"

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
