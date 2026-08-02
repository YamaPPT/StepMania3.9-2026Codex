# Building StepMania 3.9 (YHANIKI)

## Supported build environment

- Windows 10 or 11
- Visual Studio 2022 with **Desktop development with C++**
- MSVC v143 x86/x64 build tools
- Windows 10 or 11 SDK
- 32-bit (`x86`) target

The project intentionally uses C++14 and currently produces a 32-bit executable.

## Build from Visual Studio

Open `src/SM-YHANIKI.sln`, select `Release` and `x86`, then choose **Build Solution**.

## Build from the command line

Run this from a Developer PowerShell or a regular PowerShell installation with Visual Studio Community 2022 in its default location:

```powershell
& 'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe' `
  '.\src\SM-YHANIKI.sln' `
  /m /t:Rebuild /p:Configuration=Release /p:Platform=x86
```

The executable is written to `Program/StepMania.exe`. The `Program` directory is ignored by Git because it is build output and is also the expected location for runtime assets.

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
- Modern MP4/WebM/MKV playback uses the bundled FFmpeg 7.1 Win32 LGPL shared SDK. MSBuild copies the required versioned DLLs into `Program`. The original FFmpeg 0.4.9 backend remains linked as a compatibility fallback for legacy AVI/MPEG files.

## Runtime assets

A successful compile does not provide a complete playable installation. The compatible YHANIKI `Data`, `Themes`, `NoteSkins`, and other runtime asset directories must be placed beside the executable under the project root. The original README notes that the stock StepMania 3.9 asset pack is not compatible with this fork.
