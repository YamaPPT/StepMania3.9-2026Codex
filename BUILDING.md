# Building StepMania3.9(2026Codex版) 0.1

## Supported build environment

- Windows 10 or 11
- Visual Studio 2022 with **Desktop development with C++**
- MSVC v143 x86/x64 build tools
- Windows 10 or 11 SDK
- 32-bit (`x86`) and 64-bit (`x64`) targets

The project intentionally uses C++14 and produces independent Win32 and x64 executables.

## Build from Visual Studio

Open `src/StepMania3.9-2026Codex.sln`, select either `Release|x86` or `Release|x64`, then choose **Build Solution**. All source-built x64 dependencies are included in the solution and are built only by the x64 configuration.

## Build from the command line

Run `Build-Release.cmd` from the repository root to build, validate and deploy both architectures. The launcher does not permanently change the system PowerShell execution policy.

```bat
Build-Release.cmd
```

The script verifies the PE architecture of both executables and all required FFmpeg DLLs before deployment. Build outputs and playable runtime paths are:

| Architecture | Build output | Playable deployment |
| --- | --- | --- |
| Win32 | `Program/StepMania.exe` | `StepMania/Program/StepMania.exe` |
| x64 | `Program-x64/StepMania64.exe` | `StepMania/Program-x64/StepMania64.exe` |

Use the executable for the architecture you want. Both deployments share the parent `StepMania` content and configuration directories, while their DLLs remain isolated.

## Dependency notes

The required legacy dependencies are stored in `ThirdParty` so a separate DirectX SDK or dependency download is not needed during the build.

- The StepMania v3.9 dependency set was restored from the official `v390release` archive referenced by the project README.
- libpng 1.2.59 and zlib 1.2.13 are compiled from source with the project. This avoids linking binaries built against the obsolete pre-UCRT Visual C++ runtime.
- Lua 5.0 and SDL 1.2.6 are built by projects already included in the solution.
- The Windows renderer is currently OpenGL-only. The removed Direct3D 8 SDK is not required.
- The non-VSync frame limiter defaults to 240 FPS. It can be changed to Unlimited or 480 FPS in Graphic Options; older themes that do not expose the row continue to use the saved or default value safely.
- `LogSkips` is disabled by default. When enabled, the log includes actual display refresh, frame-time jitter, OpenGL presentation time, focus transitions, and limiter state.
- The Windows input backend uses DirectInput 8 from the current Windows SDK.
- Discord Rich Presence uses Discord's archived `discord-rpc` source because the current Social SDK does not support this project's 32-bit Windows target. The bundled RPC code and RapidJSON dependency are built directly with the game.
- Modern MP4/WebM/MKV/AV1 playback uses architecture-specific FFmpeg 7.1 shared DLLs. MSBuild copies Win32 DLLs into `Program` and Win64 DLLs into `Program-x64`.
- Win32 retains the original FFmpeg 0.4.9 and DirectShow compatibility fallbacks for legacy AVI/MPEG files. x64 uses the modern FFmpeg backend for these containers because the old libraries are x86-only.

## Runtime assets

A successful compile does not provide a complete playable installation. The compatible 2026 Codex edition `Data`, `Themes`, `NoteSkins`, and other runtime asset directories must exist under `StepMania`, beside the `Program` and `Program-x64` directories. The original StepMania 3.9 asset pack may not be compatible with this fork.
