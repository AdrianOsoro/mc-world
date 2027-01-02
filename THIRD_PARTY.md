# What is not ours

Everything in this repository, or needed to build it, that other people made. A test (`engine_third_party`) compares the files and versions with this list,
so whoever adds or updates something has to write it down here. Nothing is added without the owner's consent.

## In the repository

Unchanged copies, each with its licence beside it.

| What | Version | Licence | Where | For what | In a finished game |
|---|---|---|---|---|---|
| [FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR) | 1.20210629 | MIT | `engine/card/fsr1` | enlarges a picture drawn with fewer pixels | yes |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.1 | MIT | `engine/panel/imgui` | developers' panels | no, only tools link it |
| [cgltf](https://github.com/jkuhlmann/cgltf) | 1.15 | MIT | `engine/tools/convert/cgltf` | the converter reads glTF 2.0 | no |
| [stb_image](https://github.com/nothings/stb) | 2.34 | MIT or public domain | `engine/tools/convert/stb` | the converter reads PNG and JPEG | no |

MIT asks that its text goes along with every copy, so a game made with the engine has to carry `engine/card/fsr1/license.txt`.

## Fetched to build

`scripts/engine-packages.txt` pins the exact packages by their SHA-256; `scripts/get-engine-packages.sh` unpacks them in `build/packages`.

| What | Version | Licence | For what | In a finished game |
|---|---|---|---|---|
| [SDL3](https://libsdl.org) | 3.4.22 | Zlib; parts of it MIT, Apache 2.0 or public domain | window, input, sound and the way to the graphics card | yes, as a library beside it |
| [glslc](https://github.com/google/shaderc) | 2026.4 | Apache 2.0 | turns shaders into SPIR-V while building | no |
| [Vulkan validation layers](https://github.com/KhronosGroup/Vulkan-ValidationLayers) | 1.4.363.0 | Apache 2.0 | checks in debug builds | no |
| [Vulkan utility libraries](https://github.com/KhronosGroup/Vulkan-Utility-Libraries) | 1.4.363.0 | Apache 2.0 | needed by the checks | no |

## The tools that build it

GitHub builds with exactly these: the compiler's image by its SHA-256, clang-tidy and ccache too, and the rest from Debian's archive as it was on 30 December 2026 (`.github/workflows/engine.yml`, `scripts/get-build-tools.sh`).
The job `renderer` is the exception. The pinned glslc needs Fedora's C library, so it builds in Fedora 45's image, also named by its SHA-256, with the compiler (GCC 16.2.1), CMake (4.3.0), Ninja (1.13.2) and ccache (4.13.6) of Fedora's release, which stay as they are (`scripts/get-renderer-tools.sh`).
On your own computer newer ones do as well.

| What | On GitHub | Licence |
|---|---|---|
| GCC, with its C++ library | 16.2.0 | GPL 3 with the runtime library exception, which leaves programs built with it free |
| CMake | 3.31.6 | BSD 3-Clause |
| Ninja | 1.12.1 | Apache 2.0 |
| [ccache](https://ccache.dev), which keeps what was compiled for the next run | 4.13.6 | GPL 3 |
| [clang-tidy](https://pypi.org/project/clang-tidy/), which only looks through the code: `scripts/tidy.sh` | 23.1.6 | Apache 2.0 with the LLVM exceptions |
| zlib, only for the test world's files: `engine/adapter` and `src` | 1.3.1 | Zlib |

## Data

| What | Licence | Where from |
|---|---|---|
| The lab's people and how they walk | CC0, and CC BY 4.0 for the walks | [engine/tools/lab/people/CREDITS.md](engine/tools/lab/people/CREDITS.md) |
| The test world: Melbourne's map and heights | ODbL, CC BY 4.0 and others | [README.md](README.md#where-the-test-worlds-data-comes-from) |

The cars are our own (`scripts/cars`). Their shapes follow real ones; no maker's name, badge or model is in here.
