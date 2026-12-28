#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/SystemInterface.h>
#include <RmlUi/Core/Types.h>
#include <RmlUi/Core/URL.h>
#include <algorithm>
#include <doctest.h>

using namespace Rml;

class BasicSystemInterface : public Rml::SystemInterface {
public:
	double GetElapsedTime() override { return 0.0; }
	bool LogMessage(Log::Type type, const String& message) override
	{
		CHECK(type > Log::LT_WARNING);
		return Rml::SystemInterface::LogMessage(type == Log::LT_ASSERT ? Log::LT_ERROR : type, message);
	}
};

static BasicSystemInterface basic_system_interface;

static inline String Normalize(const char* url_str)
{
	URL url(url_str);
	const String rml_path = url.GetURL();
	return rml_path;
}

static inline String JoinPath(const char* document_path, const char* path)
{
	String result;
	basic_system_interface.JoinPath(result, document_path, path);
	return result;
}

TEST_CASE("url.normalize")
{
	SystemInterface* old_system_interface = Rml::GetSystemInterface();
	Rml::SetSystemInterface(&basic_system_interface);

	CHECK(Normalize("blue") == "blue");
	CHECK(Normalize("blue.png") == "blue.png");
	CHECK(Normalize("/blue.png") == "/blue.png");
	CHECK(Normalize("/data/blue.png") == "/data/blue.png");
	CHECK(Normalize("/data/gui/../../data/images/icons/blue.png") == "/data/images/icons/blue.png");

	CHECK(Normalize("../data/blue.png") == "../data/blue.png");
	CHECK(Normalize("data/blue.png") == "data/blue.png");
	CHECK(Normalize("data/../blue.png") == "blue.png");

	CHECK(Normalize("x./data/blue.png") == "x./data/blue.png");
	CHECK(Normalize("x./data/../blue.png") == "x./blue.png");
	CHECK(Normalize("/x./data/blue.png") == "/x./data/blue.png");
	CHECK(Normalize("/x./data/../blue.png") == "/x./blue.png");

	CHECK(Normalize("/data/blue.png") == "/data/blue.png");
	CHECK(Normalize("/data/../blue.png") == "/blue.png");

	CHECK(Normalize("test/data/../blue.png") == "test/blue.png");
	CHECK(Normalize("data/../blue.png") == "blue.png");
	CHECK(Normalize("data/gui/../../data/images/icons/blue.png") == "data/images/icons/blue.png");
	CHECK(Normalize("data/gui/images/../../blue.png") == "data/blue.png");

	CHECK(Normalize("file://data/blue.png") == "file://data/blue.png");
	CHECK(Normalize("file:///data/../blue.png") == "file:///blue.png");
	CHECK(Normalize("file://C:/data/../blue.png") == "file://C:/blue.png");
	CHECK(Normalize("https://example.com/../data/./blue.png") == "https://example.com/data/blue.png");
	CHECK(Normalize("../../data/../blue.png") == "../../blue.png");
	CHECK(Normalize("/../data/../blue.png") == "/../blue.png");
	CHECK(Normalize("x../data/.../../blue.png") == "x../data/blue.png");

	/*** These ones are supported now, but we may want to revise them later ***/

	CHECK(Normalize("") == "");
	CHECK(Normalize("./") == "./");
	CHECK(Normalize("../") == "../");
	CHECK(Normalize("/") == "/");
	CHECK(Normalize("/../") == "/../");

	CHECK(Normalize("./data/blue.png") == "data/blue.png");
	CHECK(Normalize("./data/../blue.png") == "blue.png");
	CHECK(Normalize("/./data/blue.png") == "/data/blue.png");
	CHECK(Normalize("/./data/../blue.png") == "/blue.png");
	CHECK(Normalize("data/../../blue.png") == "../blue.png");
	CHECK(Normalize("data/../../../blue.png") == "../../blue.png");
	CHECK(Normalize("./data/../../blue.png") == "../blue.png");
	CHECK(Normalize("./data/../../../blue.png") == "../../blue.png");

	CHECK(Normalize("C:/data/blue.png") == "C:/data/blue.png");
	CHECK(Normalize("C:/data/./blue.png") == "C:/data/blue.png");
	CHECK(Normalize("C:/data./blue.png") == "C:/data./blue.png");
	CHECK(Normalize("C:/data/../blue.png") == "C:/blue.png");
	CHECK(Normalize(R"(C:\data\blue.png)") == "C:/data/blue.png");
	CHECK(Normalize(R"(C:\data\.\blue.png)") == "C:/data/blue.png");
	CHECK(Normalize(R"(C:\data.\blue.png)") == "C:/data./blue.png");
	CHECK(Normalize(R"(C:\data\..\blue.png)") == "C:/blue.png");

	/*** We may want to support these later. ***/

	// CHECK(Normalize("data//blue.png") == "data/blue.png");
	// CHECK(Normalize("data//./blue.png") == "data/blue.png");
	// CHECK(Normalize("data//../blue.png") == "blue.png");

	Rml::SetSystemInterface(old_system_interface);
}

