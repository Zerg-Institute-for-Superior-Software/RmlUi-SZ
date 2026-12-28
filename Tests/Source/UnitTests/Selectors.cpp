#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Types.h>
#include <doctest.h>

using namespace Rml;

static const String doc_begin = R"(
<rml>
<head>
	<title>Demo</title>
	<style>
		body
		{
			width: 400px;
			height: 300px;
			margin: auto;
			font-family: LatoLatin;
		}
)";
static const String doc_end = R"(
	</style>
</head>
<body>
	<div  id="X" class="hello"/>
	<span id="Y" class="world"/>
	<div  id="Z" class="hello world"/>
	<div  id="P" class="parent">
		<h1 id="A"/>
		Some text
		<p  id="B" unit="m"/>
		<p  id="C"/>
		<p  id="D"> <span id="D0">  </span><span id="D1">Text</span> </p>
		<h3 id="E"/>
		<p  id="F"> <span id="F0" class="hello-world"/> </p>
		<p  id="G" class/>
		<p  id="H" class="world hello"/>
	</div>
	<div id="EscClass" class="w-[460px] hover:state dot.value hash#value"/>
	<div id="escaped#id"/>
	<div id="AttrEsc" data-value="a]b" data-token="w-[460px]"/>
	<input id="I" type="checkbox" checked/>
</body>
</rml>
)";

enum class SelectorOp { None, RemoveElementsByIds, InsertElementBefore, RemoveClasses, RemoveId, RemoveChecked, RemoveAttributeUnit, SetHover };

struct QuerySelector {
	QuerySelector(String selector, String expected_ids, int expect_num_warnings = 0, int expect_num_query_warnings = 0) :
		selector(std::move(selector)), expected_ids(std::move(expected_ids)), expect_num_warnings(expect_num_warnings),
		expect_num_query_warnings(expect_num_query_warnings)
	{}
	QuerySelector(String selector, String expected_ids, SelectorOp operation, String operation_argument, String expected_ids_after_operation) :
		selector(std::move(selector)), expected_ids(std::move(expected_ids)), operation(operation), operation_argument(std::move(operation_argument)),
		expected_ids_after_operation(std::move(expected_ids_after_operation))
	{}
	String selector;
	String expected_ids;

	// If this rule should fail to parse or otherwise produce warnings, set these to non-zero values.
	int expect_num_warnings = 0, expect_num_query_warnings = 0;

	// Optionally also test the selector after dynamically making a structural operation on the document.
	SelectorOp operation = SelectorOp::None;
	String operation_argument;
	String expected_ids_after_operation;
};

