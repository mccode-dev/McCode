/*****************************************************************************
*
* McStas, neutron ray-tracing package
*         Copyright 1997-2006, All rights reserved
*         Risoe National Laboratory, Roskilde, Denmark
*         Institut Laue Langevin, Grenoble, France
*
* Library: share/pol-lib.h
*
* %Identification
* Written by: Peter Christiansen
* Date: August, 2006
* Origin: RISOE
* Release: McStas 1.10
* Version: $Revision: 4382 $
*
* This file is to be imported by polarisation components.
* It handles some shared functions.
*
* This library may be used directly as an external library. 
* It has no dependency.
*
* Usage: within SHARE
* %include "pol-lib"
*
****************************************************************************/

#ifndef POL_LIB_H
#define POL_LIB_H "$Revision: 4382 $"

// Constant used
#define mc_pol_omegaL (-2 * PI * 29.16e6) /* MHz*rad/Tesla */
#define mc_pol_mu0 (4*M_PI*1e-7)

/*example field functions should have a variable set of arguments*/
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
/*macros for some stuff*/
#ifndef MCSTAS_R_H
#include <mcstas-r.h>
#endif


/* The magnet stack: each field is registered once, in INITIALIZE, in a static
   registry. A particle holds a stack of registry ids, one byte each, packed
   into its pointer-sized mcMagnet (top in the lowest byte, 0 = empty), so a
   particle copy (SPLIT, restore) also copies its stack. */
#define MCMAGNET_STACKSIZE ((int)sizeof(void *))
#define MCMAGNET_MAXFIELDS 255

typedef struct mcmagnet_field_info {
  int func_id;
  Rotation rot;
  Coords pos;
  double field_parameters[8];
  void *data; /* interpolator of a tabled field */
  int stop;
} mcmagnet_field_info;

int mcmagnet_register(int func_id, Rotation rot, Coords pos, int stopbit, double Bprms[8], void *data);
int mcmagnet_get_field(_class_particle *_particle, double x, double y, double z, double t, double *bx,double *by, double *bz, double Bprms[8]);
void mcmagnet_push(_class_particle *_particle, int id);
void mcmagnet_pop(_class_particle *_particle);

/*example functions for magnetic fields*/
int const_magnetic_field(double x, double y, double z, double t, double *bx, double *by, double *bz, void *data);
int rot_magnetic_field(double x, double y, double z, double t, double *bx, double *by, double *bz, void *data);
int majorana_magnetic_field(double x, double y, double z, double t, double *bx, double *by, double *bz, void *data);
int gradient_magnetic_field(double x, double y, double z, double t, double *bx, double *by, double *bz, void *data);

/* Routines used for Monochromator and guides/mirrors 
 * in the special (usual) case where
 * the up direction is parallel to the y-axis and 
 * the down direction is anti-parallel to the y-axis */
void GetMonoPolFNFM(double, double, double*, double*);
void GetMonoPolRefProb(double, double, double, double*);
void SetMonoPolRefOut(double, double, double, double*, double*, double*);
void SetMonoPolTransOut(double, double, double, double*, double*, double*);

// Routines for spin precession in magnetic fields
void SimpleNumMagnetPrecession(Coords, Rotation, _class_particle *, double, Coords);

// Routines to help calculate the required magnetic field
double GetConstantField(double, double, double);

#endif

/* end of pol-lib.h */
