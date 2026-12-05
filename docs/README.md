# OtterVeX documentation

How to draw lines, shapes, triangles, strips and 3D wireframes on the Commander
X16 / OtterX with OtterVeX, the library in `../lib`.

| Read | When |
|---|---|
| [Getting started](getting-started.md) | You want a program on screen: setup, a first program, building. |
| [Concepts](concepts.md) | You want to understand the display, frames, batching, erasing, colors, coordinates and facing before relying on them. |
| [C guide](c-guide.md) | You are writing in C (cc65): the C interface, building, rules and performance. |
| [Reference](reference.md) | You need the exact inputs, limits and behavior of a routine or variable. |
| [Performance](performance.md) | You are budgeting a scene or choosing between routines. |
| [OBJ converter](obj-converter.md) | You want to import a polygon mesh as assembly data. |

The library is ca65 source for the 65C02, with a C interface for cc65. It needs the VERA FX hardware of the
X16 (developed and tested on emulator R49). The programs in `../demos` are worked examples:
`minimal.s` is the one the guide walks through; `sprites.s` draws into sprites;
`demos/c/` has C ports of three of them;
`main.s`, `strips.s`, `icosa.s` and `teapot.s` show 2D shapes and triangles,
strips, a perspective mesh and a larger mesh.
