# Another body and the shape of yours.
vinco_test(bodytest SOURCES tests/bodytest.cpp menu/features/body.cpp menu/features/small.cpp menu/game/image.cpp LIBS user32)
vinco_test(bodywordstest SOURCES tests/bodywordstest.cpp ARGS ${S})
