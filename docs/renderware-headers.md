# RenderWare's public headers (src/RenderWare/include)

The game and its RenderWare (`src/RenderWare`, RenderWare 3.6 decompiled) include RenderWare's public headers by name:
`<rwcore.h>`, `<rpworld.h>`, `<rphanim.h>`... Until 2026-12-07 every build read them from the RenderWare 3.6 SDK in
`deps/` (the toolchain zip). sa_modern has its own since then, in `src/RenderWare/include`, so no build needs the SDK:

| Header | What's in it |
|---|---|
| `rwplcore.h` | the basic types, vectors, matrices, colours, lists, free lists, memory and string functions, streams, plugins, errors, the device and the engine's globals, the 2D immediate mode's calls |
| `rwcore.h` | cameras, frames, images, rasters, textures, the pipelines (p2), the 3D immediate mode, the palette quantiser, the D3D9 driver's API (and its inline device calls where `d3d9.h` came first) |
| `rpworld.h` | atomics, clumps, geometry, meshes, materials, lights, worlds and sectors, the D3D9 pipelines' resource entries and generated vertex shaders |
| `rpcriter.h`, `rpdbgerr.h` | the Criterion toolkit's plugin ids; `RWERROR`, with the including folder's `rpplugin.h` naming the plugin |
| `rphanim.h`, `rpskin.h`, `rpmatfx.h`, `rpuvanim.h`, `rpanisot.h` | the plugins' public parts (and the D3D9 skin and material effects pipelines' ids) |
| `rtanim.h`, `rtquat.h`, `rtslerp.h`, `rtdict.h`, `rtbmp.h`, `rtpng.h` | the toolkits' (`rtanim.h` with `RtAnimInterpolatorInfo`'s `animKeyFrameSize`, which the SDK's libraries and the game were built with) |

**Only what's used.** They declare what `src/` and `port/` use, with what that needs in turn (about 2,500 names of
the SDK's 4,900), not the whole API.

**Where their text comes from.** Nothing is copied from the SDK. Each function's prototype is the definition's in
`src/RenderWare` (or the port's renderer, for the few that only it defines); the types, enums and most macros are the
Android decompilation's reconstructed RWMBR headers (`../gtasa-android/src/RWMBR/SDK`, its migrated DWARF: the
project's allowed source), with PC's differences written in where RWMBR's 3.7 differs (`RwRaster`'s private flags and
original pixels, `RpGeometry` and `RpMeshHeader` with no driver buffers, `RpWorldSector`'s triangles, `RwCamera`
without a render frame, `RwVideoMode`'s refresh rate and format, `RwStringFunctions`' `strstr` and `strncmp`, the memory
functions' hints...); the D3D9 driver's types and macros, which RWMBR hasn't got, are written from `src/RenderWare`'s
D3D9 code. Which names a header has and which are macros is the SDK's layout, so that each unit includes what it did.

**How they were checked** (2026-12-07, locally, with the SDK that was in `deps/`; none of it committed):

- A program printing `sizeof` and `offsetof` of every struct and field the headers define, every enumerator and every
  integer macro, built once against these headers and once against the SDK's (i386 Linux): 1,722 values, the same
  but for `RtAnimInterpolatorInfo` (its `animKeyFrameSize`, on purpose) and a few fields named otherwise in the SDK.
- Every object of the Linux port's i386 build (`-O2`, 605 objects) built against both and compared, code, data and
  relocations: all the same but `rtslerp.c`'s `RtQuatSetupSlerpCache`, whose acos is the same fdlibm form written
  otherwise (its results checked equal over 35 million inputs).
- Every object of the clang-built 32-bit Windows exe (`-O2`, 470 units, D3D9 driver included) built against both:
  all the same but six whose x87 float-to-integer conversion (`RwInt32FromRealMacro`, `RwFastRealToUInt32`: the SDK's
  inline asm, truncating) is the C cast here, which truncates alike, and `rtslerp.c`.

A change to them should keep every platform building; a struct the original's data reads (a stream's chunk, the
game's own copies) must keep its 32-bit layout.
