# Third-party notices

The Anytone CPS Plus application code in this package is distributed under the MIT License; see
`LICENSE`. The package also contains redistributable libraries supplied by the build toolchain.
They are listed here for transparency. Full license texts are in `licenses\`.

| Component | Files | License / source |
|---|---|---|
| Qt 6.12.0 (Core, Gui, Widgets, SerialPort, Multimedia, Network, Svg and plugins) | `Qt6*.dll`, `platforms\`, `styles\`, `tls\`, `iconengines\`, `imageformats\`, `multimedia\`, `networkinformation\`, `generic\`, `translations\` | LGPL v3 (we use the LGPLv3 option, not GPLv3). Source: https://code.qt.io/cgit/qt/qtbase.git/ (tag `v6.12.0`). Texts: `licenses\LGPL-3.0.txt`, `licenses\GPL-3.0.txt` |
| MinGW / GCC runtime | `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` | GPL v3 with the GCC Runtime Library Exception 3.1. Source: https://gcc.gnu.org/. Texts: `licenses\GPL-3.0.txt`, `licenses\GCC-Runtime-Exception-3.1.txt` |
| FFmpeg libraries shipped with Qt Multimedia | `avcodec-63.dll`, `avformat-63.dll`, `avutil-61.dll`, `swresample-7.dll`, `swscale-10.dll` | LGPL v2.1 or later in the Qt build. Source: https://ffmpeg.org/. Text: `licenses\LGPL-2.1.txt` |
| Mesa software OpenGL fallback | `opengl32sw.dll` | MIT License. Source: https://docs.mesa3d.org/license.html. Text: `licenses\Mesa-MIT.txt` |
| Microsoft Direct3D compiler | `D3Dcompiler_47.dll` | Redistributable component of the Windows SDK; no separate source offer applies. |

**Written offer for LGPL components.** The corresponding source for the LGPL components is
available from the upstream URLs above, including the exact Qt `v6.12.0` tag. Alternatively,
for at least three years from distribution, contact the distributor of this package (the person
who gave you the ZIP) with your postal address and a request for the source; a copy will be
provided on request for no more than the reasonable cost of physical media.

No OpenSSL binaries are bundled: the HTTPS fetch feature uses the Windows SChannel TLS backend
(`tls\qschannelbackend.dll`).
