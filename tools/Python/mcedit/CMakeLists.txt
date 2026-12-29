cmake_minimum_required(VERSION 3.19)
cmake_policy(VERSION 3.17.0)

# This will install McStas or McXtrace mc/mxedit-web and mc/mxedit-qt
project(python-tools-mcedit-web C)

message(STATUS "Configure ${CMAKE_PROJECT_NAME} ${FLAVOR} ${PROJECT_NAME}")

# Choose between McStas or McXtrace
option(BUILD_MCSTAS   "Choose the McStas flavor" off)
option(BUILD_MCXTRACE "Choose the McXtrace flavor (trumps BUILD_MCSTAS)" Off)

# Set module path
set(CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Modules/")

# Set McCode values (from mkdist or defaults)
include(MCUtil)

if (${BUILD_MCXTRACE})
  set(FLAVOR "mcxtrace")
  set(CPACK_PACKAGE_HOMEPAGE_URL "http://mcxtrace.org/")
elseif(${BUILD_MCSTAS})
  set(FLAVOR "mcstas")
  set(CPACK_PACKAGE_HOMEPAGE_URL "http://mcstas.org/")
else()
  message(FATAL_ERROR "No flavor specified!\n"
    "Please use either -DBUILD_MCSTAS=1 or -DBUILD_MCXTRACE=1")
endif()

setupMCCODE("${FLAVOR}")

# Select prefix
set(P "${MCCODE_PREFIX}")

set(TOOLS_NAME "Python/${P}edit-web/")

# CPack configuration
set(CPACK_PACKAGE_NAME          "${FLAVOR}-tools-python-${P}edit-web")
set(CPACK_RESOURCE_FilE_LICENSE "${PROJECT_SOURCE_DIR}/../../COPYING")
set(CPACK_PACKAGE_CONTACT       "pkwi@fysik.dtu.dk")

set(CPACK_PACKAGE_VERSION       "${MCCODE_MAJOR}.${MCCODE_MINOR}.${MCCODE_PATCH}")
set(CPACK_PACKAGE_VERSION_MAJOR "${MCCODE_MAJOR}")
set(CPACK_PACKAGE_VERSION_MINOR "${MCCODE_MINOR}")
set(CPACK_PACKAGE_VERSION_PATCH "${MCCODE_PATCH}")

# NSIS
set(NSIS_NAME "Python-based ${P}edit-web, ${MCCODE_STRING}")
set(CPACK_NSIS_PACKAGE_NAME "${NSIS_NAME}")
set(CPACK_NSIS_DISPLAY_NAME "${NSIS_NAME}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${NSIS_NAME}")

set(CPACK_DEBIAN_PACKAGE_DEPENDS "${FLAVOR}, ${FLAVOR}-tools-python-mccodelib, ${FLAVOR}-comps")
# only for mc/mxedit-qt
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "${FLAVOR}-tools-python-${P}gui, python3-pyqt6.qtqml")
set(CPACK_RPM_PACKAGE_REQUIRES "${FLAVOR}-${MCCODE_VERSION}")

include(CPack)

set(WORK "${PROJECT_BINARY_DIR}/work")

# Configure fallback scripts
foreach(TOOL ${P}edit-web ${P}edit-qt)
  configure_file("${CMAKE_CURRENT_SOURCE_DIR}/mcedit.in" "${WORK}/${TOOL}" @ONLY)
endforeach()

# Main script, including rename mcedit-web/mxedit-web, and the page it serves
install(
  PROGRAMS "${PROJECT_SOURCE_DIR}/mcedit.py"
  DESTINATION "${DEST_TOOLDIR}/${TOOLS_NAME}"
  RENAME "${P}edit-web.py"
  )
install(
  PROGRAMS "${PROJECT_SOURCE_DIR}/mcedit_qt.py"
  DESTINATION "${DEST_TOOLDIR}/${TOOLS_NAME}"
  RENAME "${P}edit-qt.py"
  )
install(
  FILES "${PROJECT_SOURCE_DIR}/index.html" "${PROJECT_SOURCE_DIR}/app.js" "${PROJECT_SOURCE_DIR}/sketch.py"
  DESTINATION "${DEST_TOOLDIR}/${TOOLS_NAME}"
  )
install(
  FILES "${PROJECT_SOURCE_DIR}/${FLAVOR}-py.png"
  DESTINATION "${DEST_TOOLDIR}/${TOOLS_NAME}"
  RENAME "logo.png"
  )

# Wrapper-scripts on windows are handled via
# cmake Modules/InstallMCCODE
if(NOT WINDOWS)
  add_custom_target(
    "CREATE_${PROJECT_NAME}_SYMLINK" ALL DEPENDS "${WORK}/${P}edit-web" "${WORK}/${P}edit-qt"
    )
  install(
    PROGRAMS "${WORK}/${P}edit-web" "${WORK}/${P}edit-qt"
    DESTINATION "${DEST_TOOLDIR}/${TOOLS_NAME}"
  )
  install(
    PROGRAMS "${WORK}/${P}edit-web" "${WORK}/${P}edit-qt"
    DESTINATION ${DEST_BINDIR}
  )
endif()
