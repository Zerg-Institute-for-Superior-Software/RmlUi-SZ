#include "../../Include/RmlUi/Core/URL.h"
#include "../../Include/RmlUi/Core/Log.h"
#include "../../Include/RmlUi/Core/StringUtilities.h"
#include <algorithm>
#include <charconv>
#include <stdio.h>
#include <string.h>

namespace Rml {

const char* DEFAULT_PROTOCOL = "file";

URL::URL()
{
	port = 0;
	url_dirty = false;
}

URL::URL(const String& _url)
{
	port = 0;
	RMLUI_VERIFY(SetURL(_url));
}

URL::URL(const char* _url)
{
	port = 0;
	RMLUI_VERIFY(SetURL(_url));
}

URL::~URL() {}

static bool IsDrivePath(const String& input, size_t start)
{
	if (input.size() - start < 3 || input.compare(start + 2, 2, "//") == 0)
		return false;
	const char c = input[start];
	return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) && (input[start + 1] == ':' || input[start + 1] == '|') &&
		(input[start + 2] == '/' || input[start + 2] == '\\');
}

// Compact complete directory components in place. Unresolved parents must not cancel each other.
static void NormalizeDirectory(String& path, bool rooted)
{
	if (path.find("./") == String::npos)
		return;

	size_t root = 0;
	// StreamFile and JoinPath escape protocol and drive colons as pipes.
	const size_t scheme = path.find("|//");
	if (scheme != String::npos && scheme < path.find('/'))
	{
		root = scheme + 3;
		if (path.compare(0, scheme, "file") != 0)
		{
			const size_t host_end = path.find('/', root);
			if (host_end == String::npos)
				return;
			root = host_end + 1;
			rooted = true;
		}
	}
	while (root < path.size() && path[root] == '/')
		++root;
	if (IsDrivePath(path, root))
	{
		root += 3;
		rooted = true;
	}

	size_t write = root;
	for (size_t read = root; read < path.size();)
	{
		const size_t slash = path.find('/', read);
		RMLUI_ASSERT(slash != String::npos);
		const size_t next = slash + 1;
		const size_t length = next - read;
		if (length == 2 && path[read] == '.')
		{
			read = next;
			continue;
		}
		if (length == 3 && path[read] == '.' && path[read + 1] == '.')
		{
			if (write > root)
			{
				size_t previous = write - 1;
				while (previous > root && path[previous - 1] != '/')
					--previous;
				if (write - previous != 3 || path[previous] != '.' || path[previous + 1] != '.')
				{
					write = previous;
					read = next;
					continue;
				}
			}
			else if (rooted)
			{
				read = next;
				continue;
			}
		}

		if (write != read)
			memmove(path.data() + write, path.data() + read, length);
		write += length;
		read = next;
	}
	path.resize(write);
}

