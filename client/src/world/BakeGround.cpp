#include "miravelle/shared/world/GroundHeights.h"

#include <cstdio>

// Headless so CI can build the same asset without opening a graphics context.
int main(int argc, char** argv)
{
    if (argc != 2 || !mv::ground::Write(argv[1], mv::ground::Sample())) {
        std::fprintf(stderr, "Failed to bake the ground height grid. Check the output path and terrain samples.\n");
        return 1;
    }
    return 0;
}