TEST_CASE("url.join")
{
	SystemInterface* old_system_interface = Rml::GetSystemInterface();
	Rml::SetSystemInterface(&basic_system_interface);

	CHECK(JoinPath("data/gui/d.rml", "blue.png") == "data/gui/blue.png");
	CHECK(JoinPath("data/gui/d.rml", "../../data/images/icons/blue.png") == "data/images/icons/blue.png");
	CHECK(JoinPath("/data/d.rml", "../images/icons/blue.png") == "/images/icons/blue.png");

	CHECK(JoinPath(R"(C:\data\d.rml)", R"(blue.png)") == R"(C:/data/blue.png)");
	CHECK(JoinPath(R"(C:\data\d.rml)", R"(../blue.png)") == R"(C:/blue.png)");
	CHECK(JoinPath(R"(C:\data\d.rml)", R"(..\blue.png)") == R"(C:/blue.png)");

	CHECK(JoinPath("file://C:/data/d.rml", "img/blue.png") == "file://C:/data/img/blue.png");
	CHECK(JoinPath("file://data/d.rml", "img/blue.png") == "file://data/img/blue.png");
	CHECK(JoinPath("file://C:/data/d.rml", "img/../blue.png") == "file://C:/data/blue.png");
	CHECK(JoinPath("file://data/d.rml", "img/../../blue.png") == "file://blue.png");

	CHECK(JoinPath("file://data/d.rml", "file://C:/data/blue.png") == "file://C:/data/blue.png");
	CHECK(JoinPath("file://data/d.rml", "file://data/blue.png") == "file://data/blue.png");

	CHECK(JoinPath("file:///data/d.rml", "../blue.png") == "file:///blue.png");
	CHECK(JoinPath("file:///data/d.rml", "img/../blue.png") == "file:///data/blue.png");
	CHECK(JoinPath("file://C:/data/d.rml", "../../blue.png") == "file://C:/blue.png");
	CHECK(JoinPath("data/gui/d.rml", "/assets/blue.png") == "assets/blue.png");
	CHECK(JoinPath("data/gui/d.rml", "./../images/icons/blue.png") == "data/images/icons/blue.png");
	CHECK(JoinPath("/d.rml", "./data/images/icons/blue.png") == "/data/images/icons/blue.png");
	CHECK(JoinPath("/data/d.rml", "./images/icons/blue.png") == "/data/images/icons/blue.png");
	CHECK(JoinPath("/data/d.rml", "./../images/icons/blue.png") == "/images/icons/blue.png");
	CHECK(JoinPath("/data/d.rml", "./../../images/icons/blue.png") == "/../images/icons/blue.png");
	CHECK(JoinPath(R"(C:\data\d.rml)", R"(../../blue.png)") == "C:/blue.png");
	CHECK(JoinPath("data/d.rml?next=https://other.test/dir/", "blue.png") == "data/blue.png");
	CHECK(JoinPath("data/d.rml", "blue.png?time=12:30") == "data/blue.png");
	CHECK(JoinPath("https://example.com", "blue.png") == "https://example.com/blue.png");
	CHECK(JoinPath("https://example.com/data/d.rml", "../../blue.png") == "https://example.com/blue.png");

	/*** These ones are supported now, but we may want to revise them later ***/

	CHECK(JoinPath("/d.rml", "../data/images/icons/blue.png") == "/../data/images/icons/blue.png");
	CHECK(JoinPath("/data/d.rml", "../../images/icons/blue.png") == "/../images/icons/blue.png");

	/*** We may want to support these later ***/

	// CHECK(JoinPath("data/gui/d.rml", "/images/icons/blue.png") == "/images/icons/blue.png");
	// CHECK(JoinPath("/data/gui/d.rml", "/images/icons/blue.png") == "/images/icons/blue.png");

	// CHECK(JoinPath("data/gui/d.rml", "/images/../icons/blue.png") == "/icons/blue.png");
	// CHECK(JoinPath("data/gui/d.rml", "/images/./icons/../../blue.png") == "/blue.png");
	// CHECK(JoinPath("/data/gui/d.rml", "/../../images/icons/../blue.png") == "/../../images/blue.png");
	// CHECK(JoinPath("/data/gui/d.rml", "/images/./icons/blue.png") == "/images/icons/blue.png");

	// CHECK(JoinPath(R"(C:\data\d.rml)", R"(/blue.png)") == R"(/blue.png)");

	// CHECK(JoinPath("file://C:/data/d.rml", "/img/blue.png") == "file://C:/img/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "/img/blue.png") == "file://data/img/blue.png");
	// CHECK(JoinPath("file://C:/data/d.rml", "/img/../blue.png") == "file://C:/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "/img/../../blue.png") == "file://data/blue.png");

	// CHECK(JoinPath("file://data/d.rml", "file://C:/data/../blue.png") == "file://C:/blue.png");

	// CHECK(JoinPath("file://data/d.rml", "file://data/./blue.png") == "file://data/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "file://data/../blue.png") == "file://data/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "file:///data/../blue.png") == "file:///blue.png");

	// CHECK(JoinPath("file://data/d.rml", "../blue.png") == "file://data/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "img/../blue.png") == "file://data/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "/img/blue.png") == "file://data/img/blue.png");
	// CHECK(JoinPath("file://data/d.rml", "/img/../blue.png") == "file://data/blue.png");

	// CHECK(JoinPath("file:///data/d.rml", "/img/blue.png") == "file:///img/blue.png");
	// CHECK(JoinPath("file:///data/d.rml", "/img/../blue.png") == "file:///blue.png");

	// CHECK(JoinPath("file:data/d.rml", "../blue.png") == "file:blue.png");
	// CHECK(JoinPath("file:data/d.rml", "img/../blue.png") == "file:data/blue.png");
	// CHECK(JoinPath("file:data/d.rml", "/img/blue.png") == "file:img/blue.png");
	// CHECK(JoinPath("file:data/d.rml", "/img/../blue.png") == "file:blue.png");

	// CHECK(JoinPath("file:C:/data/d.rml", "../blue.png") == "file:C:/blue.png");
	// CHECK(JoinPath("file:C:/data/d.rml", "img/../blue.png") == "file:C:/data/blue.png");
	// CHECK(JoinPath("file:C:/data/d.rml", "/img/blue.png") == "file:img/blue.png");
	// CHECK(JoinPath("file:C:/data/d.rml", "/img/../blue.png") == "file:blue.png");

	/*** Not sure about these, maybe report as invalid? ***/

	// CHECK(JoinPath(R"(C:\data\d.rml)", R"(/../blue.png)") == R"(/../blue.png)");
	// CHECK(JoinPath(R"(C:\data\d.rml)", R"(/..\blue.png)") == R"(/../blue.png)");
	// CHECK(JoinPath(R"(C:\data\d.rml)", R"(/../../blue.png)") == R"(/../../blue.png)");

	Rml::SetSystemInterface(old_system_interface);
}

