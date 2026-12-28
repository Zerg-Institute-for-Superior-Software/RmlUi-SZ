#include "PropertyParserRatio.h"
#include "PropertyParserNumber.h"

namespace Rml {

PropertyParserRatio::PropertyParserRatio() {}

PropertyParserRatio::~PropertyParserRatio() {}

bool PropertyParserRatio::ParseValue(Property& property, const String& value, const ParameterMap& /*parameters*/) const
{
	const size_t slash = value.find('/');
	if (slash == String::npos)
		return false;

	const PropertyParserNumber number(Unit::NUMBER);
	Property numerator, denominator;
	if (!number.ParseValue(numerator, value.substr(0, slash), {}) || !number.ParseValue(denominator, value.substr(slash + 1), {}))
		return false;

	const Vector2f ratio(numerator.Get<float>(), denominator.Get<float>());
	if (ratio.x < 0 || ratio.y <= 0)
		return false;

	property.value = ratio;
	property.unit = Unit::RATIO;

	return true;
}

} // namespace Rml
