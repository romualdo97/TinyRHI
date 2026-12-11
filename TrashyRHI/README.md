# RHI + Vulkan studies 
This is an initial approximation to the RHI/Vulkan graphic backend in Unreal, the code it's a "manual fork" of real Unreal code. The code in this folder it's hard to mantain or extend and serves merely as a way to gain quick insight of how Unreal uses Vulkan.

A better approximation of this is being done in the TinyUnreal folder which properly forks and strips down relevant Core module constructs like the MallocBinned2 allocator and concurrency abstractions.