TEST_CASE("url.replace_components")
{
	URL url("https://user:pass@example.com:8080/dir/@name.png?tag=value");
	CHECK(url.GetLogin() == "user");
	CHECK(url.GetPassword() == "pass");
	CHECK(url.GetHost() == "example.com");
	CHECK(url.GetPort() == 8080);
	CHECK(url.GetFileName() == "@name");

	REQUIRE(url.SetURL("https://other.test?target=https://example.com/?a=b"));
	CHECK(url.GetHost() == "other.test");
	CHECK(url.GetLogin().empty());
	CHECK(url.GetPassword().empty());
	CHECK(url.GetPort() == -1);
	CHECK(url.GetPathedFileName().empty());
	REQUIRE(url.GetParameters().size() == 1);
	CHECK(url.GetParameters().at("target") == "https://example.com/?a=b");

	REQUIRE(url.SetURL("folder/../icon@2x.png?tag=a&tag=b&time=12:30"));
	CHECK(url.GetHost().empty());
	CHECK(url.GetProtocol() == "file");
	CHECK(url.GetPort() == 0);
	CHECK(url.GetURL() == "icon@2x.png?tag=a&tag=b&time=12:30");
	CHECK(url.GetParameters().at("tag") == "b");
	url.ClearParameters();
	CHECK(url.GetURL() == "icon@2x.png");
	CHECK(url.GetParameters().empty());
	url.SetParameter("x", "1");
	REQUIRE(url.SetURL(""));
	CHECK(url.GetURL().empty());
	CHECK(url.GetParameters().empty());
	CHECK(url.GetPathedFileName().empty());

	REQUIRE(url.SetURL("file:///data/../blue.png"));
	url.SetParameter("size", "12");
	CHECK(url.GetURL() == "file:///blue.png?size=12");
	REQUIRE(url.SetURL("x://assets/icons/blue.png"));
	CHECK(url.GetProtocol() == "x");
	CHECK(url.GetHost() == "assets");
	CHECK(url.GetPathedFileName() == "icons/blue.png");
}

TEST_CASE("url.malformed_query_and_percent_encoding")
{
	URL url;
	REQUIRE(url.SetURL("http://example.com/path?=&&a=1&b=%&c=%41"));
	const URL::Parameters& params = url.GetParameters();
	CHECK(params.find("a") != params.end());
	CHECK(params.at("a") == "1");
	CHECK(params.find("c") != params.end());
	CHECK(params.at("c") == "A");
	CHECK(params.at("b") == "%");

	REQUIRE(url.SetURL("http://example.com/?a=%4&b=%zz%41&c=%00x%2b+%25"));
	CHECK(params.at("a") == "%4");
	CHECK(params.at("b") == "%zzA");
	CHECK(params.at("c") == String("\0x+ %", 5));
	CHECK(url.GetQueryString().find("c=%00x%2B%20%25") != String::npos);

	// Non-ASCII bytes must encode without signed-char sign-extension corruption.
	URL encoded;
	REQUIRE(encoded.SetURL("http://example.com/p"));
	encoded.SetParameter("k", String("\xC3\xA9"));
	CHECK(encoded.GetQueryString() == "k=%C3%A9");
}
