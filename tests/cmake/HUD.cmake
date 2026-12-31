# How the minimap's zoom follows you and which signs give way (menu/minimap_follow.h), and where the arrows on the road lie (menu/route_path.h).
vinco_test(minimapfollowtest SOURCES tests/minimapfollowtest.cpp)
vinco_test(routepathtest SOURCES tests/routepathtest.cpp)
# What the lists of the page renderer cost to paint, and whether a picture that is left alone stays the same list. Needs lists, so it is no test.
vinco_test(listcost SOURCES tests/listcost.cpp hook/draw_list.cpp hook/damage.cpp hook/pictures.cpp hook/painter.cpp LIBS dwrite NOT_A_TEST)
