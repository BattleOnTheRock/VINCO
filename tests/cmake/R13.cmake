# Small pieces in files whose tests other lists name. Built alone, this part runs those tests; in the whole program they come by themselves.
# L-C and L-B before L-G: that one leaves out what is there already.
if(PROJECT_NAME STREQUAL "pkg")
  foreach(part H-A H-C H-D K1 K3 K6 K10 K11 L-B L-C L-E L-G M1 M2 O-A R1 R2 R3 R4 S-A T4)
    include(${CMAKE_CURRENT_LIST_DIR}/${part}.cmake OPTIONAL)
  endforeach()
endif()
