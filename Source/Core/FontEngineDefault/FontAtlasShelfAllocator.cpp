#include "FontAtlasShelfAllocator.h"
#include "../../../Include/RmlUi/Core/Math.h"
#include <algorithm>
#include <limits>

namespace Rml {

FontAtlasShelfAllocator::FontAtlasShelfAllocator(int in_initial_page_size, int in_max_page_size, int in_padding)
{
	padding = Math::Clamp(in_padding, 0, 16);
	max_page_size = Math::Clamp(Math::ToPowerOfTwo(Math::Max(in_max_page_size, 64)), 64, AbsoluteMaxPageDimension);
	initial_page_size = Math::Clamp(Math::ToPowerOfTwo(Math::Max(in_initial_page_size, 64)), 64, max_page_size);
}

uint64_t FontAtlasShelfAllocator::ComputePageByteSize(Vector2i dimensions) noexcept
{
	if (dimensions.x <= 0 || dimensions.y <= 0 || dimensions.x > AbsoluteMaxPageDimension || dimensions.y > AbsoluteMaxPageDimension)
		return 0;

	const uint64_t pixels = uint64_t(dimensions.x) * uint64_t(dimensions.y);
	if (pixels > MaxPageBytes / 4u)
		return 0;

	return pixels * 4u;
}

int FontAtlasShelfAllocator::ChooseNextPageSize(int min_required_dim, int64_t estimated_remaining_area) const
{
	const int clamped_min = Math::Max(min_required_dim, 64);
	const int min_pot = Math::ToPowerOfTwo(clamped_min);

	// Allow an oversized page (up to AbsoluteMaxPageDimension) only when a single glyph exceeds max_page_size.
	if (min_pot > max_page_size)
		return Math::Min(min_pot, AbsoluteMaxPageDimension);

	int target = initial_page_size;
	if (!pages.empty())
	{
		// Adaptively double page size on subsequent pages (e.g. 256 -> 512 -> 1024) up to max_page_size.
		const int prev_dim = Math::Max(pages.back().dimensions.x, pages.back().dimensions.y);
		target = Math::Min(prev_dim * 2, max_page_size);
	}

	if (estimated_remaining_area > 0)
	{
		const double clamped_area = Math::Min(double(estimated_remaining_area), double(max_page_size) * double(max_page_size));
		const int est_side = Math::ToPowerOfTwo(int(Math::SquareRoot(float(clamped_area))));
		target = Math::Max(target, Math::Min(est_side, max_page_size));
	}

	return Math::Clamp(Math::Max(target, min_pot), initial_page_size, max_page_size);
}

int FontAtlasShelfAllocator::CreatePage(int min_required_dim, int64_t estimated_remaining_area)
{
	const int dim = ChooseNextPageSize(min_required_dim, estimated_remaining_area);
	if (dim < min_required_dim || ComputePageByteSize({dim, dim}) == 0)
		return -1;

	Page page;
	page.dimensions = {dim, dim};
	page.used_height = padding;
	page.live_allocations = 0;
	pages.push_back(std::move(page));
	return (int)pages.size() - 1;
}

bool FontAtlasShelfAllocator::FindBestShelf(int padded_w, int padded_h, bool strict_slack, ShelfCandidate& out_candidate) const
{
	const int max_slack = strict_slack ? Math::Max(8, padded_h / 3) : std::numeric_limits<int>::max();

	bool found = false;
	ShelfCandidate best;
	best.waste = std::numeric_limits<int>::max();

	for (int p = 0; p < (int)pages.size(); ++p)
	{
		const Page& page = pages[p];
		if (padded_w + padding > page.dimensions.x)
			continue;

		for (int s = 0; s < (int)page.shelves.size(); ++s)
		{
			const Shelf& shelf = page.shelves[s];
			if (shelf.height < padded_h)
				continue;

			const int waste = shelf.height - padded_h;
			if (waste > max_slack)
				continue;

			// Prefer reusing a coalesced free span within the shelf if one fits.
			int best_span_idx = -1;
			int best_span_w = std::numeric_limits<int>::max();
			for (int f = 0; f < (int)shelf.free_spans.size(); ++f)
			{
				const FreeSpan& span = shelf.free_spans[f];
				if (span.width >= padded_w && span.width < best_span_w)
				{
					best_span_w = span.width;
					best_span_idx = f;
				}
			}

			const bool has_tail_room = (best_span_idx >= 0) || (shelf.used_width + padded_w <= page.dimensions.x);
			if (!has_tail_room)
				continue;

			if (!found || waste < best.waste || (waste == best.waste && best_span_idx >= 0 && best.free_span_index < 0))
			{
				found = true;
				best.page_index = p;
				best.shelf_index = s;
				best.free_span_index = best_span_idx;
				best.waste = waste;
				if (waste == 0 && best_span_idx >= 0)
				{
					out_candidate = best;
					return true;
				}
			}
		}
	}

	if (found)
		out_candidate = best;
	return found;
}

FontAtlasRect FontAtlasShelfAllocator::PlaceInShelf(int page_index, int shelf_index, int free_span_index, int width, int height, int padded_w)
{
	Page& page = pages[page_index];
	Shelf& shelf = page.shelves[shelf_index];

	int slot_x = 0;
	if (free_span_index >= 0)
	{
		FreeSpan& span = shelf.free_spans[free_span_index];
		slot_x = span.x;
		if (span.width == padded_w)
		{
			shelf.free_spans.erase(shelf.free_spans.begin() + free_span_index);
		}
		else
		{
			span.x += padded_w;
			span.width -= padded_w;
		}
	}
	else
	{
		slot_x = shelf.used_width;
		shelf.used_width += padded_w;
	}

	++shelf.live_allocations;
	++page.live_allocations;

	FontAtlasRect rect;
	rect.page_index = page_index;
	rect.x = slot_x;
	rect.y = shelf.y;
	rect.width = width;
	rect.height = height;
	rect.shelf_index = shelf_index;
	rect.padded_x = slot_x;
	rect.padded_width = padded_w;
	return rect;
}

int FontAtlasShelfAllocator::OpenNewShelfInExistingPage(int padded_w, int padded_h)
{
	for (int p = 0; p < (int)pages.size(); ++p)
	{
		Page& page = pages[p];
		if (padding + padded_w <= page.dimensions.x && page.used_height + padded_h <= page.dimensions.y)
		{
			Shelf shelf;
			shelf.y = page.used_height;
			shelf.height = padded_h;
			shelf.used_width = padding;
			shelf.live_allocations = 0;
			page.used_height += padded_h;
			page.shelves.push_back(std::move(shelf));
			return p;
		}
	}
	return -1;
}

FontAtlasRect FontAtlasShelfAllocator::Allocate(int width, int height, int64_t estimated_remaining_area)
{
	if (width <= 0 || height <= 0)
		return {};

	const int max_content_dim = AbsoluteMaxPageDimension - 2 * padding;
	if (width > max_content_dim || height > max_content_dim)
		return {};

	const int padded_w = width + padding;
	const int padded_h = height + padding;

	// 1. Tight best-fit shelf on any existing page.
	ShelfCandidate candidate;
	if (FindBestShelf(padded_w, padded_h, true, candidate))
		return PlaceInShelf(candidate.page_index, candidate.shelf_index, candidate.free_span_index, width, height, padded_w);

	// 2. Open a new shelf in an existing page with vertical room.
	const int existing_page = OpenNewShelfInExistingPage(padded_w, padded_h);
	if (existing_page >= 0)
		return PlaceInShelf(existing_page, (int)pages[existing_page].shelves.size() - 1, -1, width, height, padded_w);

	// 3. Fallback: allow taller existing shelves before allocating a whole new page.
	if (FindBestShelf(padded_w, padded_h, false, candidate))
		return PlaceInShelf(candidate.page_index, candidate.shelf_index, candidate.free_span_index, width, height, padded_w);

	// 4. Open a brand new page.
	const int min_required_dim = Math::Max(padding + padded_w, padding + padded_h);
	const int new_page_idx = CreatePage(min_required_dim, estimated_remaining_area);
	if (new_page_idx < 0)
		return {};

	Page& page = pages[new_page_idx];
	Shelf shelf;
	shelf.y = page.used_height;
	shelf.height = padded_h;
	shelf.used_width = padding;
	shelf.live_allocations = 0;
	page.used_height += padded_h;
	page.shelves.push_back(std::move(shelf));

	return PlaceInShelf(new_page_idx, 0, -1, width, height, padded_w);
}

bool FontAtlasShelfAllocator::Free(const FontAtlasRect& rect)
{
	if (!rect.IsValid() || rect.page_index < 0 || rect.page_index >= (int)pages.size())
		return false;

	Page& page = pages[rect.page_index];
	if (rect.shelf_index < 0 || rect.shelf_index >= (int)page.shelves.size())
		return false;

	Shelf& shelf = page.shelves[rect.shelf_index];
	if (shelf.live_allocations <= 0 || page.live_allocations <= 0)
		return false;

	--shelf.live_allocations;
	--page.live_allocations;

	if (page.live_allocations == 0)
	{
		// Entire page is now empty; reset all shelves so the page can be freshly reused for any sizes.
		page.shelves.clear();
		page.used_height = padding;
		return true;
	}

	if (shelf.live_allocations == 0)
	{
		shelf.used_width = padding;
		shelf.free_spans.clear();

		// Reclaim empty shelves at the bottom of the page.
		while (!page.shelves.empty() && page.shelves.back().live_allocations == 0)
		{
			page.used_height = page.shelves.back().y;
			page.shelves.pop_back();
		}
		return true;
	}

	// Insert the freed span in sorted X order and coalesce with adjacent free spans.
	FreeSpan freed{rect.padded_x, rect.padded_width};
	auto it = std::lower_bound(shelf.free_spans.begin(), shelf.free_spans.end(), freed.x,
		[](const FreeSpan& lhs, int x) { return lhs.x < x; });

	// Coalesce with preceding span if contiguous.
	if (it != shelf.free_spans.begin())
	{
		auto prev = it - 1;
		if (prev->x + prev->width == freed.x)
		{
			prev->width += freed.width;
			it = prev;
		}
		else
		{
			it = shelf.free_spans.insert(it, freed);
		}
	}
	else
	{
		it = shelf.free_spans.insert(it, freed);
	}

	// Coalesce with following span if contiguous.
	auto next = it + 1;
	if (next != shelf.free_spans.end() && it->x + it->width == next->x)
	{
		it->width += next->width;
		shelf.free_spans.erase(next);
	}

	// Trim trailing free span back into shelf.used_width.
	if (!shelf.free_spans.empty())
	{
		const FreeSpan& last = shelf.free_spans.back();
		if (last.x + last.width == shelf.used_width)
		{
			shelf.used_width = last.x;
			shelf.free_spans.pop_back();
		}
	}

	return true;
}

void FontAtlasShelfAllocator::Clear()
{
	pages.clear();
}

int FontAtlasShelfAllocator::GetNumPages() const noexcept
{
	return (int)pages.size();
}

Vector2i FontAtlasShelfAllocator::GetPageDimensions(int page_index) const noexcept
{
	if (page_index < 0 || page_index >= (int)pages.size())
		return {0, 0};
	return pages[page_index].dimensions;
}

int FontAtlasShelfAllocator::GetPageLiveAllocations(int page_index) const noexcept
{
	if (page_index < 0 || page_index >= (int)pages.size())
		return 0;
	return pages[page_index].live_allocations;
}

} // namespace Rml
