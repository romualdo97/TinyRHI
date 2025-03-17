# TrashyVulkanRHI

TrashyVulkanRHI is a self-contained project that Displays a window and render an image on it,
Vulkan part of the equation is a cropped clone of the Unreal VulkanRHI backend ported to C++ standard library.

## Windowing

Uses Win32 API to create a really simple window, code 
is structured similarly to Unreal at `Unreal\ Source\ Runtime\ ApplicationCore\ Public\ GenericPlatform`

Event handling is structured as in GLFW, this is, registering a callback that gets called when certain window event happens.

To avoid having to [allocate a console](https://learn.microsoft.com/en-us/windows/console/console-functions), the application uses the standard `main` function instead of the Microsoft Windows specific entry point for
windowed application `WinMain`.

## Vulkan

Vulkan code is VulkanRHI without any Memory Manager, Descriptor Manager, Pipeline manager, just the bare-minimum to submit commands,
load extensions, acquire images to display on a surface, no multi-thread is involved.

This code was intentionally simplified for learning purposes, the "custom" code is at `VulkanRHI\ Private\ Utils\` which acts as a simple and hacky "client"
responsible for creating a pipeline, textures, buffers and descriptors in a hopefully simple but not following the "Unreal way".

We won't add new features into TrashyVulkanRHI as it serves as a milestone on the learning process, and also because the "custom" code
is structured in a hard to extend/maintain way, going forward we'll align 100% to Unreal VulkanRHI, in such a way that the code
using the Vulkan Backend is defined in a separated project.

## Dependencies

- VulkanSDK
- STB Image
