#pragma once
#include <cassert>

/** Allows inline friend declaration without forward-declaring TLazySingleton */
class FLazySingleton
{
protected:
	// Placement new: https://en.cppreference.com/cpp/language/new#Placement_new
	template<class T> static void Construct(void* Place)	{ ::new (Place) T; }
	template<class T> static void Destruct(T* Instance)		{ Instance->~T(); }
};

/**
 * Lazy singleton that can be torn down explicitly
 * 
 * Defining DISABLE_LAZY_SINGLETON_DESTRUCTION stops automatic static destruction
 * and will instead leak singletons that have not been explicitly torn down.
 * This helps prevent shutdown crashes and deadlocks in quick exit scenarios
 * such as ExitProcess() on Windows.
 *
 * T must be default constructible.
 *
 * Example use case:
 *
 * struct FOo
 * 	{
 * 	static FOo& Get();
 * 	static void TearDown();
 * 
 * 	// If default constructor is private
 * 	friend class FLazySingleton;
 * };
 * 
 * // Only include in .cpp and do *not* inline Get() and TearDown()
 * #include "Misc/LazySingleton.h"
 * 
 * FOo& FOo::Get()
 * {
 * 	return TLazySingleton<FOo>::Get();
 * }
 * 
 * void FOo::TearDown()
 * {
 * 	TLazySingleton<FOo>::TearDown();
 * }
 */
template<class T>
class TLazySingleton final : public FLazySingleton
{
public:
	/**
	* Creates singleton once on first call.
	* Thread-safe w.r.t. other Get() calls.
	* Do not call after TearDown(). 
	*/
	static T& Get()
	{
		return GetLazy(Construct<T>).GetValue();
	}

	/** Destroys singleton. No thread must access the singleton during or after this call. */
	static void TearDown()
	{
		// romu: Use GetLazy to avoid the case of a concurrent Creation/Destruction 
		GetLazy(nullptr).Reset();
	}

	/** Get or create singleton unless it's torn down */
	static T* TryGet()
	{
		return GetLazy(Construct<T>).TryGetValue();
	}

private:
	alignas(T) char Data[sizeof(T)]; // Memory region where the singleton "will live"
	T* Ptr; // Pointer to Data but re-interpreted

	static TLazySingleton& GetLazy(void(*Constructor)(void*))
	{
		// Lazy and thread safe initialization of the instance (as of C++ 11)
		static TLazySingleton Instance(Constructor);
		return Instance;
	}
	
	explicit TLazySingleton(void(*Constructor)(void*))
	{
		if (Constructor != nullptr)
		{
			Constructor(Data);
		}

		Ptr = Constructor != nullptr ? reinterpret_cast<T*>(Data) : nullptr;
	}

#if (!defined(DISABLE_LAZY_SINGLETON_DESTRUCTION) || !DISABLE_LAZY_SINGLETON_DESTRUCTION)
	~TLazySingleton()
	{
		Destruct(Ptr);
	}
#endif

	T* TryGetValue()
	{
		return Ptr;
	}

	T& GetValue()
	{
		assert(Ptr);
		return *Ptr;
	}

	void Reset()
	{
		if (Ptr)
		{
			Destruct(Ptr);
			Ptr = nullptr;
		}
	}
};