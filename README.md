# TinyRHI

> **Disclaimer & Legal Notice:** This repository is an **independently maintained modified fork of Unreal Engine** (based on Unreal Engine 5.9). It is not affiliated with, endorsed by, or sponsored by Epic Games, Inc. All original Unreal Engine source files remain the property of Epic Games, Inc. and are governed by the [Unreal Engine End User License Agreement](./EULA.md).

A solo, manually stripped-down fork of Unreal Engine's **Core** and **RHI** (Render Hardware Interface) modules, built with **CMake** and **Clang** with zero third-party dependencies.

---

## About This Project

This project started as a personal learning sandbox to uncover how the engineers at Epic Games architect low-level systems and drive modern graphics APIs like **Vulkan** and **DirectX 12**, without having to wait on Unreal Build Tool (UBT) or compile millions of lines of editor and gameplay code just to test a small idea.

* **Built by hand, not generated:** The stripping, decoupling, and CMake build setup were done manually as a deep-dive learning exercise rather than relying heavily on AI code generation (started 3 years ago when AI was not that popular here, but will use more now that the code it's not the "thing that matters" anymore).
* **Fast iteration:** Stripping away UObject reflection, Unreal Header Tool (UHT), the editor, and high-level engine modules turns compile times from minutes into seconds.
* **Under-the-hood exploration:** Tracing how Unreal works in isolation naturally led down a rabbit hole of systems programming topics, including custom memory allocators, CPU cache behavior, lock-free concurrency, SIMD, and text encoding.

### Technical Notes & Deep Dives
Alongside the codebase, this repository serves as a companion to my technical notes on Unreal's core runtime internals, most notably how **`MallocBinned2`** manages memory pools, bins, and OS page allocations:
* Read the full breakdown on my blog: **[rawsourcecode.io](https://rawsourcecode.io)**

---

## Ambition & Long-Term Vision

For now, consider this repository my personal sandbox for studying how Epic Games uses Vulkan, D3D12, and low-level C++. Longer term, the lessons learned here are aimed at solving a real accessibility problem in game development:

* **Lowering the hardware barrier:** Modern game engines have become heavy enough that cheap, older, or underpowered PCs are effectively locked out of engine experimentation. An obsessively minimalist version of the engine, free of editor bloat and heavy subsystems, makes low-level graphics and engine programming accessible on modest hardware.
* **Ultra-minimalist, purpose-built forks:** Rather than being a copy-pasted remake wrapped in CMake, I see the architecture explored here evolving into a clean, lean fork capable of running lightweight tooling even on low-end or mobile devices.
* **AI- and context-friendly architecture:** A smaller, flatter, dependency-free codebase isn't just faster for humans and compilers to digest, it is also dramatically friendlier on context windows and token usage when building minimalist games with modern developer workflows, so I see a future where the knowledge developed here serves indie developer through a cool "just prompt it" interface as classical Editors windows seem to be too cumbersome today.

---

## Technical Overview

* **Included Modules:** Stripped subsets of `Core` and `RHI` (plus platform/graphics backends).
* **Excluded Systems:** No Editor, no `Engine` module, no `RenderCore` graph overhead, no `UObject` / reflection / `.generated.h`, and no third-party libraries.
* **Toolchain:** Built natively with **CMake** and **Clang** (C++20/C++23), relying only on system/OS graphics SDKs (Windows SDK / Vulkan SDK).
* **RHI Exploration (`Trashy*`):** For now, the RHI work lives under a `Trashy`-prefixed folder, an intentionally rough, hard-to-maintain, and hard-to-extend hack of `VulkanRHI` horribly hardcoded in Visual Studio. It exists purely to grasp the structural layout and call flow ASAP without pulling in `Core` or other major engine dependencies, the real project is the Tiny folder.

### Building

Consider running from CLion but if you love command-line:

```bash
# Configure with Clang and Ninja
cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++

# Build
cmake --build build