// clang-format off
static const Vector<QuerySelector> query_selectors =
{
	{ "span",                        "Y D0 D1 F0" },
	{ ".hello",                      "X Z H" },
	{ ".hello.world",                "Z H" },
	{ "div.hello",                   "X Z" },
	{ "body .hello",                 "X Z H" },
	{ "body>.hello",                 "X Z" },
	{ "body > .hello",               "X Z" },
	{ ".parent *",                   "A B C D D0 D1 E F F0 G H" },
	{ ".parent > *",                 "A B C D E F G H" },
	{ ":checked",                    "I",               SelectorOp::RemoveChecked,        "I", "" },

	{ "*",                           "X Y Z P A B C D D0 D1 E F F0 G H EscClass escaped#id AttrEsc I" },
	{ "*span",                       "Y D0 D1 F0" },
	{ "*.hello",                     "X Z H" },
	{ "*:checked",                   "I" },

	{ "p[unit='m']",                 "B" },
	{ "p[unit=\"m\"]",               "B" },
	{ "[class]",                     "X Y Z P F0 G H EscClass" },
	{ "[class=hello]",               "X" },
	{ "[class=]",                    "G" },
	{ "[class='']",                  "G" },
	{ "[class=\"\"]",                "G" },
	{ "[class~=hello]",              "X Z H" },
	{ "[class~=ello]",               "" },
	{ "[class|=hello]",              "X F0" },
	{ "[class^=hello]",              "X Z F0" },
	{ "[class^=]",                   "X Y Z P F0 G H EscClass" },
	{ "[class$=hello]",              "X H" },
	{ "[class*=hello]",              "X Z F0 H" },
	{ "[class*=ello]",               "X Z F0 H" },

	{ "[class~=hello].world",         "Z H" },
	{ "*[class~=hello].world",        "Z H" },
	{ ".world[class~=hello]",         "Z H" },
	{ "[class~=hello][class~=world]", "Z H" },

	{ "[class=hello world]",          "Z" },
	{ "[class='hello world']",        "Z" },
	{ "[class=\"hello world\"]",      "Z" },

	{ "[invalid",                     "", 1, 4 },
	{ "[]",                           "", 1, 4 },
	{ "[x=Rule{What}]",               "", 2, 0 },
	{ "[x=Hello,world]",              "", 1, 2 },
	// The next ones are valid in CSS but we currently don't bother handling them, just make sure we don't crash.
	{ "[x='Rule{What}']",             "", 2, 0 },
	{ "[x='Hello,world']",            "", 1, 2 },

	{ "#X[class=hello]",              "X" },
	{ "[class=hello]#X",              "X" },
	{ "#Y[class=hello]",              "" },
	{ "div[class=hello]",             "X" },
	{ "[class=hello]div",             "X" },
	{ "span[class=hello]",            "" },

	{ ".parent :nth-child(odd)",     "A C D0 E F0 G" },
	{ ".parent > :nth-child(even)",  "B D F H",         SelectorOp::RemoveClasses,        "parent", "" },
	{ ":first-child",                "X A D0 F0",       SelectorOp::RemoveElementsByIds,  "A F0", "X B D0" },
	{ ":last-child",                 "D1 F0 H I",       SelectorOp::RemoveElementsByIds,  "D0 H", "D1 F0 G I" },
	{ "h1:nth-child(2)",             "",                SelectorOp::InsertElementBefore,  "A",    "A" },
	{ "p:nth-child(2)",              "B",               SelectorOp::InsertElementBefore,  "A",    "" },
	{ "p:nth-child(2)",              "B",               SelectorOp::RemoveElementsByIds,  "A",    "C" },
	{ "p:nth-child(3n+1)",           "D G",             SelectorOp::RemoveElementsByIds,  "B",    "H" },
	{ "p:nth-child(3n + 1)",         "D G" },
	{ "#P > :nth-last-child(2n+1)",  "B D F H" },
	{ "#P p:nth-of-type(odd)",       "B D G" },
	{ "span:first-child",            "D0 F0" },
	{ "body span:first-child",       "D0 F0" },
	{ "body > p span:first-child",   "" },
	{ "body > div span:first-child", "D0 F0" },
	{ ":nth-child(4) * span:first-child", "D0 F0",      SelectorOp::RemoveElementsByIds,  "X",    "" },
	{ "p:nth-last-of-type(3n+1)",    "D H" },
	{ ":first-of-type",              "X Y A B D0 E F0 I" },
	{ ":last-of-type",               "Y A D1 E F0 H AttrEsc I" },
	{ ":only-child",                 "F0",              SelectorOp::RemoveElementsByIds,  "D0",    "D1 F0" },
	{ ":only-of-type",               "Y A E F0 I" },
	{ "span:empty",                  "Y D0 F0" },

	{ ".hello.world, #P span, #I",   "Z D0 D1 F0 H I",  SelectorOp::RemoveClasses,        "world", "D0 D1 F0 I" },
	{ "body * span",                 "D0 D1 F0" },
	{ "D1 *",                        "" },
	{ ".w-\\[460px\\]",           "EscClass" },
	{ ".hover\\:state",            "EscClass" },
	{ ".dot\\.value",              "EscClass" },
	{ ".hash\\#value",             "EscClass" },
	{ "#escaped\\#id",             "escaped#id" },
	{ "[data-value='a\\]b']",      "AttrEsc" },
	{ "[data-token='w-\\[460px\\]']", "AttrEsc" },
	{ "[class~=w-\\[460px\\]]",   "EscClass" },

	{ "#E + #F",                     "F",               SelectorOp::InsertElementBefore,  "F",     "" },
	{ "#E+#F",                       "F" },
	{ "#E +#F",                      "F" },
	{ "#E+ #F",                      "F" },
	{ "#F + #E",                     "" },
	{ "#A + #B",                     "B",               SelectorOp::RemoveId,             "A", "" },
	{ "* + #A",                      "" },
	{ "#H + *",                      "" },
	{ "#P + *",                      "EscClass" },
	{ "div.parent > #B + p",         "C" },
	{ "div.parent > #B + div",       "" },

	{ "#B ~ #F",                     "F" },
	{ "#B~#F",                       "F" },
	{ "#B ~#F",                      "F" },
	{ "#B~ #F",                      "F" },
	{ "#F ~ #B",                     "" },
	{ "div.parent > #B ~ p:empty",   "C G H",           SelectorOp::InsertElementBefore,  "H",     "C G Inserted H" },
	{ "div.parent > #B ~ * span",    "D0 D1 F0" },

	{ ":not(*)",                     "" },
	{ ":not(span)",                  "X Z P A B C D E F G H EscClass escaped#id AttrEsc I" },
	{ "#D :not(#D0)",                "D1" },
	{ "body > :not(:checked)",       "X Y Z P EscClass escaped#id AttrEsc", SelectorOp::RemoveChecked, "I", "X Y Z P EscClass escaped#id AttrEsc I" },
	{ "div.hello:not(.world)",       "X" },
	{ ":not(div,:nth-child(2),p *)", "A C D E F G H I" },

	{ ".hello + .world",             "Y",               SelectorOp::RemoveClasses,        "hello", ""  },
	{ "#B ~ h3",                     "E",               SelectorOp::RemoveId,             "B", ""  },
	{ "#Z + div > :nth-child(2)",    "B",               SelectorOp::RemoveId,             "Z", ""  },
	{ ":hover + #P #D1",             "",                SelectorOp::SetHover,             "Z", "D1"  },
	{ ":not(:hover) + #P #D1",       "D1",              SelectorOp::SetHover,             "Z", ""  },
	{ "#X + #Y",                     "Y",               SelectorOp::RemoveId,             "X", ""  },

	{ "p[unit=m]",                   "B",               SelectorOp::RemoveAttributeUnit,  "B", ""  },
	{ "p[unit=m] + *",               "C",               SelectorOp::RemoveAttributeUnit,  "B", ""  },

	{ "body > * #D0",                "D0" },
	{ "#E + * ~ *",                  "G H" },
	{ "#B + * ~ #G",                 "G" },
	{ "body > :nth-child(4) span:first-child",  "D0 F0", SelectorOp::RemoveElementsByIds,  "X",    "" },
};

