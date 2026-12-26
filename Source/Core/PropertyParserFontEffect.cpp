#include "PropertyParserFontEffect.h"
#include "../../Include/RmlUi/Core/Factory.h"
#include "../../Include/RmlUi/Core/FontEffectInstancer.h"
#include "../../Include/RmlUi/Core/Profiling.h"
#include "../../Include/RmlUi/Core/PropertySpecification.h"
#include "../../Include/RmlUi/Core/StyleSheetTypes.h"

namespace Rml {

PropertyParserFontEffect::PropertyParserFontEffect() {}

PropertyParserFontEffect::~PropertyParserFontEffect() {}

bool PropertyParserFontEffect::ParseValue(Property& property, const String& font_effect_string_value, const ParameterMap& /*parameters*/) const
{
	// Font-effects are declared as
	//   font-effect: <font-effect-value>[, <font-effect-value> ...];
	// Where <font-effect-value> is declared with inline properties, e.g.
	//   font-effect: outline( 1dp black ), ...;

	if (font_effect_string_value.empty() || font_effect_string_value == "none")
	{
		property.value = Variant();
		property.unit = Unit::UNKNOWN;
		return true;
	}

	RMLUI_ZoneScoped;

	FontEffects font_effects;

	// Make sure we don't split inside the parenthesis since they may appear in font-effect shorthands.
	StringList font_effect_string_list;
	StringUtilities::ExpandString(font_effect_string_list, font_effect_string_value, ',', '(', ')');

	font_effects.value = font_effect_string_value;
	font_effects.list.reserve(font_effect_string_list.size());

	// Parse and validate each font-effect declaration while deferring instancing until layout/render so
	// length units (dp, em, rem, vw, vh, etc.) resolve dynamically against the element's metrics and dp-ratio.
	for (const String& font_effect_string : font_effect_string_list)
	{
		const size_t shorthand_open = font_effect_string.find('(');
		const size_t shorthand_close = font_effect_string.rfind(')');
		const bool invalid_parenthesis = (shorthand_open == String::npos || shorthand_close == String::npos || shorthand_open >= shorthand_close);

		if (invalid_parenthesis)
		{
			// We found no parenthesis, font-effects can only be declared anonymously for now.
			Log::Message(Log::LT_WARNING, "Invalid syntax for font-effect '%s'.", font_effect_string.c_str());
			return false;
		}

		// Since we have parentheses it must be an anonymous font-effect with inline properties.
		const String type = StringUtilities::StripWhitespace(font_effect_string.substr(0, shorthand_open));

		// Check for valid font-effect type.
		FontEffectInstancer* instancer = Factory::GetFontEffectInstancer(type);
		if (!instancer)
		{
			Log::Message(Log::LT_WARNING, "Font-effect type '%s' not found.", type.c_str());
			return false;
		}

		const String shorthand = font_effect_string.substr(shorthand_open + 1, shorthand_close - shorthand_open - 1);
		const PropertySpecification& specification = instancer->GetPropertySpecification();

		// Parse the shorthand properties given by the 'font-effect' shorthand property.
		PropertyDictionary properties;
		if (!specification.ParsePropertyDeclaration(properties, "font-effect", shorthand))
		{
			// Empty values are allowed in font-effects, if the value is not empty we must have encountered a parser error.
			if (!StringUtilities::StripWhitespace(shorthand).empty())
			{
				Log::Message(Log::LT_WARNING, "Could not parse font-effect value '%s'.", font_effect_string.c_str());
				return false;
			}
		}

		// Set unspecified values to their defaults.
		specification.SetPropertyDefaults(properties);

		font_effects.list.push_back(FontEffectDeclaration{type, instancer, std::move(properties)});
	}

	if (font_effects.list.empty())
		return false;

	property.value = Variant(MakeShared<FontEffects>(std::move(font_effects)));
	property.unit = Unit::FONTEFFECT;

	return true;
}

} // namespace Rml
