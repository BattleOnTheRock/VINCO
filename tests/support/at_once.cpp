// Part of every test program (cmake/vinco_test.cmake adds it): what a test prints reaches the log at once, so that a program which dies
// still shows everything it had to say. This runs before main.
#include <cstdio>

static const int unbuffered = std::setvbuf(stdout, nullptr, _IONBF, 0);
