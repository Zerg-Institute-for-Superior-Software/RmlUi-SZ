#include "../Common/TestsShell.h"
#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/StreamMemory.h>
#include <RmlUi/Core/XMLParser.h>
#include <doctest.h>

using namespace Rml;

static const String document_xml_tags_in_css = R"(
<rml>
    <head>
        <style>
            body {
                /* <body> */
                width: 200px;
                height: 200px;
                background-color: #00ff00;
            }
        </style>
    </head>
    <body>
    </body>
</rml>
)";

static const String document_escaping = R"(
<rml>
    <head>
	<style>
	p {
		font-family: LatoLatin;
	}
	</style>
    </head>
    <body>
	<p id="p">&#x20AC;&#8364;</p>
    </body>
</rml>
)";

static const String document_escaping_tags = R"(
<rml>
    <head>
	<style>
	* {
		font-family: LatoLatin;
	}
	</style>
    </head>
    <body>&lt;p&gt;&amp;lt;span/&amp;gt;&lt;/p&gt;</body>
</rml>
)";

TEST_CASE("XMLParser")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	// Style nodes should accept XML reserved characters, see https://github.com/mikke89/RmlUi/issues/341

	ElementDocument* document = context->LoadDocumentFromMemory(document_xml_tags_in_css);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	const Colourb background = document->GetComputedValues().background_color();
	CHECK(background.red == 0);
	CHECK(background.green == 0xff);
	CHECK(background.blue == 0);
	CHECK(background.alpha == 0xff);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.attribute_storage_and_line_numbers")
{
	struct Parser : BaseXMLParser {
		Vector<int> lines;
		Vector<XMLAttributes> tags;
		String text;
		void HandleElementStart(const String&, const XMLAttributes& attributes) override
		{
			lines.push_back(GetLineNumberOpenTag());
			tags.push_back(attributes);
		}
		void HandleData(const String& data, XMLDataType) override { text += data; }
	} parser;

	const String input = R"(<body
class="a&amp;b">
<span long-name='a very long attribute value' enabled/><b/>
<i title=last>one<!-- hidden -->two {{count < 2}}</i ></body>)";
	StreamMemory stream(reinterpret_cast<const byte*>(input.data()), input.size());
	parser.Parse(&stream);
	CHECK(parser.lines == Vector<int>({2, 3, 3, 4}));
	REQUIRE(parser.tags.size() == 4);
	CHECK(parser.tags[0]["class"].Get<String>() == "a&b");
	CHECK(parser.tags[1].size() == 2);
	CHECK(parser.tags[1]["long-name"].Get<String>() == "a very long attribute value");
	CHECK(parser.tags[1].count("enabled") == 1);
	CHECK(parser.tags[2].empty());
	CHECK(parser.tags[3].size() == 1);
	CHECK(parser.tags[3]["title"].Get<String>() == "last");
	CHECK(parser.text == "\n\nonetwo {{count < 2}}");

	// Unconsumed text from a stream without a root must not become the next stream's prefix.
	const String leftover = "trailing text";
	StreamMemory incomplete(reinterpret_cast<const byte*>(leftover.data()), leftover.size());
	parser.Parse(&incomplete);
	stream.Seek(0, SEEK_SET);
	parser.text.clear();
	parser.Parse(&stream);
	CHECK(parser.text == "\n\nonetwo {{count < 2}}");
}

