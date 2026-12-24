# Third-Party Licenses and Upstream Source Provenance

This repository (`narabox-wincompat-ci`) contains CI workflow definitions, minimal build configurations, patches, and an MIT-licensed Android SysV shared memory IPC client (`src/android_sysvshm/`) for building the ARM64 Android Bionic runtime layers of `com.narabox.wincompat`.

All upstream components are built cleanly from pinned open-source revisions (40-character Git commit SHAs or SHA-256 verified release tarballs). Zero GPL-3.0 components and zero opaque binary rootfs archives are included.

## Repository-Authored Scaffolding

- Workflows, configs, patches authored in this repository, and `src/android_sysvshm/`: MIT License.

## Pinned Upstream Components (Wave 1)

| Component | Upstream Repository / Source | Pinned Version / Tag | Exact 40-char Commit SHA or Tarball SHA-256 | License |
| :--- | :--- | :--- | :--- | :--- |
| PanVK-kbase Android Patch Series | `https://github.com/zenithblue-oss/panvk-kbase-android` | `panvk-kbase-v26.3.1` | `3c82008657f3edd44cc5fbed4c2f80f8a29c90fc` | MIT (scaffolding/kmod) + `GPL-2.0 WITH Linux-syscall-note` (Arm kbase UAPI headers) |
| Mesa (PanVK base) | `https://gitlab.freedesktop.org/mesa/mesa` | `26.3.0-devel` | `5a07217f034b3e50d8c7c7794f97a2df1742613b` | MIT / X11 |
| Khronos Vulkan-Headers | `https://github.com/KhronosGroup/Vulkan-Headers` | `vulkan-sdk-1.4.363.0` | `6802bb4733b63ed5efd3adb308a6c885ef180ea1` | Apache-2.0 OR MIT |
| Khronos Vulkan-Loader | `https://github.com/KhronosGroup/Vulkan-Loader` | `vulkan-sdk-1.4.363.0` | `fa218055ff4948b159f31d43f800c808a13d51df` | Apache-2.0 |
| alsa-lib | `https://www.alsa-project.org/files/pub/lib/alsa-lib-1.2.16.1.tar.bz2` | `1.2.16.1` | `f740db7f488255944ffd4428416ee3390a96742856916433df468c281436480e` | LGPL-2.1-or-later |
| ALSA AAudio IOPlug (`pcm_aaudio.c`) | `https://github.com/zenithblue-oss/panvk-kbase-android` (`apps/panvk-launcher/runtimes/audio/pcm_aaudio.c`) | `panvk-kbase-v26.3.1` | Commit `3c82008657f3edd44cc5fbed4c2f80f8a29c90fc`, file SHA-256 `f02612363f4029e5d733ba83cf259d4c2504da90aa9ee41a80604352eaab082c` | LGPL-2.1-or-later |
| xorg-util-macros | `https://gitlab.freedesktop.org/xorg/util/macros` | `util-macros-1.20.2` | `a9d71e3fd8e6758b70be31c586921bbbcd2a8449` | MIT |
| xorgproto | `https://gitlab.freedesktop.org/xorg/proto/xorgproto` | `xorgproto-2024.1` | `67469711055522b8adb2d795b01e7ba98cb8816c` | MIT |
| xcb-proto | `https://gitlab.freedesktop.org/xorg/proto/xcbproto` | `xcb-proto-1.17.0` | `77d7fc04da729ddc5ed4aacf30253726fac24dca` | MIT |
| xtrans | `https://gitlab.freedesktop.org/xorg/lib/libxtrans` | `xtrans-1.5.2` | `0dc46e7ed5bdd876467f9dbb314ba6b8094e541b` | MIT |
| libXau | `https://gitlab.freedesktop.org/xorg/lib/libxau` | `libXau-1.0.12` | `a9c65683e68b3a4349afee5d7673b393fb924d2e` | MIT |
| libxcb | `https://gitlab.freedesktop.org/xorg/lib/libxcb` | `libxcb-1.17.0` | `622152ee42a310876f10602601206954b8d0613e` | MIT |
| libxshmfence | `https://gitlab.freedesktop.org/xorg/lib/libxshmfence` | `libxshmfence-1.3.3` | `89f064748554e11832a3ec783945e1f4c7fe846e` | HPND / MIT |
| libX11 | `https://gitlab.freedesktop.org/xorg/lib/libx11` | `libX11-1.8.12` | `59917d28a3c41ad22d6fc52e323cafe2cdd596d5` | MIT |
| libXext | `https://gitlab.freedesktop.org/xorg/lib/libxext` | `libXext-1.3.6` | `3826a58d190c2d8093d3586cb33867668cbb4553` | MIT |
| libXfixes | `https://gitlab.freedesktop.org/xorg/lib/libxfixes` | `libXfixes-6.0.1` | `c1cab28e27dd1c5a81394965248b57e490ccf2ca` | MIT |
| libXrender | `https://gitlab.freedesktop.org/xorg/lib/libxrender` | `libXrender-0.9.12` | `46e12ff9e8e4d3f0313a2f097df93dbfdc14f92f` | MIT |
| libXrandr | `https://gitlab.freedesktop.org/xorg/lib/libxrandr` | `libXrandr-1.5.4` | `512bf0b15b5597c721ff8c61083616ca9040fa72` | MIT |
| libXcursor | `https://gitlab.freedesktop.org/xorg/lib/libxcursor` | `libXcursor-1.2.3` | `8ae6cf61b18ecddf26f72a07bbfbd1ea9f022c36` | MIT |
| libXi | `https://gitlab.freedesktop.org/xorg/lib/libxi` | `libXi-1.8.2` | `3c2d5aedd7708c75710b39268631762de904c304` | MIT |
| libXcomposite | `https://gitlab.freedesktop.org/xorg/lib/libxcomposite` | `libXcomposite-0.4.6` | `cecff847395deb553b6331f31776f9cbfc809add` | MIT |
| libXxf86vm | `https://gitlab.freedesktop.org/xorg/lib/libxxf86vm` | `libXxf86vm-1.1.6` | `4f7497ee3b0deb0418ce48dcd862fd6c23e20064` | MIT |
| libdrm | `https://gitlab.freedesktop.org/mesa/drm` | `libdrm-2.4.125` | `76a1e97a9a7c29fa3035bb370d654791bdc23d90` | MIT |
| libexpat | `https://github.com/libexpat/libexpat` | `R_2_7_1` | `f9a3eeb3e09fbea04b1c451ffc422ab2f1e45744` | MIT |
| libpng | `https://github.com/pnggroup/libpng` | `v1.6.47` | `872555f4ba910252783af1507f9e7fe1653be252` | libpng License |
| FreeType | `https://gitlab.freedesktop.org/freetype/freetype` | `VER-2-13-3` | `42608f77f20749dd6ddc9e0536788eaad70ea4b5` | FreeType License (FTL) OR GPL-2.0-or-later |
| Fontconfig | `https://gitlab.freedesktop.org/fontconfig/fontconfig` | `2.16.0` | `127bb4dbfca7ba669eb40212ffcf24dd8f30351b` | MIT |
| FEX-Emu (FEXCore Windows DLLs) | `https://github.com/FEX-Emu/FEX` | `FEX-2609.1` | `9fbdc00bd6401aff3b32d79e78ff98b8a13e4dcf` | MIT |
| Box64 (Optional WoW64 DLL) | `https://github.com/ptitSeb/box64` | `master` (2026-10-07) | `2f47bdff3ae9b3b7fb462fea0579cd3e87551e75` | MIT |
| DXVK | `https://github.com/doitsujin/dxvk` | `v3.1.1` | `b1a1c99ab52b687cf950d62c88bc2fa316b41663` | Zlib |
| llvm-mingw (Build Toolchain Only) | `https://github.com/mstorsjo/llvm-mingw` | `20260922` | `bb7bb7654b33d5aa8712acb837c963b2e0c56352560c76105270a3268c665c21` | ISC / Apache-2.0 WITH LLVM-exception |

## Linux Kernel UAPI Note

Arm Mali `mali_kbase` kernel UAPI headers vendored inside `zenithblue-oss/panvk-kbase-android` remain licensed under `GPL-2.0 WITH Linux-syscall-note`. Under the Linux-syscall-note exception, userspace programs invoking kernel ioctls through those headers are not derived works of the Linux kernel.

## LGPL-2.1 Corresponding Source Notice

For all LGPL-2.1-or-later components (`alsa-lib` and `pcm_aaudio.c`), complete corresponding source code is available at the exact upstream repositories, revisions, and checksums listed above.
