# Milestone 5: Win32 and x64 side-by-side

## Compatibility contract

- Win32 remains the stable build and continues to produce `Program/StepMania.exe`.
- x64 is an independent build and produces `Program-x64/StepMania64.exe`.
- Architecture-specific object files, libraries, DLLs and PDBs must never share an output directory.
- Songs, themes and user-facing game data remain architecture-neutral.

## Initial dependency audit

| Component | Current state | x64 action |
| --- | --- | --- |
| StepMania application | Win32 only before this milestone | Added isolated `Release|x64` baseline |
| Lua 5.0 | Locally rebuilt static Win32 libraries | Added x64 library configurations; pointer-width warnings require review |
| SDL 1.2.6 | Locally rebuilt legacy library | Added isolated x64 output; legacy Win32 assumptions require fixes |
| Modern FFmpeg | Win32 import/runtime DLL set | Obtain a matching x64 DLL set; Win32 DLL copy is disabled for x64 |
| DirectX 8 / DirectShow base classes | Legacy Win32 libraries | Replace, rebuild, or conditionally disable incompatible paths |
| Vorbis/Ogg, JPEG, PNG, zlib, libmad, libresample | Prebuilt Win32 static libraries | Rebuild each library for x64 into architecture-specific directories |
| DDK helper libraries | Legacy prebuilt libraries | Prefer current Windows SDK equivalents where available |
| Discord RPC | Source-integrated | Compile as part of x64 and verify pointer-sized callbacks |

## First build gate

The x64 configuration is intentionally an audit target, not yet a distributable build. A successful x64 executable is not allowed to reuse or copy Win32 DLLs.

### Gate result

- The complete StepMania application source now compiles as `Release|x64`.
- Win64 register context, dialog callbacks, DirectShow event values, byte swaps and legacy inline assembly have architecture-safe paths.
- The first complete link reaches `LNK1120` with 194 unresolved external symbols.
- The remaining failures are dependency/link integration work rather than C/C++ compile failures.

### Link dependency groups

1. SDL 1.2 core runtime (the current x64 project only builds SDLmain).
2. Lua 5.0 x64 libraries and architecture-specific library selection.
3. libmad, Vorbis/Ogg, libresample and JPEG x64 builds.
4. DirectShow base classes and UUID symbols.
5. Windows SDK `dbghelp`, `setupapi` and `hid` libraries instead of the legacy x86 DDK copies.

The next gate is an x64 dependency directory whose libraries are selected only by `Release|x64`, while Win32 keeps its current libraries unchanged.

### Dependency integration progress

- x64 now links the Windows SDK versions of `dbghelp`, `setupapi` and `hid`; Win32 retains the legacy paths.
- Lua 5.0 x64 static libraries are built and selected only for `_WIN64`.
- The unresolved-symbol count dropped from 194 to 162.
- The remaining SDL project inherited from the old Visual C 6 workspace is only a five-source compatibility project; a complete SDL 1.2 x64 core project must be reconstructed from `VisualC/SDL/SDL.DSP`.
- A new `SDL-x64.vcxproj` now reconstructs the complete Windows SDL 1.2 core from the legacy DSP source list.
- SDL x64 uses portable stretch code and pointer-sized Win32 window/class APIs; its static library builds successfully.
- StepMania now selects the x64 SDL and SDLmain libraries only under `_WIN64`.
- After SDL integration, the unresolved-symbol count dropped again from 162 to 131.
- The x64 build excludes the legacy DirectShow renderer and old FFmpeg ABI; Win32 keeps both compatibility paths.
- On x64, modern FFmpeg is allowed to open AVI/MPEG as well as MP4 and other modern containers.
- Removing those legacy x86-only video dependencies reduced the x64 link remainder from 131 to 47 symbols.
- Dedicated x64 static-library projects now build libmad and libresample from the bundled sources.
- libmad uses portable 64-bit fixed-point multiplication on Win64 while preserving the x86 assembly path.
- MP3 and high-quality resampling link successfully; only 22 Vorbis/Ogg and JPEG symbols remain.
- Official historical source releases matching the existing ABI were added for libogg 1.1.3, libvorbis 1.1.2 and IJG JPEG 6b.
- Dedicated x64 static-library projects now build Ogg, Vorbis, Vorbisfile and JPEG without changing the Win32 library selection.
- Vorbis uses its portable C conversion path on Win64 because MSVC x64 does not support the legacy inline x87 assembly.
- All remaining link symbols are resolved and `Program-x64/StepMania64.exe` is produced successfully.
- PE header verification reports machine `8664 (x64)`.
- A subsequent `Release|Win32` build also succeeds and continues to produce `Program/StepMania.exe`.

### Current runtime gate

The executable build gate is complete. A matching BtbN FFmpeg 7.1 Win64 shared DLL set is kept in a separate architecture-specific directory; the existing Win32 FFmpeg DLLs are never loaded by `StepMania64.exe`.

### Runtime validation

- `StepMania/Program/StepMania.exe` remains the Win32 build with Win32 FFmpeg DLLs.
- `StepMania/Program-x64/StepMania64.exe` is the x64 build with Win64 FFmpeg DLLs.
- The x64 executable starts successfully with the existing shared Songs, Themes and Data directories.
- Song selection works normally.
- MP3 and Ogg/Vorbis audio playback works normally.
- MP4 and AV1 video opening, decoding and playback work normally.
- The first interactive x64 gameplay test completed without a reported crash or playback fault.

The next gate is reproducible dual-architecture solution builds and release packaging, followed by longer gameplay and device-change regression testing.

## Dual-architecture release layout

- `Build-Release.cmd` launches `Build-Release.ps1` without requiring a permanent PowerShell execution-policy change, then builds `Release|x86` and `Release|x64` from the solution.
- All x64 source-built dependencies are represented in `StepMania3.9-2026Codex.sln` and run only for the x64 configuration.
- The script validates PE machine values for both executables and every required FFmpeg DLL before deployment.
- Win32 is deployed to `StepMania/Program`; x64 is deployed to `StepMania/Program-x64`.
- Both executables share the same game content and configuration root without sharing architecture-specific DLL directories.

### Release gate result

- A full `Release|x86` plus `Release|x64` solution build completed successfully.
- The release script validated `014C (x86)` and `8664 (x64)` PE machine values before deployment.
- Both playable directories were deployed without overwriting or mixing their architecture-specific FFmpeg DLLs.
- Milestone 5 dual-architecture release engineering is complete; remaining work is extended regression testing and optional installer/launcher UX.
