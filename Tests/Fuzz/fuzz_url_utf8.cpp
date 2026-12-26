#include "FuzzCommon.h"
#include <RmlUi/Core/StringUtilities.h>
#include <RmlUi/Core/URL.h>
#include <cstddef>
#include <cstdint>

namespace {
struct ScopedSilentSystemInterface {
	RmlFuzz::SilentSystemInterface silent;
	ScopedSilentSystemInterface() { Rml::SetSystemInterface(&silent); }
	~ScopedSilentSystemInterface()
	{
		if (Rml::GetSystemInterface() == &silent)
			Rml::SetSystemInterface(nullptr);
	}
};
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	static const ScopedSilentSystemInterface silent_logger;

	constexpr size_t kMaxInputSize = 16 * 1024;
	if (size > kMaxInputSize)
		return 0;

	Rml::String input(reinterpret_cast<const char*>(data), size);

	// 1. Fuzz URL parser and normalization helpers.
	Rml::URL url;
	(void)url.SetURL(input);
	(void)url.GetURL();
	(void)url.GetProtocol();
	(void)url.GetLogin();
	(void)url.GetPassword();
	(void)url.GetHost();
	(void)url.GetPort();
	(void)url.GetPath();
	(void)url.GetFileName();
	(void)url.GetExtension();
	(void)url.GetPathedFileName();
	(void)url.GetQueryString();
	(void)url.GetParameters();
	if (size <= 256)
	{
		(void)url.PrefixPath("assets/ui/");
		(void)url.SetURL(input);
	}

	// 2. Fuzz RML entity encoding/decoding & string utilities.
	Rml::String decoded = Rml::StringUtilities::DecodeRml(input);
	Rml::String encoded = Rml::StringUtilities::EncodeRml(decoded);
	(void)Rml::StringUtilities::StripWhitespace(Rml::StringView(input));
	(void)Rml::StringUtilities::ToLower(input);
	(void)Rml::StringUtilities::ToUpper(input);

	Rml::StringList expanded;
	Rml::StringUtilities::ExpandString(expanded, input, ',');
	Rml::String joined;
	Rml::StringUtilities::JoinString(joined, expanded, ',');

	// 3. Fuzz UTF-8 iteration, forward/backward seeking, and character/byte offset conversion.
	size_t char_count = 0;
	for (auto it = Rml::StringIteratorU8(input); it; ++it)
	{
		const Rml::Character ch = *it;
		(void)Rml::StringUtilities::ToUTF8(ch);
		++char_count;
	}

	if (!input.empty())
	{
		const char* begin = input.data();
		const char* end = input.data() + input.size();
		const char* fwd = Rml::StringUtilities::SeekForwardUTF8(begin, end);
		const char* bwd = Rml::StringUtilities::SeekBackwardUTF8(end, begin);
		(void)fwd;
		(void)bwd;

		const int mid_char = static_cast<int>(char_count / 2);
		const int byte_off = Rml::StringUtilities::ConvertCharacterOffsetToByteOffset(input, mid_char);
		(void)Rml::StringUtilities::ConvertByteOffsetToCharacterOffset(input, byte_off);
		(void)Rml::StringUtilities::ConvertByteOffsetToCharacterOffset(input, static_cast<int>(input.size() / 2));
	}

	(void)encoded;
	return 0;
}