struct ClosestSelector {
	String start_id;
	String selector;
	String expected_id;
};
static const Vector<ClosestSelector> closest_selectors =
{
	{ "D1",  "#P",               "P" },
	{ "D1",  "#P, body",         "P" },
	{ "D1",  "#P, #D",           "D" },
	{ "D1",  "#Z",               "" },
	{ "D1",  "#D1",              "" },
	{ "D1",  "#D0",              "" },
	{ "D1",  "div",              "P" },
	{ "D1",  "p",                "D" },
	{ "D1",  ":nth-child(4)",    "D" },
	{ "D1",  "div:nth-child(4)", "P" },
};

struct MatchesSelector {
	String id;
	String selector;
	bool expected_result;
};
static const Vector<MatchesSelector> matches_selectors =
{
	{ "X", ".world",         false },
	{ "X", ".hello",         true },
	{ "X", ".hello, .world", true },
	{ "E", "h3",             true },
	{ "G", "p#G[class]",     true },
	{ "G", "p#G[missing]",   false },
	{ "B", "[unit='m']",     true },
	{ "EscClass", ".w-\\[460px\\]", true },
	{ "EscClass", ".hover\\:state",  true },
	{ "EscClass", ".dot\\.value",    true },
	{ "EscClass", ".hash\\#value",   true },
	{ "AttrEsc", "[data-value='a\\]b']", true }
};

