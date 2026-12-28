#include "../../Include/RmlUi/Core/SystemInterface.h"
#include "../../Include/RmlUi/Core/Log.h"
#include "../../Include/RmlUi/Core/StringUtilities.h"
#include "../../Include/RmlUi/Core/URL.h"
#include "ControlledLifetimeResource.h"
#include "LogDefault.h"
#include <chrono>

namespace Rml {

static ControlledLifetimeResource<String> default_clipboard_text;

static String& GlobalClipBoardText()
{
	default_clipboard_text.InitializeIfEmpty();
	return *default_clipboard_text.operator->();
}

namespace Detail {
	void ShutdownDefaultClipboard()
	{
		if (default_clipboard_text)
			default_clipboard_text.Shutdown();
	}
} // namespace Detail

SystemInterface::SystemInterface() {}

SystemInterface::~SystemInterface() {}

double SystemInterface::GetElapsedTime()
{
	static const auto start = std::chrono::steady_clock::now();
	const auto current = std::chrono::steady_clock::now();
	std::chrono::duration<double> diff = current - start;
	return diff.count();
}

bool SystemInterface::LogMessage(Log::Type type, const String& message)
{
	return LogDefault::LogMessage(type, message);
}

void SystemInterface::SetMouseCursor(const String& /*cursor_name*/) {}

void SystemInterface::SetClipboardText(const String& text)
{
	// The default implementation will only copy and paste within the application
	GlobalClipBoardText() = text;
}

void SystemInterface::GetClipboardText(String& text)
{
	text = GlobalClipBoardText();
}

int SystemInterface::TranslateString(String& translated, const String& input)
{
	translated = input;
	return 0;
}

void SystemInterface::JoinPath(String& translated_path, const String& document_path, const String& path)
{
	// If the path is absolute, strip the leading / and return it.
	if (path.size() > 0 && path[0] == '/')
	{
		translated_path = path.substr(1);
		return;
	}

	// A drive or protocol makes the path absolute. A colon in a query does not.
	if (path.find(':') < path.find_first_of("/\\?"))
	{
		translated_path = path;
		return;
	}

	using StringUtilities::Replace;

	// Only the document path determines the base directory. Query values may contain other URLs.
	String base = Replace(document_path.substr(0, document_path.find('?')), '\\', '/');
	const size_t scheme = base.find("://");
	const size_t last_slash = base.rfind('/');
	if (scheme != String::npos && last_slash == scheme + 2)
		base += '/';
	else if (last_slash != String::npos)
		base.resize(last_slash + 1);
	else
		base.clear();

	// Preserve the virtual file root and drive markers while resolving relative path components.
	URL url(Replace(std::move(base), ':', '|') + Replace(path, '\\', '/'));
	translated_path = Replace(url.GetPathedFileName(), '|', ':');
}

void SystemInterface::ActivateKeyboard(Rml::Vector2f /*caret_position*/, float /*line_height*/) {}

void SystemInterface::DeactivateKeyboard() {}

} // namespace Rml