bool URL::SetURL(const String& _url)
{
	url_dirty = false;
	url = _url;
	protocol.clear();
	login.clear();
	password.clear();
	host.clear();
	port = 0;
	path.clear();
	file_name.clear();
	extension.clear();
	parameters.clear();
	if (url.empty())
		return true;

	// Bound authority and path parsing before inspecting any delimiters in query values.
	const size_t query = url.find('?');
	const size_t path_end = std::min(query, url.size());
	const size_t colon = url.find_first_of(":/\\?");
	const bool drive = IsDrivePath(url, 0);
	const bool has_scheme = !drive && colon < path_end && url[colon] == ':';
	size_t path_begin = 0;
	if (has_scheme)
	{
		if (url.compare(colon, 3, "://") != 0)
		{
			Log::Message(Log::LT_ERROR, "Malformed protocol identifier in URL. Expected '://'.");
			return false;
		}

		protocol = url.substr(0, colon);
		port = -1;
		size_t host_begin = colon + 3;
		const size_t host_end = std::min(url.find('/', host_begin), path_end);
		path_begin = host_end < path_end ? host_end + 1 : host_end;

		const size_t at_symbol = url.find('@', host_begin);
		if (at_symbol < host_end)
		{
			const size_t password_begin = std::min(url.find(':', host_begin), at_symbol);
			login = url.substr(host_begin, password_begin - host_begin);
			if (password_begin < at_symbol)
				password = url.substr(password_begin + 1, at_symbol - password_begin - 1);
			host_begin = at_symbol + 1;
		}

		const size_t port_begin = url.find(':', host_begin);
		if (port_begin < host_end && !(protocol == DEFAULT_PROTOCOL && IsDrivePath(url, host_begin)))
		{
			const char* end = url.data() + host_end;
			const auto result = std::from_chars(url.data() + port_begin + 1, end, port);
			if (result.ec != std::errc() || result.ptr != end || port < 0 || port > 65535)
			{
				Log::Message(Log::LT_ERROR, "Malformed port number in URL.");
				return false;
			}
			host = url.substr(host_begin, port_begin - host_begin);
		}
		else
			host = url.substr(host_begin, host_end - host_begin);
	}
	else
	{
		protocol = DEFAULT_PROTOCOL;
		if (drive)
			std::replace(url.begin(), url.begin() + path_end, '\\', '/');
	}

	if (query != String::npos)
	{
		StringList parameter_list;
		StringUtilities::ExpandString(parameter_list, url.substr(query + 1), '&');
		for (const String& parameter : parameter_list)
		{
			if (parameter.empty())
				continue;
			const size_t equals = parameter.find('=');
			const String key = UrlDecode(parameter.substr(0, equals));
			parameters[key] = equals == String::npos ? String() : UrlDecode(parameter.substr(equals + 1));
		}
	}

	if (path_begin == path_end)
		return true;

	const size_t last_slash = url.rfind('/', path_end - 1);
	const size_t name_begin = last_slash != String::npos && last_slash >= path_begin ? last_slash + 1 : path_begin;
	const size_t dot = url.rfind('.', path_end - 1);
	if (dot != String::npos && dot >= name_begin)
	{
		file_name = url.substr(name_begin, dot - name_begin);
		extension = url.substr(dot + 1, path_end - dot - 1);
	}
	else
		file_name = url.substr(name_begin, path_end - name_begin);

	path = url.substr(path_begin, name_begin - path_begin);
	if (path != "./" || name_begin != path_end)
		NormalizeDirectory(path, has_scheme);

	// Preserve the original authority and raw query, including parameter ordering and repeated keys.
	if (path.size() != name_begin - path_begin)
		url.replace(path_begin, name_begin - path_begin, path);

	return true;
}

const String& URL::GetURL() const
{
	if (url_dirty)
		ConstructURL();

	return url;
}

bool URL::SetProtocol(const String& _protocol)
{
	protocol = _protocol;
	url_dirty = true;

	return true;
}

const String& URL::GetProtocol() const
{
	return protocol;
}

bool URL::SetLogin(const String& _login)
{
	login = _login;
	url_dirty = true;
	return true;
}

const String& URL::GetLogin() const
{
	return login;
}

bool URL::SetPassword(const String& _password)
{
	password = _password;
	url_dirty = true;
	return true;
}

const String& URL::GetPassword() const
{
	return password;
}

bool URL::SetHost(const String& _host)
{
	host = _host;
	url_dirty = true;

	return true;
}

const String& URL::GetHost() const
{
	return host;
}

bool URL::SetPort(int _port)
{
	port = _port;
	url_dirty = true;

	return true;
}

int URL::GetPort() const
{
	return port;
}

bool URL::SetPath(const String& _path)
{
	path = _path;
	url_dirty = true;

	return true;
}

bool URL::PrefixPath(const String& prefix)
{
	// If there's no trailing slash on the end of the prefix, add one.
	if (!prefix.empty() && prefix[prefix.size() - 1] != '/')
		path = prefix + "/" + path;
	else
		path = prefix + path;

	url_dirty = true;

	return true;
}

const String& URL::GetPath() const
{
	return path;
}

bool URL::SetFileName(const String& _file_name)
{
	file_name = _file_name;
	url_dirty = true;

	return true;
}

const String& URL::GetFileName() const
{
	return file_name;
}

bool URL::SetExtension(const String& _extension)
{
	extension = _extension;
	url_dirty = true;

	return true;
}

const String& URL::GetExtension() const
{
	return extension;
}

const URL::Parameters& URL::GetParameters() const
{
	return parameters;
}

void URL::SetParameter(const String& key, const String& value)
{
	parameters[key] = value;
	url_dirty = true;
}

void URL::SetParameters(const Parameters& _parameters)
{
	parameters = _parameters;
	url_dirty = true;
}

void URL::ClearParameters()
{
	parameters.clear();
	if (!url_dirty)
	{
		const size_t query = url.find('?');
		if (query != String::npos)
			url.resize(query);
	}
}

