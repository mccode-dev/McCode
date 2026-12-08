/*******************************************************************************
 *
 * McStas, neutron ray-tracing package
 *         Copyright (C) 1997-2026, All rights reserved
 *         DTU Physics, Kongens Lyngby, Denmark
 *
 * Runtime: share/geometry-mesh-lib.h
 *
 * %Identification
 * Written by: Peter Willendrup, based on the Union_mesh component (Martin Olsen,
 *             Daniel Lomholt Christensen) and interoff-lib (Reynald Arnerin,
 *             Emmanuel Farhi)
 * Date: Sep 2026
 * Origin: DTU
 *
 * Triangle-mesh geometry library: read, check, and ray-trace closed or open
 * surface meshes.
 *
 * File formats
 *   STL  ASCII and binary (binary detected from the file size, so binary files
 *        whose 80-byte header starts with "solid" are handled correctly)
 *   OFF  OFF/NOFF/COFF/CNOFF/STOFF, polygons of any size, optional per-face
 *        numbers after the vertex indices are kept as face properties
 *   PLY  ascii, binary_little_endian and binary_big_endian, any extra
 *        elements/properties are skipped; scalar face properties are kept
 *   (STEP is not supported: export the geometry as STL, OFF or PLY)
 *
 * What the library does at init
 *   - optional scaling (e.g. 1e-3 for files in mm), no re-sizing or centring
 *   - welds duplicated vertices (STL stores 3 vertices per triangle)
 *   - removes faces given more than once (all copies), e.g. the inner faces
 *     of a volumetric mesh shared by two cells
 *   - triangulates polygons (ear clipping, works for non-convex polygons)
 *   - computes unit normals, area, volume and mesh topology: number of edges,
 *     boundary / non-manifold edges, Euler characteristic, consistent
 *     orientation. Closed, consistently oriented meshes are oriented with
 *     outward normals. Edges where the surface folds back onto itself are
 *     counted (nfolded); a folded mesh is not closed.
 *   - builds a bounding volume hierarchy (BVH) so that a ray costs
 *     O(log N) instead of O(N) triangle tests, without any allocation per ray.
 *
 * Ray tracing
 *   mccode_mesh_intersect()      the MCCODE_MESH_MAX_HITS nearest intersections of a
 *                          straight line, sorted in t
 *   mccode_mesh_intersect_gravity()  the same for a parabola (e.g. under gravity)
 *   mccode_mesh_inside()         point-in-mesh test (deterministic, no random numbers)
 *   mccode_mesh_entry_exit()     first entry and exit of a line (only exit from inside)
 *   mccode_mesh_check_closed()   optional check that a mesh is closed and not folded
 *   Hits exactly on an edge or vertex shared by several triangles are
 *   reported once.
 *
 * This library is not (yet) a drop-in replacement for the Union mesh code or
 * for interoff-lib; all symbols are prefixed mccode_mesh_ / MCCODE_MESH_ so it can be used
 * together with both.
 *
 *******************************************************************************/

%include "read_table-lib"

#ifndef GEOMETRY_MESH_LIB_H
  #define GEOMETRY_MESH_LIB_H "$Revision$"

  // barycentric tolerance for hits on edges (relative)
  #ifndef MCCODE_MESH_EPSILON
    #define MCCODE_MESH_EPSILON 1e-9
  #endif
  // vertex welding tolerance, relative to the bounding box diagonal (0: exact)
  #ifndef MCCODE_MESH_WELD_TOL
    #define MCCODE_MESH_WELD_TOL 1e-9
  #endif
  // max triangles per BVH leaf (8 measured faster than 4 for small and medium meshes)
  #ifndef MCCODE_MESH_BVH_LEAF
    #define MCCODE_MESH_BVH_LEAF 8
  #endif
  // traversal stack depth (the tree depth is limited accordingly at build)
  #ifndef MCCODE_MESH_BVH_STACK
    #define MCCODE_MESH_BVH_STACK 64
  #endif
  // size of the hit buffer of mccode_mesh_intersect. To change it from an instrument,
  // add DEPENDENCY " -DMCCODE_MESH_MAX_HITS=20 " after its DEFINE INSTRUMENT line
  #ifndef MCCODE_MESH_MAX_HITS
    #define MCCODE_MESH_MAX_HITS 50
  #endif
  #ifndef MCCODE_MESH_DISPLAY_MAX
    #define MCCODE_MESH_DISPLAY_MAX 200000
  #endif

