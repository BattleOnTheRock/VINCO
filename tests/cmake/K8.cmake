# Vehicles: the rules for grip, repair, stance and versions, and the jobs against a made-up world of cars and parts.
vinco_test(carcaretest SOURCES tests/carcaretest.cpp menu/features/carcare.cpp ARGS ${S} EHA)
vinco_test(fleettest SOURCES tests/fleettest.cpp menu/features/fleet.cpp menu/features/carcare.cpp ARGS ${S} EHA)
vinco_test(vehiclekindtest SOURCES tests/vehiclekindtest.cpp ARGS ${S})