struct ScopeSelector : public QuerySelector {
	String scope_selector;

	ScopeSelector(const String& scope_selector, const String& selector, const String& expected_ids) :
		QuerySelector(selector, expected_ids), scope_selector(scope_selector)
	{}
};
static const Vector<ScopeSelector> scope_selectors =
{
	{ "",       ":scope *",                  "X Y Z P A B C D D0 D1 E F F0 G H EscClass escaped#id AttrEsc I" }, // should be equivalent to just "*"
	{ "",       ":scope > *",                "X Y Z P EscClass escaped#id AttrEsc I" },
	{ "",       ":scope > *:not(:checked)",  "X Y Z P EscClass escaped#id AttrEsc" },
	{ "#P",     ":scope > p",                "B C D F G H" },
	{ "#P",     ":scope span",               "D0 D1 F0" },
};

struct ContainsSelector {
	String element_id;
	String target_id;
	bool expected_result;
};
static const Vector<ContainsSelector> contains_selectors =
{
	{ "A",  "A",  true },
	{ "P",  "A",  true },
	{ "A",  "P",  false },
	{ "P",  "D0", true },
	{ "D0", "P",  false },
	{ "X",  "P",  false },
	{ "P",  "X",  false },
};

// clang-format on

// Recursively iterate through 'element' and all of its descendants to find all
// elements matching a particular property used to tag matching selectors.
static void GetMatchingIds(String& matching_ids, Element* element)
{
	String id = element->GetId();
	if (!id.empty() && element->GetProperty<int>("drag") == (int)Style::Drag::Drag)
	{
		if (!matching_ids.empty())
			matching_ids += ' ';
		matching_ids += id;
	}

	for (int i = 0; i < element->GetNumChildren(); i++)
	{
		GetMatchingIds(matching_ids, element->GetChild(i));
	}
}

// Return the list of IDs that should match the above 'selectors.expected_ids'.
static String ElementListToIds(const ElementList& elements)
{
	String result;

	for (Element* element : elements)
	{
		result += element->GetId() + ' ';
	}

	if (!result.empty())
		result.pop_back();

	return result;
}

static void RemoveElementsWithIds(ElementDocument* document, const String& remove_ids)
{
	StringList remove_id_list;
	StringUtilities::ExpandString(remove_id_list, remove_ids, ' ');
	for (const String& id : remove_id_list)
	{
		if (Element* element = document->GetElementById(id))
			element->GetParentNode()->RemoveChild(element);
	}
}
static void RemoveClassesFromAllElements(ElementDocument* document, const String& remove_classes)
{
	StringList class_list;
	StringUtilities::ExpandString(class_list, remove_classes, ' ');
	for (const String& name : class_list)
	{
		ElementList element_list;
		document->GetElementsByClassName(element_list, name);
		for (Element* element : element_list)
			element->SetClass(name, false);
	}
}
static void InsertElementBefore(ElementDocument* document, const String& before_id)
{
	Element* element = document->GetElementById(before_id);
	ElementPtr new_element = document->CreateElement("p");
	new_element->SetId("Inserted");
	element->GetParentNode()->InsertBefore(std::move(new_element), element);
}