typedef struct mccode_mesh_hit {
  double time; // position along the line: pos + time*dir
  Coords normal; // unit normal of the triangle hit (outward for closed oriented meshes)
  int tri; // triangle index (BVH order)
  int face; // index of the face (polygon) in the file, 0-based
  int in_out; // +1 entering (normal.dir < 0), -1 leaving
  int edge; // 1 when the hit is within tolerance of a triangle edge
} mccode_mesh_hit;

typedef struct mccode_mesh_node {
  Coords lo, hi; // node bounding box
  int first; // leaf: first triangle; inner node: index of left child (right = first+1)
  int count; // leaf: number of triangles; inner node: 0
} mccode_mesh_node;

typedef struct mccode_mesh_struct {
  int nverts; // number of (welded) vertices
  int ntris; // number of triangles
  int nfaces; // number of faces (polygons) in the file
  int nnodes; // number of BVH nodes
  Coords* vtx; // [nverts]
  #pragma acc shape(vtx[0 : nverts]) init_needed(nverts)
  int* tri; // [3*ntris] vertex indices, in BVH order
  #pragma acc shape(tri[0 : ntris3]) init_needed(ntris3)
  int ntris3; // = 3*ntris
  int* tri_face; // [ntris] face each triangle comes from
  #pragma acc shape(tri_face[0 : ntris]) init_needed(ntris)
  Coords* tri_normal; // [ntris] unit normals
  #pragma acc shape(tri_normal[0 : ntris]) init_needed(ntris)
  mccode_mesh_node* node; // [nnodes] BVH, node 0 is the root
  #pragma acc shape(node[0 : nnodes]) init_needed(nnodes)
  int* faceArray; // polygons as in the file: [nv i1 .. inv | nv ...]
  int faceSize;
  int nfaceprops; // per-face properties, column-major [k*nfaces+face]
  double* facePropArray;
  #pragma acc shape(facePropArray[0 : facePropSize]) init_needed(facePropSize)
  int facePropSize;
  Coords bbmin, bbmax; // bounding box
  Coords bscenter; // bounding sphere
  double bsradius;
  double length_scale; // bounding box diagonal
  double area, volume; // surface area, enclosed volume (closed meshes)
  int nedges, nboundary, nnonmanifold, ndegenerate, nwelded;
  int nduplicate; // faces given more than once (all copies removed)
  int nfolded; // edges where the surface folds back onto itself (see mccode_mesh_check_closed)
  int folded_face[2]; // faces of the first folded edge, 0-based
  int euler; // V - E + F (2 for a closed genus-0 surface)
  int closed; // every edge shared by exactly two triangles, and not folded
  int oriented; // shared edges run in opposite directions
  int flipped; // orientation was reversed to make normals point outward
  char* filename;
} mccode_mesh_struct;

  // face_props argument of mccode_mesh_init: what the component does with the
  // per-face properties of the file (numbers after the vertex indices of an
  // OFF face, scalar face properties of a PLY file)
  #define MCCODE_MESH_PROPS_IGNORE 0 // not read; nfaceprops is 0
  #define MCCODE_MESH_PROPS_OPTIONAL 1 // read when given; missing values are 0
  #define MCCODE_MESH_PROPS_REQUIRED 2 // error unless every face has properties

// int mccode_mesh_init(char *filename, double scale, int face_props, mccode_mesh_struct *mesh)
// ACTION: read an STL/OFF/PLY file and build the mesh structure.
// INPUT:  scale: multiply file coordinates (1 for m, 1e-3 for mm, 0 same as 1)
// face_props: MCCODE_MESH_PROPS_IGNORE, MCCODE_MESH_PROPS_OPTIONAL or MCCODE_MESH_PROPS_REQUIRED
// RETURN: number of triangles, 0 on error
int mccode_mesh_init (char* filename, double scale, int face_props, mccode_mesh_struct* mesh);

