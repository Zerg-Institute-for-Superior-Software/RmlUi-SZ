#pragma once

#include "../../../Include/RmlUi/Core/Header.h"
#include "../../../Include/RmlUi/Core/Types.h"
#include <cstdint>

namespace Rml {

struct FontAtlasRect {
	int page_index = -1;
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	int shelf_index = -1;
	int padded_x = 0;
	int padded_width = 0;

	bool IsValid() const noexcept { return page_index >= 0 && width > 0 && height > 0; }
};

/**
    Incremental multi-page shelf texture atlas allocator with best-fit shelf selection,
    adaptive power-of-two page growth, strict 64-bit overflow protection, and free-span
    coalescing on removal.
 */
class RMLUICORE_API FontAtlasShelfAllocator {
public:
	static constexpr int AbsoluteMaxPageDimension = 4096;
	static constexpr uint64_t MaxPageBytes = uint64_t(AbsoluteMaxPageDimension) * uint64_t(AbsoluteMaxPageDimension) * 4u;

	explicit FontAtlasShelfAllocator(int initial_page_size = 256, int max_page_size = 1024, int padding = 1);

	/// Allocates a slot for a rectangle of size (width, height) pixels.
	/// @param[in] width Rectangle width in pixels (must be > 0).
	/// @param[in] height Rectangle height in pixels (must be > 0).
	/// @param[in] estimated_remaining_area Optional hint of total remaining glyph area (px^2) when opening a new page.
	/// @return Valid FontAtlasRect on success, or invalid rect (IsValid() == false) if width/height <= 0 or exceeds limits.
	FontAtlasRect Allocate(int width, int height, int64_t estimated_remaining_area = 0);

	/// Frees a previously allocated rectangle, coalescing adjacent free horizontal spans on its shelf
	/// and reclaiming empty top shelves / empty pages for reuse.
	bool Free(const FontAtlasRect& rect);

	/// Clears all pages and allocations.
	void Clear();

	int GetNumPages() const noexcept;
	Vector2i GetPageDimensions(int page_index) const noexcept;
	int GetPageLiveAllocations(int page_index) const noexcept;
	int GetPadding() const noexcept { return padding; }

	/// Computes the RGBA8 byte size of a page, returning 0 on invalid index or overflow.
	static uint64_t ComputePageByteSize(Vector2i dimensions) noexcept;

private:
	struct FreeSpan {
		int x = 0;
		int width = 0;
	};

	struct Shelf {
		int y = 0;
		int height = 0;
		int used_width = 0;
		int live_allocations = 0;
		Vector<FreeSpan> free_spans;
	};

	struct Page {
		Vector2i dimensions = {0, 0};
		int used_height = 0;
		int live_allocations = 0;
		Vector<Shelf> shelves;
	};

	struct ShelfCandidate {
		int page_index = -1;
		int shelf_index = -1;
		int free_span_index = -1;
		int waste = 0;
	};

	bool FindBestShelf(int padded_w, int padded_h, bool strict_slack, ShelfCandidate& out_candidate) const;
	FontAtlasRect PlaceInShelf(int page_index, int shelf_index, int free_span_index, int width, int height, int padded_w);
	int OpenNewShelfInExistingPage(int padded_w, int padded_h);
	int CreatePage(int min_required_dim, int64_t estimated_remaining_area);
	int ChooseNextPageSize(int min_required_dim, int64_t estimated_remaining_area) const;

	int initial_page_size = 256;
	int max_page_size = 1024;
	int padding = 1;
	Vector<Page> pages;
};

} // namespace Rml
