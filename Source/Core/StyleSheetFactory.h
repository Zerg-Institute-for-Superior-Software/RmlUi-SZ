#pragma once

#include "../../Include/RmlUi/Core/Types.h"

namespace Rml {

class StyleSheetContainer;
enum class StructuralSelectorType;
struct StructuralSelector;
struct SelectorTree;

/**
    Creates stylesheets on the fly as needed. The factory keeps a cache of built sheets for optimisation.
 */

class StyleSheetFactory {
public:
	~StyleSheetFactory();

	/// Initialise the style factory
	static bool Initialise();
	/// Shutdown style manager
	static void Shutdown();

	/// Gets the named sheet, retrieving it from the cache if its already been loaded.
	/// @param sheet name of sheet to load
	/// @lifetime Returned pointer is valid until the next call to ClearStyleSheetCache or Shutdown, it should not be stored around.
	static const StyleSheetContainer* GetStyleSheetContainer(const String& sheet);

	/// Clear the style sheet cache.
	static void ClearStyleSheetCache();

	/// Parse a DOM query or nested selector, propagating syntax errors to the enclosing query.
	static SharedPtr<const SelectorTree> GetQuerySelectorTree(const String& selectors, bool* parse_error = nullptr);

	/// Returns one of the available node selectors.
	/// @param name[in] The name of the desired selector.
	/// @param[in,out] parse_error If provided, set to true on invalid parameters or nested selectors.
	/// @return The registered selector, or a selector of type Invalid if the name is unknown.
	static StructuralSelector GetSelector(const String& name, bool* parse_error);

private:
	StyleSheetFactory();

	// Loads an individual style sheet
	UniquePtr<const StyleSheetContainer> LoadStyleSheetContainer(const String& sheet);

	// Individual loaded stylesheets
	using StyleSheets = UnorderedMap<String, UniquePtr<const StyleSheetContainer>>;
	StyleSheets stylesheets;

	struct QueryEntry {
		String selectors;
		SharedPtr<const SelectorTree> tree;
	};
	Array<QueryEntry, 16> query_cache;

	// Custom complex selectors available for style sheets.
	using SelectorMap = UnorderedMap<String, StructuralSelectorType>;
	SelectorMap selectors;
};

} // namespace Rml