TEST_CASE("XMLParser.attribute_delimiters_and_case")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(<rml><body>
		<DIV id = unquoted data-value=a=b enabled
			title = 'one/two'><span data-value=x=y /></DiV>
		<div id="next"></div></body></rml>)");
	REQUIRE(document);
	Element* div = document->GetElementById("unquoted");
	REQUIRE(div);
	CHECK(div->GetAttribute<String>("data-value", "") == "a=b");
	CHECK(div->HasAttribute("enabled"));
	CHECK(div->GetAttribute<String>("title", "") == "one/two");
	REQUIRE(div->GetNumChildren() == 1);
	CHECK(div->GetChild(0)->GetAttribute<String>("data-value", "") == "x=y");
	REQUIRE(document->GetElementById("next"));
	CHECK(document->GetElementById("next")->GetParentNode() == document);
	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.escaping")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_escaping);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	auto element = document->GetElementById("p");
	REQUIRE(element);

	CHECK(element->GetInnerRML() == "\xe2\x82\xac\xe2\x82\xac");

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.escaping_tags")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_escaping_tags);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	CHECK(document->GetNumChildren() == 1);
	CHECK(document->GetFirstChild()->GetTagName() == "#text");
	// Text-access should yield decoded value, while RML-access should yield encoded value
	CHECK(static_cast<ElementText*>(document->GetFirstChild())->GetText() == "<p>&lt;span/&gt;</p>");
	CHECK(document->GetInnerRML() == "&lt;p&gt;&amp;lt;span/&amp;gt;&lt;/p&gt;");

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.comments_and_cdata")
{
	const String document_source_pre = R"(
	<rml>
	    <head>
		<style>
		body {
			font-family: LatoLatin;
		}
		</style>
	    </head>
	    <body>)";
	const String document_source_post = R"(</body></rml>)";

	struct TestCase {
		String rml;
		String expected_parsed_rml;
	};

	const TestCase tests[] = {
		{"<!-- <xyz> -->", ""},
		{"<!--<xyz>-->", ""},
		{"<!-- <xyz> ->-->", ""},
		{"<!-- <xyz> -- >-->", ""},
		{"<!-- <xyz> --->", ""},
		{"<!-- <xyz> ---->", ""},
		{"<!--- <xyz> ---->", ""},
		{"<!-- <p> --><p>hello</p><!-- </p> -->", "<p>hello</p>"},
		{"<![CDATA[hello]]>", "hello"},
		{"<![CDATA[hello]]]>", "hello]"},
		{"<![CDATA[hello]]world]]>", "hello]]world"},
		{"<![CDATA[\"hello\"]]>", "&quot;hello&quot;"},
		{"<![CDATA[<p>world</p>]]>", "<p>world</p>"},
	};

	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	for (const TestCase& test : tests)
	{
		ElementDocument* document = context->LoadDocumentFromMemory(document_source_pre + test.rml + document_source_post);
		REQUIRE(document);

		CHECK(document->GetInnerRML() == test.expected_parsed_rml);

		document->Close();
		context->Update();
	}
	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.invalid.extra_closing")
{
	const String document_source = R"(_icon class="exit"><disc_icon_inner /></disc_icon></disc_slice>
				<type id="disc_title" />
				<type id="disc_desc" />
			</main_inner>
		</menu_container>
    </body>
</rml>)";

	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	TestsShell::SetNumExpectedWarnings(3);

	ElementDocument* document = context->LoadDocumentFromMemory(document_source);
	REQUIRE(document);

	CHECK(document->GetInnerRML() == R"(_icon class=&quot;exit&quot;&gt;)");

	document->Close();
	context->Update();

	TestsShell::ShutdownShell();
}

TEST_CASE("XMLParser.invalid.null_root_with_misplaced_tags")
{
	struct TestCase {
		String rml;
		int num_warnings;
	};

	const TestCase tests[] = {
		{R"(<head><meta name="a" content="b"></head><body><img src="x.png"/></head>)", 3},
		{R"(<head><meta name="a" content="b"></head><body><h1>Title</h1><img src="x.png"/></head>)", 3},
		{R"(<head><meta name="a" content="b"></head><body><textarea>x</textarea><img src="x.png"/></head>)", 3},
		{"<head><textarea/></head>", 0},
		{"<head><textarea>x</textarea></head>", 0},
		{"<head><select><option>x</option></select></head>", 0},
		{"<head><tabset><tab>t</tab><panel>p</panel></tabset></head>", 0},
		{R"(<head><template src="x">t<div>y</div></template></head>)", 0},
		{"<head><svg><rect/></svg></head>", 0},
		{R"(<body><div data-for="x : xs">{{x}}</div></body>)", 0},
		{"<body>Title</body>", 0},
		{"<body><h1>Title &lt; <b>x</b></h1></body>", 0},
	};

	TestsShell::GetContext();

	for (const TestCase& test : tests)
	{
		INFO(test.rml);
		TestsShell::SetNumExpectedWarnings(test.num_warnings);

		StreamMemory stream(reinterpret_cast<const byte*>(test.rml.data()), test.rml.size());
		XMLParser(nullptr).Parse(&stream);
	}

	TestsShell::ShutdownShell();
}
