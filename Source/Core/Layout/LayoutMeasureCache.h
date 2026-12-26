#pragma once

#include "../../../Include/RmlUi/Core/Types.h"

namespace Rml {

class Element;

/*
    Memoizes content-based size measurements for the duration of a single layout pass.

    Nested flex containers repeat the measurements of all their descendants, which makes the number of formatting
    calls grow exponentially with the nesting depth. The measured values only depend on the element's subtree and the
    given size constraints, both of which are fixed during a layout pass, so they can safely be reused until the pass
    is completed. The cache registers itself as active on the current thread during its lifetime and is instantiated
    at the root of each layout pass.
*/
class LayoutMeasureCache final {
public:
	LayoutMeasureCache();
	~LayoutMeasureCache();

	/// Returns the currently active cache on this thread, or nullptr if no layout pass is in progress.
	static LayoutMeasureCache* GetActiveCache();

	/// Retrieves the shrink-to-fit width of an element, as previously measured under the same containing block.
	bool FindShrinkToFitWidth(Element* element, Vector2f containing_block, float& shrink_to_fit_width) const;
	void StoreShrinkToFitWidth(Element* element, Vector2f containing_block, float shrink_to_fit_width);

	/// Retrieves the max-content size of a flex container, as previously measured.
	bool FindMaxContentSize(Element* element, Vector2f& max_content_size) const;
	void StoreMaxContentSize(Element* element, Vector2f max_content_size);

	/// Retrieves the content height of an element, as previously formatted under the same content width.
	bool FindFormattedContentHeight(Element* element, float content_width, float& formatted_content_height) const;
	void StoreFormattedContentHeight(Element* element, float content_width, float formatted_content_height);

private:
	struct ShrinkToFitWidthEntry {
		Vector2f containing_block;
		float shrink_to_fit_width;
	};
	struct FormattedContentHeightEntry {
		float content_width;
		float formatted_content_height;
	};

	// Inline small-bucket storage avoids a separate heap allocation per map entry in the common 1-2 entry case.
	template <typename Entry>
	struct SmallEntryList {
		static constexpr uint8_t InlineCapacity = 2;
		Entry inline_entries[InlineCapacity];
		uint8_t inline_count = 0;
		UniquePtr<Vector<Entry>> overflow;

		template <typename Pred>
		const Entry* Find(Pred&& pred) const
		{
			for (uint8_t i = 0; i < inline_count; ++i)
			{
				if (pred(inline_entries[i]))
					return &inline_entries[i];
			}
			if (overflow)
			{
				for (const Entry& entry : *overflow)
				{
					if (pred(entry))
						return &entry;
				}
			}
			return nullptr;
		}

		void Push(const Entry& entry)
		{
			if (inline_count < InlineCapacity)
			{
				inline_entries[inline_count++] = entry;
			}
			else
			{
				if (!overflow)
					overflow = MakeUnique<Vector<Entry>>();
				overflow->push_back(entry);
			}
		}
	};

	UnorderedMap<Element*, SmallEntryList<ShrinkToFitWidthEntry>> shrink_to_fit_widths;
	UnorderedMap<Element*, Vector2f> max_content_sizes;
	UnorderedMap<Element*, SmallEntryList<FormattedContentHeightEntry>> formatted_content_heights;

	LayoutMeasureCache* previous_active_cache;
};

} // namespace Rml
