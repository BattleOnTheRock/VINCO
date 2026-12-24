# People: the bodyguards' round, guns, being ignored, the held rating (guardstest); throwing, shockwave and landing (throwstest).
set(people_parts menu/features/people.cpp menu/features/people.guards.cpp menu/features/people.throws.cpp)
vinco_test(guardstest SOURCES tests/guardstest.cpp ${people_parts} ARGS ${S})
vinco_test(throwstest SOURCES tests/throwstest.cpp ${people_parts})
