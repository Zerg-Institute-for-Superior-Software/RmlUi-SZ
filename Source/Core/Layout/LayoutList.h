#pragma once

#include "../../../Include/RmlUi/Core/Types.h"
#include <optional>
#include <utility>

namespace Rml {

// A single line of text usually needs one child, one line box and one fragment at each level.
// Store that first entry in its pooled owner, moving it into contiguous vector storage on growth.
template <typename T>
class LayoutList {
public:
	bool empty() const { return !single && multiple.empty(); }
	size_t size() const { return single ? 1 : multiple.size(); }

	T* begin() { return single ? &*single : multiple.data(); }
	const T* begin() const { return single ? &*single : multiple.data(); }
	T* end() { return begin() + size(); }
	const T* end() const { return begin() + size(); }

	T& operator[](size_t index) { return begin()[index]; }
	const T& operator[](size_t index) const { return begin()[index]; }
	T& back() { return single ? *single : multiple.back(); }
	const T& back() const { return single ? *single : multiple.back(); }

	void push_back(T&& item)
	{
		if (empty())
		{
			single.emplace(std::move(item));
			return;
		}
		if (single)
		{
			multiple.reserve(4);
			multiple.push_back(std::move(*single));
			single.reset();
		}
		multiple.push_back(std::move(item));
	}

	void resize_from_empty(size_t count)
	{
		RMLUI_ASSERT(empty());
		if (count == 1)
			// Clang with libstdc++ can cache a false default-constructibility result for nested types.
			single.emplace(T{});
		else
			multiple.resize(count);
	}

	void clear()
	{
		single.reset();
		multiple.clear();
	}

private:
	std::optional<T> single;
	Vector<T> multiple;
};

} // namespace Rml
