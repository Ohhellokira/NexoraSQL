# NexoraSQL

A cross-platform SQLite database editor, built with SDL3, Vulkan, and Dear ImGui.

## Install

**Windows** (PowerShell):

```powershell
iwr https://raw.githubusercontent.com/Ohhellokira/NexoraSQL/main/install.ps1 | iex
```

**Linux**:

```sh
curl -fsSL https://raw.githubusercontent.com/Ohhellokira/NexoraSQL/main/install.sh | sh
```

Both pull the latest [release](https://github.com/Ohhellokira/NexoraSQL/releases/latest) binary for your platform. NexoraSQL checks for updates on startup and can apply them in place.

## Building from source

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Windows needs the MSVC toolchain; Linux needs Wayland/X11 dev headers and libcurl (`libwayland-dev`, `wayland-protocols`, `libxkbcommon-dev`, `libx11-dev`, `libcurl4-openssl-dev`, and friends — see `.github/workflows/release.yml` for the full list CI installs).
