# Bundled license texts

These files are copied into the portable package by `package.ps1` so that the
redistributed runtime DLLs are accompanied by their license terms.

| File | Component | Upstream source |
|---|---|---|
| `GPL-3.0.txt` | GPLv3 for GCC runtime libraries and the base of LGPLv3 | https://www.gnu.org/licenses/gpl-3.0.txt |
| `LGPL-3.0.txt` | Qt 6.12.0 and plugins, used under LGPLv3 | https://www.gnu.org/licenses/lgpl-3.0.txt |
| `LGPL-2.1.txt` | FFmpeg DLLs shipped with Qt Multimedia | https://www.gnu.org/licenses/old-licenses/lgpl-2.1.txt |
| `GCC-Runtime-Exception-3.1.txt` | Exception applied to libgcc/libstdc++/winpthread | https://raw.githubusercontent.com/gcc-mirror/gcc/master/COPYING.RUNTIME |
| `Mesa-MIT.txt` | `opengl32sw.dll` software OpenGL fallback | https://docs.mesa3d.org/license.html |

`D3Dcompiler_47.dll` is a Windows SDK redistributable and is not accompanied by
a separate source package. See `../THIRD_PARTY_NOTICES.md` for the written offer
for LGPL components.
