"""Compile the drawing code at -O2 in the xdm1241-ui image.

The image is built at -Os (it must fit 18 bootloader packs), but the drawing
path is hot: a full redraw is 4.1 million cycles at -O2 and 6.9 million at
-Os, and the measure screen has to redraw in time to read (243 ms at -Og on
the meter, 2026-11-11).

This runs as a library's extra script, so the -O2 lands after the platform's
-Os (the last -O wins) and only for the UI image: the other images never
draw, so -Os there is smaller and just as fast.
"""
Import("env")  # noqa: F821  (SCons)

if env.get("PIOENV") == "xdm1241-ui":
    env.Append(CCFLAGS=["-O2"])  # noqa: F821
