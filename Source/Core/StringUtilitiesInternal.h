#pragma once

#include "../../Include/RmlUi/Core/StringUtilities.h"

namespace Rml::StringUtilities {

// Append escaped text directly to the serializer's buffer. Input and output must be distinct.
void AppendEncodedRml(String& output, const String& input);

// Class lists and [attr~=token] selectors use the same ASCII whitespace separators.
inline bool NextAttributeToken(const String& input, size_t& start, size_t& end)
{
	auto IsSeparator = [](char c) { return IsWhitespace(c) || c == '\f'; };
	while (end < input.size() && IsSeparator(input[end]))
		++end;
	start = end;
	while (end < input.size() && !IsSeparator(input[end]))
		++end;
	return start != end;
}

inline bool ContainsAttributeToken(const String& value, const String& token)
{
	if (value.size() < token.size() || token.empty())
		return false;

	size_t start, end = 0;
	while (NextAttributeToken(value, start, end))
	{
		if (end - start == token.size() && value.compare(start, token.size(), token) == 0)
			return true;
	}
	return false;
}

} // namespace Rml::StringUtilities
