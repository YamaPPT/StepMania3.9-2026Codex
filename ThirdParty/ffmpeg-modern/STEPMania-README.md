# FFmpeg 7.1 Win32 shared libraries

This directory contains the Win32 LGPL shared build published by
`defisym/FFmpeg-Builds-Win32`:

- Package: `ffmpeg-n7.1-latest-win32-lgpl-shared-7.1.zip`
- Retrieved: 2026-08-02
- SHA-256: `ba1946b2983d42453fdb4e49cdf842bcf37810278c97a930984e86792a52cb79`
- Source: https://github.com/defisym/FFmpeg-Builds-Win32/releases/latest
- Upstream source: https://github.com/FFmpeg/FFmpeg

`LICENSE.txt` is the license file distributed with the binary package.  The
game dynamically links the FFmpeg DLLs.  The `*-modern.lib` files are renamed
copies of the MSVC import libraries; renaming avoids collisions with the legacy
StepMania FFmpeg import libraries that remain in the same executable.

Only `avcodec`, `avformat`, `avutil`, `swscale`, and the `swresample` runtime
dependency are copied beside the game executable by MSBuild.
