/* gate_shapes.inc - gate symbol outlines for HALO_EZ, as data.
 *
 * Changed from: CircuitJS1 (https://github.com/pfalstad/circuitjs1, commit 3e80ff79), ts/GateElm.ts and ts/InverterElm.ts (body sizes, curve control points, bubble places).
 * Copyright (C) Paul Falstad and Iain Sharp. Changed 2026-12-30: rewritten from drawing code into a C table of path steps.
 *
 * This file is part of a work derived from CircuitJS1. It is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 2 of the License, or (at your option) any later version. It is distributed WITHOUT ANY WARRANTY. The license text is in ./COPYING.
 *
 * Units: CircuitJS world pixels, origin at the middle of the body, x right, y down.
 * Steps: M move | L line to | C cubic (two controls, end) | O circle (centre x,y, radius x2) */
typedef struct { char op; float x1, y1, x2, y2, x3, y3; } Step;
typedef struct {
    const Step *step; int n;
    float in_edge, in_post;      /* x where an input lead meets the body, and where the wire turns towards it */
    float in_dy;                 /* two inputs sit at -in_dy and +in_dy */
    float out_edge;              /* x where the output lead starts (after the bubble) */
    const char *mark;            /* IEC text inside the box, or NULL */
} Symbol;

static const Step NAND_ANSI[] = { {'M', -28, -28, 0, 0, 0, 0}, {'L', 0, -28, 0, 0, 0, 0}, {'C', 28, -28, 28, -28, 28, 0}, {'C', 28, 0, 28, 28, 0, 28}, {'L', -28, 28, 0, 0, 0, 0}, {'L', -28, -28, 0, 0, 0, 0}, {'O', 32, 0, 3, 0, 0, 0} };
static const Step NAND_IEC[]  = { {'M', -28, -28, 0, 0, 0, 0}, {'L', 28, -28, 0, 0, 0, 0}, {'L', 28, 28, 0, 0, 0, 0}, {'L', -28, 28, 0, 0, 0, 0}, {'L', -28, -28, 0, 0, 0, 0}, {'O', 32, 0, 3, 0, 0, 0} };
static const Step NOT_ANSI[]  = { {'M', -16, -16, 0, 0, 0, 0}, {'L', 11, 0, 0, 0, 0, 0}, {'L', -16, 16, 0, 0, 0, 0}, {'L', -16, -16, 0, 0, 0, 0}, {'O', 15, 0, 3, 0, 0, 0} };
static const Step NOT_IEC[]   = { {'M', -16, -16, 0, 0, 0, 0}, {'L', 11, -16, 0, 0, 0, 0}, {'L', 11, 16, 0, 0, 0, 0}, {'L', -16, 16, 0, 0, 0, 0}, {'L', -16, -16, 0, 0, 0, 0}, {'O', 15, 0, 3, 0, 0, 0} };
#define STEPS(a) a, (int)(sizeof a / sizeof a[0])
/* [0] NAND, [1] NAND with both inputs on one net (drawn as an inverter); second index 0 ANSI, 1 IEC */
static const Symbol SYM[2][2] = {
    { { STEPS(NAND_ANSI), -28, -44, 16, 35, 0 },  { STEPS(NAND_IEC), -28, -44, 16, 35, "&" } },
    { { STEPS(NOT_ANSI), -16, -30, 0, 18, 0 },    { STEPS(NOT_IEC), -16, -30, 0, 18, "1" } },
};
