# Second round of the audit of the pages: small tests of single headers.
vinco_test(releasewaittest SOURCES tests/releasewaittest.cpp)  # what the mods are done with: nothing dropped, six removals a frame
vinco_test(pathnamestest SOURCES tests/pathnamestest.cpp)  # names from outside as a step of a path; a junction inside a folder
