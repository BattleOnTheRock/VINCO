# The version of VINCO stands in one place: project(VINCO VERSION x.y.z) in CMakeLists.txt. From it this file writes
# vinco_version.h into the build folder and puts that folder on the search path of everything that follows, also where a
# part is built alone with its tests. ${S} is the folder of the source.
if(PROJECT_NAME STREQUAL "VINCO")
  set(VINCO_RELEASE ${PROJECT_VERSION})
else()
  file(STRINGS "${S}/CMakeLists.txt" line REGEX "^project\\(VINCO VERSION [0-9]+\\.[0-9]+\\.[0-9]+")
  if(NOT line MATCHES "VERSION ([0-9]+\\.[0-9]+\\.[0-9]+)")
    message(FATAL_ERROR "no version in ${S}/CMakeLists.txt")
  endif()
  set(VINCO_RELEASE ${CMAKE_MATCH_1})
endif()
string(REPLACE "." ";" parts ${VINCO_RELEASE})
list(GET parts 0 VINCO_RELEASE_MAJOR)
list(GET parts 1 VINCO_RELEASE_MINOR)
list(GET parts 2 VINCO_RELEASE_PATCH)
set(VINCO_CMAKE ${CMAKE_CURRENT_LIST_DIR})
set(VINCO_GENERATED ${CMAKE_BINARY_DIR}/generated)
configure_file(${S}/menu/vinco_version.h.in ${VINCO_GENERATED}/vinco_version.h @ONLY)
include_directories(${VINCO_GENERATED})
include(${CMAKE_CURRENT_LIST_DIR}/vinco_own_mods.cmake)  # own_mods_list.h, beside vinco_version.h

# vinco_product(target file "about"): name, version and licence as Windows shows them.
function(vinco_product PRODUCT_TARGET PRODUCT_FILE PRODUCT_ABOUT)
  configure_file(${S}/menu/product.rc.in ${VINCO_GENERATED}/${PRODUCT_TARGET}.rc @ONLY)
  target_sources(${PRODUCT_TARGET} PRIVATE ${VINCO_GENERATED}/${PRODUCT_TARGET}.rc)
endfunction()