// int mccode_mesh_init_fit(char *filename, double xwidth, double yheight, double zdepth,
// int center, int face_props, mccode_mesh_struct *mesh)
// ACTION: as mccode_mesh_init, then resize the bounding box as off_init of interoff-lib:
// non-zero sizes set the box size along x/y/z; a single size scales all
// axes by the same factor (proportions kept). With center, the box centre
// is moved to the origin; otherwise coordinates are scaled about the origin.
// RETURN: number of triangles, 0 on error
int mccode_mesh_init_fit (char* filename, double xwidth, double yheight, double zdepth, int center, int face_props, mccode_mesh_struct* mesh);

  // int mccode_mesh_intersect(mccode_mesh_struct *mesh, Coords position, Coords direction,
  // double t_min, mccode_mesh_hit hits[MCCODE_MESH_MAX_HITS])
  // ACTION: intersections of the line position + t*direction with the mesh, for
  // t > t_min (use -FLT_MAX for the whole line). The MCCODE_MESH_MAX_HITS hits
  // with the smallest t are stored in 'hits', sorted by increasing t.
  // When the line has more hits, the farther ones are dropped and a
  // warning (shown once) explains how to raise MCCODE_MESH_MAX_HITS.
  // RETURN: number of hits stored
  #pragma acc routine seq
int mccode_mesh_intersect (mccode_mesh_struct* mesh, Coords position, Coords direction, double t_min, mccode_mesh_hit hits[MCCODE_MESH_MAX_HITS]);

  // int mccode_mesh_intersect_gravity(mccode_mesh_struct *mesh, Coords position,
  // Coords velocity, Coords acceleration, double t_min,
  // mccode_mesh_hit hits[MCCODE_MESH_MAX_HITS])
  // ACTION: as mccode_mesh_intersect, for the parabola
  // position + t*velocity + t^2/2*acceleration (e.g. a neutron under
  // gravity, with acceleration in the frame of the mesh). in_out refers to
  // the velocity at the hit, velocity + t*acceleration. With a zero
  // acceleration the hits are those of mccode_mesh_intersect, to rounding.
  // RETURN: number of hits stored
  #pragma acc routine seq
int mccode_mesh_intersect_gravity (mccode_mesh_struct* mesh, Coords position, Coords velocity, Coords acceleration, double t_min, mccode_mesh_hit hits[MCCODE_MESH_MAX_HITS]);

  // int mccode_mesh_inside(mccode_mesh_struct *mesh, Coords position)
  // ACTION: point in (closed) mesh test, parity of ray crossings along fixed
  // directions. Does not use random numbers.
  // RETURN: 1 inside, 0 outside
  #pragma acc routine seq
int mccode_mesh_inside (mccode_mesh_struct* mesh, Coords position);

  // int mccode_mesh_entry_exit(mccode_mesh_struct *mesh, Coords position, Coords velocity,
  // double *t_in, double *t_out, mccode_mesh_hit *first)
  // ACTION: path of the line position + t*velocity (t > 0) through a closed
  // mesh. Inside: t_in = 0 and t_out is the first hit. Outside: t_in is the
  // first hit and t_out the next one (the first when it is the only one).
  // Hit times are 1e-13 s past the surface, so that a particle moved there is
  // on the far side and does not hit that surface again. An open mesh counts
  // as outside. first, when not NULL, gets the first hit.
  // RETURN: 0 when the mesh is not ahead, 1 inside, 2 outside
  #pragma acc routine seq
int mccode_mesh_entry_exit (mccode_mesh_struct* mesh, Coords position, Coords velocity, double* t_in, double* t_out, mccode_mesh_hit* first);

  // int mccode_mesh_check_closed(mccode_mesh_struct *mesh)
  // ACTION: optional check for components that need a volume: the mesh must be
  // closed (every edge shared by two triangles) and must not fold back onto
  // itself (no edge whose two triangles turn back onto each other, with
  // antiparallel normals), as then inside and outside are not defined.
  // Prints the reason when the mesh does not pass.
  // RETURN: 1 when the mesh passes, 0 otherwise
int mccode_mesh_check_closed (mccode_mesh_struct* mesh);

  // per-face property number 'property' of face 'face', or fallback when it is
  // not given in the file
  #pragma acc routine seq
double mccode_mesh_face_prop (mccode_mesh_struct* mesh, int face, int property, double fallback);

// print a summary of the mesh (sizes, topology, volume)
void mccode_mesh_print_info (mccode_mesh_struct* mesh);

// draw the polygon edges (each once), or a polyhedron with mcdotrace==2
void mccode_mesh_display (mccode_mesh_struct* mesh);

// release the memory held by the mesh
void mccode_mesh_free (mccode_mesh_struct* mesh);

#endif

// end of geometry-mesh-lib.h
