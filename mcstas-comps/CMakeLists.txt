cmake_minimum_required( VERSION 3.19 )

# This will install McStas components
project( mcstas-comps C )

# Set module path
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/Modules/")

# Set McCode values (from mkdist or defaults)
include(MCUtil)
setupMCCODE("mcstas")
include(External)

option( ENABLE_CIF2HKL "Build Third Party code cif2hkl (fortran)" ON )#TODO: Only enable Fortran if this is on
if ( ENABLE_CIF2HKL )
  set(DEBIDEPS "${FLAVOR}, libhdf5-dev, libgsl-dev, mcpl (>= 2.2.0), ncrystal (>= 4.2.0)")
else()
  set(DEBIDEPS "${FLAVOR}, libhdf5-dev, libgsl-dev, mcpl (>= 2.2.0), ncrystal (>= 4.2.0), cif2hkl (>= 1.5.1)")
endif()

set(WORK "${PROJECT_BINARY_DIR}/work")

# CPack configuration
set(CPACK_PACKAGE_NAME          "${FLAVOR}-comps")
set(CPACK_RESOURCE_FilE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/COPYING")
set(CPACK_PACKAGE_CONTACT       "pkwi@fysik.dtu.dk")

set(CPACK_PACKAGE_VERSION       "${MCCODE_MAJOR}.${MCCODE_MINOR}.${MCCODE_PATCH}")
set(CPACK_PACKAGE_VERSION_MAJOR "${MCCODE_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${MCCODE_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${MCCODE_PATCH}")


set(CPACK_DEBIAN_PACKAGE_DEPENDS "${DEBIDEPS}")
set(CPACK_DEBIAN_PACKAGE_REPLACES "${FLAVOR}-comps-3.5.1")


# NSIS
set(CPACK_NSIS_PACKAGE_NAME "${MCCODE_STRING} Components")
set(CPACK_NSIS_DISPLAY_NAME "${MCCODE_STRING} Components")

include(CPack)

if ( ENABLE_CIF2HKL )
  enable_language( Fortran )
  # Upstream SOLEIL cif2hkl sources, pinned in libs/cif2hkl/cif2hkl.ext
  mccode_install_externals( DIRECTORY "libs/cif2hkl" OUTPUT_VARIABLE cif2hkl_src )
  add_executable( cif2hkl ${cif2hkl_src} )
  target_compile_options( cif2hkl PUBLIC "-ffree-line-length-512" )
  install( TARGETS cif2hkl DESTINATION "${DEST_BINDIR}" )
endif()

option( ENABLE_GEMMI "Build the gemmi interface of MX_crystal (needs gemmi and NCrystal)" OFF )
if ( ENABLE_GEMMI )
  enable_language( CXX )
  find_package( gemmi REQUIRED )
  find_package( NCrystal REQUIRED )
  add_library( mccode_gemmi MODULE "share/mccode-gemmi-lib.cpp" )
  target_compile_features( mccode_gemmi PRIVATE cxx_std_17 )
  target_link_libraries( mccode_gemmi PRIVATE gemmi::gemmi_cpp NCrystal::NCrystal )
  set_target_properties( mccode_gemmi PROPERTIES INSTALL_RPATH_USE_LINK_PATH ON )
  if ( APPLE ) # default is .so, MX_crystal looks for .dylib
    set_target_properties( mccode_gemmi PROPERTIES SUFFIX ".dylib" )
  endif()
  install( TARGETS mccode_gemmi DESTINATION "${DEST_DATADIR_CODEFILES}" )
endif()

# System c-code
install( DIRECTORY "share/" DESTINATION "${DEST_DATADIR_CODEFILES}" PATTERN "*.ext" EXCLUDE )

# Editor syntax-highlighting etc
if (NOT WINDOWS)
  file(GLOB EDITORS editors/*) # follow links (install DIRECTORY does not)
  install( FILES ${EDITORS} DESTINATION "${DEST_DATADIR_EDITORS}" )
endif()

# System comps
install( DIRECTORY "misc/"      DESTINATION "${DEST_DATADIR_COMPS}/misc")
install( DIRECTORY "monitors/"  DESTINATION "${DEST_DATADIR_COMPS}/monitors")
install( DIRECTORY "obsolete/"  DESTINATION "${DEST_DATADIR_COMPS}/obsolete")
install( DIRECTORY "optics/"    DESTINATION "${DEST_DATADIR_COMPS}/optics")
install( DIRECTORY "samples/"   DESTINATION "${DEST_DATADIR_COMPS}/samples")
install( DIRECTORY "sources/"   DESTINATION "${DEST_DATADIR_COMPS}/sources")
install( DIRECTORY "union/"     DESTINATION "${DEST_DATADIR_COMPS}/union")
install( DIRECTORY "sasmodels/" DESTINATION "${DEST_DATADIR_COMPS}/sasmodels")

# Contrib comps
if ( NOT EXCLUDE_CONTRIB )
  install( DIRECTORY "contrib/" DESTINATION "${DEST_DATADIR_COMPS}/contrib" PATTERN "*.ext" EXCLUDE )
endif()

# Data files
if ( NOT EXCLUDE_DATA )
  install( DIRECTORY "data/"    DESTINATION "${DEST_DATADIR_COMPS}/data")
endif()

install( DIRECTORY "examples/"  DESTINATION "${DEST_DATADIR_EXAMPLES}" PATTERN "*.ext" EXCLUDE )

# External contributions. Every directory above that may hold contributed
# files gets a matching call here: a "*.ext" manifest sitting in one of them
# names the upstream repository, release and file hashes of files that are
# fetched at configure time and installed beside that directory's own
# contents. See cmake/Modules/External.cmake and docs/EXTERNAL-CONTRIBUTIONS.md.
#
# Everything reached this way is by definition contributed material -- the
# externally contributed instruments under examples/ exercise the externally
# contributed comps -- so EXCLUDE_CONTRIB drops all of it together.
if ( NOT EXCLUDE_CONTRIB )
  mccode_install_externals( DIRECTORY "share"    DESTINATION "${DEST_DATADIR_CODEFILES}" )
  mccode_install_externals( DIRECTORY "contrib"  DESTINATION "${DEST_DATADIR_COMPS}/contrib" )
  mccode_install_externals( DIRECTORY "examples" DESTINATION "${DEST_DATADIR_EXAMPLES}" )
endif()


# Include mcstas-comp revision tag file
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/revision.in" "${WORK}/revision" @ONLY)

# copy some descriptory files
configure_directory ("NOMENCLATURE.md" "work/nomenclature")
configure_directory ("README.md" "work/readme")
install( FILES "${WORK}/nomenclature/NOMENCLATURE.md" DESTINATION "${DEST_DATADIR_COMPS}")
install( FILES "${WORK}/readme/README.md" DESTINATION "${DEST_DATADIR_COMPS}")
install( FILES "${WORK}/revision" DESTINATION "${DEST_DATADIR_COMPS}" )
