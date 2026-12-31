#pragma once
// SETTINGS > Release test (2026-12-22): the standard way a function is tested. Every row and every mod function has its
// check here (docs/mod-tests.md); the tab shows while Labs is on. Since 2026-12-27 it is in the test version only, a build of its own:
// cmake -DVINCO_TEST_VERSION=ON says 1 (tools/build-test-version.ps1). The normal version, 0, has the switch "Mod tests" in its place
// (lua_tests.inc). What is in which: tests-in-game/README.md.
#ifndef VINCO_RELEASE_TEST
#define VINCO_RELEASE_TEST 0
#endif
