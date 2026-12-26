#pragma once

#include "ObserverPtr.h"
#include "Types.h"
#include <cstdint>
#include <utility>

namespace Rml {

/**
    Script pointer.

    Holds a unique, potentially-owning reference to an ObserverPtr-compatible object. It is meant to be
    held by a scripting environment to ensure safety and uniformity when an Element hierarchy acquires
    or releases ownership of the object. When releasing ownership, the object is immediately demoted to
    acting like an ObserverPtr.
 */
template <typename T>
class ScriptPtr {
public:
	static_assert(alignof(T) > 1 && alignof(Detail::ObserverPtrBlock) > 1,
		"ScriptPtr requires that alignof(T) and the ObserverPtrBlock must both be > 1");

	ScriptPtr() noexcept = default;

	explicit ScriptPtr(ElementPtr&& element) noexcept : ptr(element ? MakeOwnedPtr(element.release()) : nullptr) {}

	explicit ScriptPtr(T& value_in) noexcept : ptr(nullptr)
	{
		auto observer = value_in.GetObserverPtr();
		ptr = observer.block;
		observer.block = nullptr;
	}

	~ScriptPtr() noexcept { reset(); }

	// Move
	ScriptPtr(ScriptPtr&& other) noexcept : ptr(std::exchange(other.ptr, nullptr)) {}

	ScriptPtr& operator=(ScriptPtr&& other) noexcept
	{
		if (this != &other)
		{
			reset();
			ptr = std::exchange(other.ptr, nullptr);
		}
		return *this;
	}

	ScriptPtr& operator=(ElementPtr&& element) noexcept
	{
		if (IsOwner() && element && value_owned() == element.get())
		{
			element.release();
			return *this;
		}
		reset();
		ptr = element ? MakeOwnedPtr(element.release()) : nullptr;
		return *this;
	}

	// Copy
	ScriptPtr(const ScriptPtr&) = delete;
	ScriptPtr& operator=(const ScriptPtr&) = delete;

	// Returns true if we can dereference the pointer.
	explicit operator bool() const noexcept { return IsOwner() || (ptr != nullptr && block()->pointed_to_object != nullptr); }

	T* get() const noexcept { return IsOwner() ? value_owned() : value_observed(); }

	T* operator->() const noexcept { return get(); }

	T& operator*() const noexcept { return *get(); }

	// Comparison operators return true when they point to the same object, or they are both nullptr or expired.
	bool operator==(const T* other) const noexcept { return get() == other; }
	bool operator==(const ScriptPtr& other) const noexcept { return get() == other.get(); }

	/// Releases ownership of the underlying object and converts to observing the object.
	/// Returns nullptr if this ScriptPtr does not currently own the object.
	RMLUI_NODISCARD ElementPtr ReleaseElementPtr() noexcept
	{
		if (!IsOwner())
			return nullptr;
		T* payload = value_owned();
		auto observer = payload->GetObserverPtr();
		ptr = observer.block;
		observer.block = nullptr;
		return ElementPtr(payload);
	}

	/// Releases ownership of the underlying object and converts to observing the object.
	/// If the ScriptPtr does not currently own the object, unparents it from its parent node if attached.
	RMLUI_NODISCARD ElementPtr ReleaseFromParent() noexcept
	{
		if (IsOwner())
			return ReleaseElementPtr();

		T* elem = value_observed();
		if (!elem)
			return nullptr;

		Element* parent = elem->GetParentNode();
		if (!parent)
			return nullptr;

		return parent->RemoveChild(elem);
	}

	bool IsOwner() const noexcept { return (reinterpret_cast<uintptr_t>(ptr) & static_cast<uintptr_t>(1)) != 0; }

	void reset() noexcept
	{
		if (ptr && IsOwner())
		{
			T* owned = value_owned();
			ptr = nullptr;
			Releaser<T>{}(owned);
		}
		else if (ptr)
		{
			Detail::ObserverPtrBlock* obs_block = block();
			ptr = nullptr;
			obs_block->num_observers -= 1;
			Detail::DeallocateObserverPtrBlockIfEmpty(obs_block);
		}
	}

private:
	void* ptr = nullptr;

	Detail::ObserverPtrBlock* block() const noexcept { return reinterpret_cast<Detail::ObserverPtrBlock*>(ptr); }

	T* value_owned() const noexcept { return reinterpret_cast<T*>(reinterpret_cast<uintptr_t>(ptr) & ~static_cast<uintptr_t>(1)); }

	T* value_observed() const noexcept { return ptr ? reinterpret_cast<T*>(block()->pointed_to_object) : nullptr; }

	static void* MakeOwnedPtr(void* obj) noexcept
	{
		return obj ? reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(obj) | static_cast<uintptr_t>(1)) : nullptr;
	}
};

} // namespace Rml