TEST_CASE("Selectors")
{
	Context* context = TestsShell::GetContext();

	SUBCASE("RCSS document selectors")
	{
		for (const QuerySelector& selector : query_selectors)
		{
			TestsShell::SetNumExpectedWarnings(selector.expect_num_warnings);
			const String selector_css = selector.selector + " { drag: drag; } ";
			const String document_string = doc_begin + selector_css + doc_end;
			ElementDocument* document = context->LoadDocumentFromMemory(document_string);
			document->Show();

			// Update the context to settle any dirty state.
			context->Update();

			String matching_ids;
			GetMatchingIds(matching_ids, document);
			CHECK_MESSAGE(matching_ids == selector.expected_ids, "Selector: " << selector.selector);

			// Also check validity of selectors after structural document changes.
			if (selector.operation != SelectorOp::None)
			{
				String operation_str;
				switch (selector.operation)
				{
				case SelectorOp::RemoveElementsByIds:
					RemoveElementsWithIds(document, selector.operation_argument);
					operation_str = "RemoveElementsByIds";
					break;
				case SelectorOp::InsertElementBefore:
					InsertElementBefore(document, selector.operation_argument);
					operation_str = "InsertElementBefore";
					break;
				case SelectorOp::RemoveClasses:
					RemoveClassesFromAllElements(document, selector.operation_argument);
					operation_str = "RemoveClasses";
					break;
				case SelectorOp::RemoveChecked:
					document->GetElementById(selector.operation_argument)->RemoveAttribute("checked");
					operation_str = "RemoveChecked";
					break;
				case SelectorOp::RemoveId:
					document->GetElementById(selector.operation_argument)->SetId("");
					operation_str = "RemoveId";
					break;
				case SelectorOp::RemoveAttributeUnit:
					document->GetElementById(selector.operation_argument)->RemoveAttribute("unit");
					operation_str = "RemoveAttributeUnit";
					break;
				case SelectorOp::SetHover:
					document->GetElementById(selector.operation_argument)->SetPseudoClass("hover", true);
					operation_str = "SetHover";
					break;
				case SelectorOp::None: break;
				}
				context->Update();

				String matching_ids_after_operation;
				GetMatchingIds(matching_ids_after_operation, document);
				CHECK_MESSAGE(matching_ids_after_operation == selector.expected_ids_after_operation, "Selector: ", selector.selector,
					"  Operation: ", operation_str, "  Argument: ", selector.operation_argument);
			}

			context->UnloadDocument(document);
		}
	}

	SUBCASE("QuerySelector(All)")
	{
		const String document_string = doc_begin + doc_end;
		ElementDocument* document = context->LoadDocumentFromMemory(document_string);
		REQUIRE(document);

		for (const QuerySelector& selector : query_selectors)
		{
			TestsShell::SetNumExpectedWarnings(selector.expect_num_query_warnings);

			ElementList elements;
			document->QuerySelectorAll(elements, selector.selector);
			String matching_ids = ElementListToIds(elements);

			Element* first_element = document->QuerySelector(selector.selector);
			if (first_element)
			{
				CHECK_MESSAGE(first_element == elements[0], "QuerySelector does not return the first match of QuerySelectorAll.");
			}
			else
			{
				CHECK_MESSAGE(elements.empty(), "QuerySelector found nothing, while QuerySelectorAll found " << elements.size() << " element(s).");
			}

			CHECK_MESSAGE(matching_ids == selector.expected_ids, "QuerySelector: " << selector.selector);
		}
		context->UnloadDocument(document);
	}

	SUBCASE("Closest")
	{
		const String document_string = doc_begin + doc_end;
		ElementDocument* document = context->LoadDocumentFromMemory(document_string);
		REQUIRE(document);

		for (const ClosestSelector& selector : closest_selectors)
		{
			Element* start = document->GetElementById(selector.start_id);
			REQUIRE(start);

			Element* match = start->Closest(selector.selector);
			const String match_id = match ? match->GetId() : "";
			CHECK_MESSAGE(match_id == selector.expected_id, "Closest() selector '" << selector.selector << "' from " << selector.start_id);
		}
		context->UnloadDocument(document);
	}

	SUBCASE("Matches")
	{
		const String document_string = doc_begin + doc_end;
		ElementDocument* document = context->LoadDocumentFromMemory(document_string);
		REQUIRE(document);

		for (const MatchesSelector& selector : matches_selectors)
		{
			Element* start = document->GetElementById(selector.id);
			REQUIRE(start);

			bool matches = start->Matches(selector.selector);
			CHECK_MESSAGE(matches == selector.expected_result, "Matches() selector '" << selector.selector << "' from " << selector.id);
		}
		context->UnloadDocument(document);
	}

	SUBCASE("Scope")
	{
		const String document_string = doc_begin + doc_end;
		ElementDocument* document = context->LoadDocumentFromMemory(document_string);
		REQUIRE(document);

		for (const ScopeSelector& selector : scope_selectors)
		{
			Element* start = (selector.scope_selector.empty() ? document : document->QuerySelector(selector.scope_selector));
			REQUIRE(start);

			ElementList elements;
			start->QuerySelectorAll(elements, selector.selector);
			String matching_ids = ElementListToIds(elements);

			Element* first_element = start->QuerySelector(selector.selector);
			if (first_element)
			{
				CHECK_MESSAGE(first_element == elements[0], "QuerySelector does not return the first match of QuerySelectorAll.");
			}
			else
			{
				CHECK_MESSAGE(elements.empty(), "QuerySelector found nothing, while QuerySelectorAll found " << elements.size() << " element(s).");
			}

			CHECK_MESSAGE(matching_ids == selector.expected_ids, "QuerySelector: " << selector.selector);
		}
		context->UnloadDocument(document);
	}

	SUBCASE("Contains")
	{
		const String document_string = doc_begin + doc_end;
		ElementDocument* document = context->LoadDocumentFromMemory(document_string);
		REQUIRE(document);

		for (const ContainsSelector& selector : contains_selectors)
		{
			Element* element = document->GetElementById(selector.element_id);
			Element* target = document->GetElementById(selector.target_id);
			REQUIRE(element);
			REQUIRE(target);
			CHECK_MESSAGE(element->Contains(target) == selector.expected_result,
				"'" << selector.element_id << "' contains '" << selector.target_id << "'");
		}
		context->UnloadDocument(document);
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.placeholder")
{
	Context* context = TestsShell::GetContext();
	const String document_rml = R"(
<rml>
<head>
	<title>Demo</title>
	<link type="text/rcss" href="/../Tests/Data/style.rcss" />
	<style>
		body {
			width: 800px;
			height: 800px;
		}
	</style>
</head>
<body>
	<input id="A" type="text" placeholder="Some placeholder" />
	<input id="B" type="text" placeholder="Some placeholder" value="I has value" />
	<div id="C"/>
	<div id="D"/>
</body>
</rml>
)";

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	// The following sets "::placeholder-shown" rather than ":placeholder-shown", which should be recognized as two different pseudo-classes.
	document->GetElementById("D")->SetPseudoClass(":placeholder-shown", true);
	document->Show();

	auto CheckSelector = [document](const String& selector, const String& expected_ids) {
		ElementList elements;
		document->QuerySelectorAll(elements, selector);
		CHECK_MESSAGE(ElementListToIds(elements) == expected_ids, "Selector: ", selector);
	};

	CheckSelector(":placeholder-shown", "A");
	CheckSelector("::placeholder-shown", "D");
	CheckSelector("div::placeholder-shown", "D");

	CheckSelector("input:placeholder-shown", "A");
	CheckSelector("input.text:placeholder-shown", "A");
	CheckSelector("input[type=text]:placeholder-shown", "A");
	CheckSelector("input[type=password]:placeholder-shown", "");
	CheckSelector("input::other", "");

	document->GetElementById("B")->SetAttribute("value", "");
	TestsShell::RenderLoop();
	CheckSelector(":placeholder-shown", "A B");

	document->GetElementById("A")->SetAttribute("placeholder", "");
	TestsShell::RenderLoop();
	CheckSelector(":placeholder-shown", "B");

	document->GetElementById("B")->SetAttribute("value", "Some value again");
	TestsShell::RenderLoop();
	CheckSelector(":placeholder-shown", "");

	context->UnloadDocument(document);
	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.shared_negation")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(
		<rml><head><style>
			div { color: #000; }
			.row > div:not(.disabled) { color: #f00; }
			.row > div:not(.disabled) { color: #0f0; }
			.active > div:not(.disabled) { color: #00f; }
		</style></head><body><section class="row"><div id="a"/><div id="b" class="disabled"/></section></body></rml>)");
	REQUIRE(document);
	document->Show();
	Element* a = document->GetElementById("a");
	Element* b = document->GetElementById("b");
	REQUIRE(a);
	REQUIRE(b);
	context->Update();
	CHECK(a->GetProperty<String>("color") == "#00ff00");
	CHECK(b->GetProperty<String>("color") == "#000000");
	CHECK(document->QuerySelector("div:not(.disabled)") == a);
	Factory::ClearStyleSheetCache();
	a->GetParentNode()->SetClass("active", true);
	a->SetClass("disabled", true);
	b->SetClass("disabled", false);
	context->Update();
	CHECK(a->GetProperty<String>("color") == "#000000");
	CHECK(b->GetProperty<String>("color") == "#0000ff");
	CHECK(document->QuerySelector("div:not(.disabled)") == b);
	CHECK(document->QuerySelector("div:not(:not(.disabled))") == a);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.single_and_multiple_classes")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(<rml><body><div class=" row "/></body></rml>)");
	REQUIRE(document);
	Element* row = document->QuerySelector(".row");
	REQUIRE(row);
	CHECK(row->GetClassNames() == "row");
	row->SetClass("row", true);
	row->SetClass("missing", false);
	row->SetClass("selected", true);
	CHECK(row->GetClassNames() == "row selected");
	CHECK(document->QuerySelector(".row.selected") == row);
	CHECK(document->GetInnerRML().find("class=\"row selected\"") != String::npos);
	row->SetClass("row", false);
	CHECK(row->GetClassNames() == "selected");
	row->SetClassNames("  reset\treset\fother ");
	CHECK(row->GetClassNames() == "reset other");
	row->SetClassNames("single");
	CHECK(document->GetInnerRML().find("class=\"single\"") != String::npos);
	row->SetClass("single", false);
	CHECK(row->GetClassNames().empty());
	CHECK_FALSE(row->HasAttribute("class"));
	CHECK_FALSE(row->IsClassSet(""));
	row->SetClass("again", true);
	CHECK(document->QuerySelector(".again") == row);
	row->SetClassNames(" \t\f");
	CHECK(row->GetClassNames().empty());

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.attribute_token_changes")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(<rml><body style="font-family: LatoLatin;"><div id="a">Label</div></body></rml>)");
	REQUIRE(document);
	Element* a = document->GetElementById("a");
	REQUIRE(a);

	a->SetClassNames("cellar\tcell\r\ncell-2");
	CHECK(document->QuerySelector("[class~=cell]") == a);
	CHECK_FALSE(a->Matches("[class~='cell cell-2']"));
	CHECK_FALSE(a->Matches("[class~='']"));
	a->SetClass("cell", false);
	CHECK_FALSE(document->QuerySelector("[class~=cell]"));

	// Direct edits to the attribute don't update the list used by .class selectors.
	Variant* attribute = a->GetAttribute("class");
	REQUIRE(attribute);
	*attribute = String("row\fcell");
	CHECK(document->QuerySelector("[class~=cell]") == a);
	a->SetAttribute("data-count", 42);
	CHECK(a->Matches("[data-count~=42]"));
	CHECK(document->QuerySelector("[data-count~=42]") == a);
	CHECK_FALSE(document->QuerySelector("[class~='row cell']"));
	CHECK_FALSE(document->QuerySelector("[class~='']"));
	CHECK_FALSE(document->QuerySelector("span[class~=cell]"));
	CHECK_FALSE(document->QuerySelector("section [class~=cell]"));
	CHECK_FALSE(document->QuerySelector("[class~=cell]:not(#a)"));
	CHECK(document->QuerySelector("[class~=missing], [class~=cell]") == a);
	a->RemoveAttribute("class");
	CHECK_FALSE(a->Matches("[class~=cell]"));

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.sibling_groups")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(<rml><body>
		<div id="grid">
			<div id="one" class="row"><div id="a" class="cell"/><div id="b" class="cell hidden"/><div id="c" class="cell"/></div>
			<div id="two"><div id="d" class="cell"/><div id="e" class="cell"/></div>
			<div class="row"><div id="f" class="cell"><div id="g" class="cell"/></div></div>
		</div>
	</body></rml>)");
	REQUIRE(document);
	Element* grid = document->GetElementById("grid");
	REQUIRE(grid);

	auto check = [grid](const String& selector, const String& expected) {
		CAPTURE(selector);
		ElementList elements{grid};
		grid->QuerySelectorAll(elements, selector);
		CHECK(ElementListToIds(elements) == "grid " + expected);
		REQUIRE(elements.size() >= 2);
		CHECK(grid->QuerySelector(selector) == elements[1]);
	};

	const String query = ":scope > div.row > div.cell:not(.hidden)";
	check(query, "a c f");
	check(".row .cell:not(.hidden)", "a c f g");
	check(".hidden + .cell", "c");
	check(".cell ~ .cell", "b c e");
	check(".row > .cell:not(.hidden), #two > .cell, #a", "a c d e f");

	document->GetElementById("one")->SetClass("row", false);
	document->GetElementById("two")->SetClass("row", true);
	document->GetElementById("d")->SetClass("hidden", true);
	check(query, "e f");

	Element* one = document->GetElementById("one");
	Element* two = document->GetElementById("two");
	CHECK(one->QuerySelector(":scope > .cell") == document->GetElementById("a"));
	CHECK(two->QuerySelector(":scope > .cell") == document->GetElementById("d"));
	CHECK(two->Matches(".row"));
	CHECK(document->GetElementById("e")->Closest(".row") == two);
	Factory::ClearStyleSheetCache();
	check(query, "e f");

	// A partial parse must still report invalid selectors each time, including inside :not().
	TestsShell::SetNumExpectedWarnings(4);
	for (int i = 0; i < 2; ++i)
	{
		CHECK(grid->QuerySelector("#one, [") == one);
		CHECK(grid->QuerySelector("#two:not(:nth-child)") == two);
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Selectors.select_options")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	static const String rml = R"(<rml><head><link type="text/rcss" href="/assets/rml.rcss"/></head><body>
		<select id="sel">
			<option id="opt1" class="choice" value="1"><span id="inner1">One</span></option>
			<option id="opt2" class="choice" value="2">Two</option>
		</select>
	</body></rml>)";

	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	document->Show();
	context->Update();

	Element* sel = document->GetElementById("sel");
	REQUIRE(sel);

	Element* opt1 = document->GetElementById("opt1");
	Element* opt2 = document->GetElementById("opt2");
	Element* inner1 = document->GetElementById("inner1");
	REQUIRE(opt1);
	REQUIRE(opt2);
	REQUIRE(inner1);
	CHECK(sel->GetElementById("opt2") == opt2);

	ElementList by_tag;
	document->GetElementsByTagName(by_tag, "option");
	CHECK(ElementListToIds(by_tag) == "opt1 opt2");

	ElementList by_class;
	document->GetElementsByClassName(by_class, "choice");
	CHECK(ElementListToIds(by_class) == "opt1 opt2");

	ElementList by_token;
	sel->QuerySelectorAll(by_token, "[class~=choice]");
	CHECK(ElementListToIds(by_token) == "opt1 opt2");
	CHECK(document->QuerySelector("[class~=choice]") == opt1);

	CHECK(document->QuerySelector("#opt1") == opt1);
	CHECK(document->QuerySelector("select option") == opt1);
	CHECK(document->QuerySelector("select > option") == opt1);
	CHECK(document->QuerySelector("select > #opt2") == opt2);
	CHECK(sel->QuerySelector(":scope > option") == opt1);
	CHECK(document->QuerySelector("body > option") == nullptr);

	ElementList all_options;
	document->QuerySelectorAll(all_options, "select > option");
	CHECK(ElementListToIds(all_options) == "opt1 opt2");

	// Universal selector inside <select> must traverse user options/descendants without leaking shadow <selectbox>/<selectvalue>.
	ElementList all_in_select;
	sel->QuerySelectorAll(all_in_select, "*");
	CHECK(ElementListToIds(all_in_select) == "opt1 inner1 opt2");

	context->UnloadDocument(document);
	TestsShell::ShutdownShell();
}
