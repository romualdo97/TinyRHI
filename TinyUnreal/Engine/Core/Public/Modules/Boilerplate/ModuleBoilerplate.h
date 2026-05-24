#pragma once
#include <new>
#include "HAL/TinyUnrealMemory.h"

// unreal: Disable the replacement new/delete when running the Clang static analyzer, due to false positives in 15.0.x:
// https://github.com/llvm/llvm-project/issues/58820
// For AutoRTFM when FORCE_ANSI_ALLOCATOR is specified we still need to re-route operator new/delete (to deal
// with transactionalization of memory allocation). Address sanitizer will still work even with this re-routing
// because we point the underlying FMemory allocator at ansi malloc/free, which ASan still hijacks for its
// purposes.
//
// romu: We ignore all the considerations above, we just want to override the operator
// https://en.cppreference.com/cpp/language/noexcept_spec
// noexcept specifier
//	noexcept							(1)
//	noexcept(expression)				(2)
//	throw()								(3)(deprecated in C++ 17)(removed in C++ 20)
// 1) Same as noexcept(true)
// 2) If expression evaluates to true, the function is declared not to throw any exceptions. A ( following noexcept is always a part of this form (it can never start an initializer).
// 3) Same as noexcept(true) (see dynamic exception specification for its semantics before C++17)
#if !FORCE_ANSI_ALLOCATOR
static_assert(
	__STDCPP_DEFAULT_NEW_ALIGNMENT__ <= 16,
	"Expecting 16-byte default operator new alignment - alignments > 16 may have bloat");
#define REPLACEMENT_OPERATOR_NEW_AND_DELETE \
	void* operator new	  (size_t Size)						   													  				{ return FMemory::Malloc( Size ? Size : 1, __STDCPP_DEFAULT_NEW_ALIGNMENT__ ); } \
	void* operator new[]  (size_t Size 						                                                    )	  			{ return FMemory::Malloc( Size ? Size : 1, __STDCPP_DEFAULT_NEW_ALIGNMENT__ ); } \
	void* operator new    (size_t Size,						                               const std::nothrow_t&)	  noexcept	{ return FMemory::Malloc( Size ? Size : 1, __STDCPP_DEFAULT_NEW_ALIGNMENT__ ); } \
	void* operator new[]  (size_t Size,						                               const std::nothrow_t&)	  noexcept	{ return FMemory::Malloc( Size ? Size : 1, __STDCPP_DEFAULT_NEW_ALIGNMENT__ ); } \
	void* operator new    (size_t Size,						   std::align_val_t Alignment                       )	  			{ return FMemory::Malloc( Size ? Size : 1, (std::size_t)Alignment ); } \
	void* operator new[]  (size_t Size,						   std::align_val_t Alignment                       )	  			{ return FMemory::Malloc( Size ? Size : 1, (std::size_t)Alignment ); } \
	void* operator new    (size_t Size,						   std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ return FMemory::Malloc( Size ? Size : 1, (std::size_t)Alignment ); } \
	void* operator new[]  (size_t Size,						   std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ return FMemory::Malloc( Size ? Size : 1, (std::size_t)Alignment ); } \
	void operator delete  (void* Ptr                                                                            )	 			{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr                                                                            )	 			{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,                                                      const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,                                                      const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,             size_t Size                                                   )	 			{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,             size_t Size                                                   )	 			{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,             size_t Size,                             const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,             size_t Size,                             const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,                          std::align_val_t Alignment                       )	 			{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,                          std::align_val_t Alignment                       )	 			{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,                          std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,                          std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,             size_t Size, std::align_val_t Alignment                       )	 			{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,             size_t Size, std::align_val_t Alignment                       )	 			{ FMemory::Free( Ptr ); } \
	void operator delete  (void* Ptr,             size_t Size, std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); } \
	void operator delete[](void* Ptr,             size_t Size, std::align_val_t Alignment, const std::nothrow_t&)	  noexcept	{ FMemory::Free( Ptr ); }
#else
	#define REPLACEMENT_OPERATOR_NEW_AND_DELETE
#endif