String URL::GetPathedFileName() const
{
	String pathed_file_name = path;

	// Append the file name.
	pathed_file_name += file_name;

	// Append the extension.
	if (!extension.empty())
	{
		pathed_file_name += ".";
		pathed_file_name += extension;
	}

	return pathed_file_name;
}

String URL::GetQueryString() const
{
	String query_string;

	int count = 0;
	for (Parameters::const_iterator itr = parameters.begin(); itr != parameters.end(); ++itr)
	{
		query_string += (count == 0) ? "" : "&";

		query_string += UrlEncode((*itr).first);
		query_string += "=";
		query_string += UrlEncode((*itr).second);

		count++;
	}

	return query_string;
}

bool URL::operator<(const URL& rhs) const
{
	if (url_dirty)
		ConstructURL();
	if (rhs.url_dirty)
		rhs.ConstructURL();

	return url < rhs.url;
}

void URL::ConstructURL() const
{
	// Both relative paths and explicit file URLs have protocol "file" and an empty host.
	const bool explicit_file_root = protocol == DEFAULT_PROTOCOL && url.compare(0, 8, "file:///") == 0;
	url = "";

	// Append the protocol.
	if (!protocol.empty() && (!host.empty() || explicit_file_root))
	{
		url = protocol;
		url += "://";
	}

	// Append login and password
	if (!login.empty())
	{
		url += login;
		if (!password.empty())
		{
			url += ":";
			url += password;
		}
		url += "@";
	}

	// Append the host.
	url += host;

	// Only check ports if there is some host/protocol part
	if (!url.empty())
	{
		if (port > 0 && !host.empty())
		{
			constexpr size_t port_buffer_size = 16;
			char port_string[port_buffer_size];
			snprintf(port_string, port_buffer_size, ":%d/", port);
			url += port_string;
		}
		else
		{
			url += "/";
		}
	}

	// Append the path.
	if (!path.empty())
	{
		url += path;
	}

	// Append the file name.
	url += file_name;

	// Append the extension.
	if (!extension.empty())
	{
		url += ".";
		url += extension;
	}

	// Append parameters
	if (!parameters.empty())
	{
		url += "?";
		url += GetQueryString();
	}

	url_dirty = false;
}

String URL::UrlEncode(const String& value)
{
	static constexpr char hex[] = "0123456789ABCDEF";
	String encoded;
	encoded.reserve(value.size());
	for (char c : value)
	{
		if (IsUnreservedChar(c))
			encoded += c;
		else
		{
			const auto octet = static_cast<unsigned char>(c);
			encoded += '%';
			encoded += hex[octet >> 4];
			encoded += hex[octet & 15];
		}
	}
	return encoded;
}

String URL::UrlDecode(const String& value)
{
	String decoded;
	decoded.reserve(value.size());
	for (size_t i = 0; i < value.size(); i++)
	{
		const char c = value[i];
		if (c == '%' && i + 2 < value.size())
		{
			const char* digits = value.data() + i + 1;
			unsigned int octet = 0;
			const auto result = std::from_chars(digits, digits + 2, octet, 16);
			if (result.ec == std::errc() && result.ptr == digits + 2)
			{
				decoded += char(octet);
				i += 2;
				continue;
			}
		}
		// Leave malformed escapes intact so they cannot consume a following valid escape.
		decoded += (c == '+' ? ' ' : c);
	}
	return decoded;
}

bool URL::IsUnreservedChar(const char in)
{
	switch (in)
	{
	case '0':
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
	case '9':
	case 'a':
	case 'b':
	case 'c':
	case 'd':
	case 'e':
	case 'f':
	case 'g':
	case 'h':
	case 'i':
	case 'j':
	case 'k':
	case 'l':
	case 'm':
	case 'n':
	case 'o':
	case 'p':
	case 'q':
	case 'r':
	case 's':
	case 't':
	case 'u':
	case 'v':
	case 'w':
	case 'x':
	case 'y':
	case 'z':
	case 'A':
	case 'B':
	case 'C':
	case 'D':
	case 'E':
	case 'F':
	case 'G':
	case 'H':
	case 'I':
	case 'J':
	case 'K':
	case 'L':
	case 'M':
	case 'N':
	case 'O':
	case 'P':
	case 'Q':
	case 'R':
	case 'S':
	case 'T':
	case 'U':
	case 'V':
	case 'W':
	case 'X':
	case 'Y':
	case 'Z':
	case '-':
	case '.':
	case '_':
	case '~': return true;
	default: break;
	}
	return false;
}

} // namespace Rml
