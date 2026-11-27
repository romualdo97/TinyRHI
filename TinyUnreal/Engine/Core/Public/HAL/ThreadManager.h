#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include "Platform.h"

class FUtf8String;
class FRunnableThread;

/**
 * Manages runnables and runnable threads.
 */
class FThreadManager
{
	/** Critical section for ThreadList */
	std::mutex ThreadsCritical;

	/** Type representing a map of thread ids to RunnableThread pointers */
	using FThreads = std::map<uint32_t, FRunnableThread*>;

	/** List of thread objects to be ticked. */
	FThreads Threads;

	/** Helper variable for catching unexpected modification of the thread map/list. */
	bool bIsThreadListDirty = false;

public:

	FThreadManager();
	~FThreadManager();

	/**
	* Used internally to add a new thread object.
	*
	* @param ThreadId id of the thread being registered.
	* @param Thread thread object.
	* @see RemoveThread
	*/
	MODULE_API void AddThread(uint32_t ThreadId, FRunnableThread* Thread);

	/**
	* Used internally to remove thread object.
	*
	* @param Thread thread object to be removed.
	* @see AddThread
	*/
	MODULE_API void RemoveThread(FRunnableThread* Thread);

	/** Get the number of registered threads */
	[[nodiscard]] size_t NumThreads() const { return Threads.size(); }

	/** Ticks all fake threads and their runnable objects. */
	MODULE_API void Tick();

	// TODO: Investigate, seems relevant for debugging
	// PLATFORM_SUPPORTS_ALL_THREAD_BACKTRACES

	/**
	 * Returns the name of a thread given its TLS id
	 * @param ThreadId The thread id for which we want to query their name
	 */
	static const FUtf8String& GetThreadName(uint32_t ThreadId);

	/**
	 * Enumerate each thread.
	 * @param Func A function that receives the thread id and the actual runnable thread associated to that thread id.
	 */
	MODULE_API void ForEachThread(const std::function<void(uint32_t ThreadId, FRunnableThread* Thread)>& Func);

	/**
	 * Access to the singleton object.
	 *
	 * @return Thread manager object.
	 */
	static MODULE_API FThreadManager& Get();

private:
	[[nodiscard]] bool CheckThreadListSafeToContinueIteration() const;

	void OnThreadListModified();

	/** Returns internal name of a the thread given its TLS id */
	MODULE_API const FUtf8String& GetThreadNameInternal(uint32_t ThreadId);
};