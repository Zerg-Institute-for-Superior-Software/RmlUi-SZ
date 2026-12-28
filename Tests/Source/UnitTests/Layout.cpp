#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <doctest.h>

using namespace Rml;

TEST_CASE("layout.single_inline_fragment_across_line_break")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(
		<rml><body style="font-family: LatoLatin; width: 300px;">
			<span id="split">first<br/>second</span>
		</body></rml>)");
	REQUIRE(document);
	document->Show();
	context->Update();

	Element* span = document->GetElementById("split");
	REQUIRE(span);
	REQUIRE(span->GetNumBoxes() == 2);
	Vector2f offset;
	const Box& second = span->GetBox(1, offset);
	CHECK(offset.y > 0.f);
	CHECK(second.GetSize().x > 0.f);

	span->SetInnerRML("one line");
	context->Update();
	CHECK(span->GetNumBoxes() == 1);
	document->Close();
	TestsShell::ShutdownShell();
}

static const String document_layout_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 300px;
			top: 100px;
			left: 100px;
			border: 10px #fff;
			background-color: #ccc;
		}
		#relative {
			width: 100%;
			height: 25%;
			background-color: red;
			position: relative;
			top: 50%;
		}
	</style>
</head>

<body>
	<div id="relative"/>
</body>
</rml>
)";

static const String document_layout_rml_nested = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 300px;
			top: 100px;
			left: 100px;
			border: 10px #fff;
			background-color: #ccc;
		}
		#parent {
			background-color: green;
			position: relative;
			top: 50%;
		}
		#relative {
			width: 100%;
			height: 25%;
			background-color: red;
			position: relative;
			top: 50%;
		}
	</style>
</head>

<body>
	<div id="parent">
		<div id="relative"/>
	</div>
</body>
</rml>
)";

TEST_CASE("Layout.Position.Relative")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	// Test that percentage positioning in 'position: relative' elements is correctly resolved during the first layout run, and
	// does not change during the next layout run. See issue: https://github.com/mikke89/RmlUi/issues/262

	for (auto&& rml_source : {document_layout_rml, document_layout_rml_nested})
	{
		ElementDocument* document = context->LoadDocumentFromMemory(rml_source);
		REQUIRE(document);
		document->Show();

		Element* element = document->GetElementById("relative");
		REQUIRE(element);

		TestsShell::RenderLoop();

		const float absolute_top = element->GetAbsoluteTop();
		CHECK(absolute_top >= 150.f);

		// This forces a new layout run but shouldn't make any difference to the rendered output.
		document->SetProperty("width", "500px");
		TestsShell::RenderLoop();

		CHECK(absolute_top == element->GetAbsoluteTop());

		document->SetProperty("width", "400px");
		TestsShell::RenderLoop();

		CHECK(absolute_top == element->GetAbsoluteTop());

		document->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.ScrollableOverflow.MarginTriggersScrollbar")
{
	const String document_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/../Tests/Data/style.rcss"/>
	<style>
		scrollbarvertical { width: 15px; }
		scrollbarhorizontal { height: 15px; }
		.scroller { width: 100px; height: 100px; background: #3a3; }
		.item { background: #33a; }
		.vertical { overflow-x: hidden; overflow-y: auto; }
		.horizontal { overflow-x: auto; overflow-y: hidden; }
		.flex { display: flex; }
		.flex.vertical { flex-direction: column; }
		.flex.horizontal { flex-direction: row; }
		.flex .item { flex-shrink: 0; }
		.vertical .item { width: 20px; height: 95px; margin-bottom: 20px; }
		.horizontal .item { width: 95px; height: 20px; margin-right: 20px; }
		.vertical .item.fits { height: 80px; }
	</style>
</head>
<body>
	<div class="scroller vertical"><div class="item"/></div>
	<div class="scroller flex vertical"><div class="item"/></div>
	<div class="scroller flex horizontal"><div class="item"/></div>

	<div class="scroller flex vertical"><div class="item fits"/></div>
	<div class="scroller vertical"><div class="item fits"/></div>
</body>
</rml>
)";

	// A direct child whose margin box extends past the scroll container's padding area should enable an auto-scrollbar, even
	// when the child's border box alone fits.
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	CHECK(document->GetChild(0)->GetScrollHeight() == doctest::Approx(115.f));
	CHECK(document->GetChild(0)->GetClientWidth() == doctest::Approx(100.f - 15.f)); // Height - Scrollbar

	CHECK(document->GetChild(1)->GetScrollHeight() == doctest::Approx(115.f));
	CHECK(document->GetChild(1)->GetClientWidth() == doctest::Approx(100.f - 15.f)); // Height - Scrollbar

	CHECK(document->GetChild(2)->GetScrollWidth() == doctest::Approx(115.f));
	CHECK(document->GetChild(2)->GetClientHeight() == doctest::Approx(100.f - 15.f)); // Width - Scrollbar

	// The last two items fits just about, no scrollbars should appear.
	CHECK(document->GetChild(3)->GetScrollHeight() == doctest::Approx(100.f));
	CHECK(document->GetChild(3)->GetClientWidth() == doctest::Approx(100.f)); // No scrollbar.

	CHECK(document->GetChild(4)->GetScrollHeight() == doctest::Approx(100.f));
	CHECK(document->GetChild(4)->GetClientWidth() == doctest::Approx(100.f)); // No scrollbar.

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.ScrollableOverflow.AutoHeightHorizontalScrollbar")
{
	const String document_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/../Tests/Data/style.rcss"/>
	<style>
		scrollbarvertical { width: 15px; }
		scrollbarhorizontal { height: 15px; }
		.scroller { width: 120px; border: 2px #000; overflow: auto; background: #3a3; }
		.scroller div { background: #33a; }
		.flex { display: flex; flex-direction: row; }
		.item { flex-shrink: 0; width: 240px; height: 60px; }
		.tall { height: 200px; }
		.fixed { height: 80px; }
	</style>
</head>
<body>
	<div class="scroller flex"><div class="item"/></div>
	<div class="scroller"><div class="item"/></div>

	<div class="scroller flex fixed"><div class="item tall"/></div>
	<div class="scroller fixed"><div class="item tall"/></div>
</body>
</rml>
)";

	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	// Auto height, horizontal scrollbar only.
	for (int i = 0; i < 2; i++)
	{
		INFO("Scroller: " << i);
		Element* e = document->GetChild(i);
		CHECK(e->GetClientWidth() == doctest::Approx(120.f)); // No vertical scrollbar.
		CHECK(e->GetClientHeight() == doctest::Approx(60.f)); // Container height - scrollbar height.
		CHECK(e->GetScrollWidth() == doctest::Approx(240.f));
	}

	// Fixed height with overflow on both axes, both scrollbars needed.
	for (int i = 2; i < 4; i++)
	{
		INFO("Scroller: " << i);
		Element* e = document->GetChild(i);
		CHECK(e->GetClientWidth() == doctest::Approx(105.f)); // Container width - vertical scrollbar.
		CHECK(e->GetClientHeight() == doctest::Approx(65.f)); // Container height - horizontal scrollbar.
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.ScrollableOverflow.ChildMarginTriggersScrollbar")
{
	const String document_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/../Tests/Data/style.rcss"/>
	<style>
		scrollbarvertical { width: 15px; }
		scrollbarhorizontal { height: 15px; }
		.scroller { width: 100px; height: 80px; padding-bottom: 20px; overflow: auto; background: #3a3; }
		.flex { display: flex; }
		/* Height + margin-bottom overflows onto the container padding. Both child margin and container padding should be reachable by scrolling. */
		.child { flex-shrink: 0; width: 20px; height: 70px; margin-bottom: 25px; background: #33a; }
	</style>
</head>
<body>
	<div id="block" class="scroller"><div class="child"/></div>
	<div id="flex" class="scroller flex"><div class="child"/></div>
</body>
</rml>
)";

	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	for (const char* id : {"block", "flex"})
	{
		INFO("Scroller: " << id);
		Element* e = document->GetElementById(id);
		REQUIRE(e);
		CHECK(e->GetScrollHeight() == doctest::Approx(95.f + 20.f)); // Child height (w/margin) + container padding
		CHECK(e->GetClientWidth() == doctest::Approx(100.f - 15.f)); // Container width - Scrollbar width
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.InlineFragments.Reflow")
{
	Context* context = TestsShell::GetContext();
	ElementDocument* document = context->LoadDocumentFromMemory(R"(
		<rml><head><style>
			body { font-family: LatoLatin; font-size: 16px; width: 500px; }
			div { display: block; }
			.tag { display: inline-block; width: 30px; }
		</style></head><body>
			<div id="row"><span><span id="label">one two three four five six seven eight nine ten</span></span><span class="tag">tag</span></div>
			<div id="next">after</div>
		</body></rml>)");
	REQUIRE(document);
	document->Show();
	Element* row = document->GetElementById("row");
	Element* label = document->GetElementById("label");
	Element* next = document->GetElementById("next");
	REQUIRE(row);
	REQUIRE(label);
	REQUIRE(next);
	auto* text = rmlui_dynamic_cast<ElementText*>(label->GetFirstChild());
	REQUIRE(text);
	context->Update();
	REQUIRE(text->GetLines().size() == 1);
	const float start_position = next->GetAbsoluteOffset().y;

	row->SetProperty("width", "48px");
	context->Update();
	REQUIRE(text->GetLines().size() > 4);
	CHECK(text->GetLines().front().text == "one");
	CHECK(text->GetLines().back().text == "ten");
	CHECK(next->GetAbsoluteOffset().y > start_position);

	row->RemoveProperty("width");
	context->Update();
	REQUIRE(text->GetLines().size() == 1);
	CHECK(text->GetLines().front().text == text->GetText());
	CHECK(next->GetAbsoluteOffset().y == start_position);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.WordBreak.AsciiAndMultibyteUtf8")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	const String long_ascii(400, 'm');
	const String multibyte_token = String("a") + "\xF0\x9F\x98\x80" + "b" + "\xE2\x80\xA6" + "c" + "\xC3\xA9" + "d";

	const String document_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 500px;
			font-family: LatoLatin;
			font-size: 16px;
		}
		.narrow_word {
			width: 80px;
			word-break: break-word;
		}
		.narrow_all {
			width: 80px;
			word-break: break-all;
		}
		.tiny_utf8 {
			width: 10px;
			word-break: break-all;
		}
	</style>
</head>
<body>
	<div id="ascii_word" class="narrow_word">)" +
		long_ascii + R"(</div>
	<div id="ascii_all" class="narrow_all">prefix )" +
		long_ascii + R"(</div>
	<div id="collapsed" class="narrow_word">    )" +
		long_ascii + R"(</div>
	<div id="uppercase" class="narrow_word" style="text-transform: uppercase;">)" +
		long_ascii + R"(</div>
	<div id="utf8_box" class="tiny_utf8">)" +
		multibyte_token + R"(</div>
</body>
</rml>
)";

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	auto CollectLinesText = [](Element* container) -> Pair<String, size_t> {
		REQUIRE(container);
		ElementText* text_el = rmlui_dynamic_cast<ElementText*>(container->GetFirstChild());
		REQUIRE(text_el);
		String joined;
		for (const ElementText::Line& line : text_el->GetLines())
			joined += line.text;
		return {joined, text_el->GetLines().size()};
	};

	{
		const auto [joined, num_lines] = CollectLinesText(document->GetElementById("ascii_word"));
		CHECK(joined == long_ascii);
		CHECK(num_lines > 20);
	}
	{
		const auto [joined, num_lines] = CollectLinesText(document->GetElementById("ascii_all"));
		CHECK(joined == String("prefix ") + long_ascii);
		CHECK(num_lines > 20);
	}
	{
		const auto [joined, num_lines] = CollectLinesText(document->GetElementById("collapsed"));
		CHECK(joined == long_ascii);
		CHECK(num_lines > 20);
	}
	{
		const auto [joined, num_lines] = CollectLinesText(document->GetElementById("uppercase"));
		CHECK(joined == String(long_ascii.size(), 'M'));
		CHECK(num_lines > 20);
	}
	{
		// Explicitly test the 1-byte ASCII + 4-byte UTF-8 boundary where mid lands inside the 4-byte codepoint.
		Element* utf8_box = document->GetElementById("utf8_box");
		REQUIRE(utf8_box);
		ElementText* text_el = rmlui_dynamic_cast<ElementText*>(utf8_box->GetFirstChild());
		REQUIRE(text_el);
		const FontFaceHandle font_handle = text_el->GetFontFaceHandle();
		REQUIRE(font_handle != 0);
		const String empty_lang;
		const TextShapingContext shaping_ctx{empty_lang, Style::Direction::Auto, Style::FontKerning::Auto, 0.f};
		const int width_a = GetFontEngineInterface()->GetStringWidth(font_handle, "a", shaping_ctx);
		REQUIRE(width_a > 0);

		// Check the returned width as well as the chosen boundary when the next glyph overflows.
		const String prefix(18, 'm');
		const int prefix_width = GetFontEngineInterface()->GetStringWidth(font_handle, prefix, shaping_ctx);
		text_el->SetText(long_ascii);
		String line;
		int length = 0;
		float width = 0;
		CHECK_FALSE(text_el->GenerateLine(line, length, width, 0, float(prefix_width), 0, true, true, false));
		CHECK(line == prefix);
		CHECK(length == int(prefix.size()));
		CHECK(width == float(prefix_width));
		CHECK_FALSE(text_el->GenerateLine(line, length, width, 0, 0, 0, true, true, false));
		CHECK(line == "m");
		CHECK(length == 1);
		CHECK(width == float(GetFontEngineInterface()->GetStringWidth(font_handle, "m", shaping_ctx)));

		const String boundary_token = String("a") + "\xF0\x9F\x98\x80";
		text_el->SetText(boundary_token);
		utf8_box->SetProperty("width", CreateString("%dpx", width_a));
		TestsShell::RenderLoop();

		const auto& lines = text_el->GetLines();
		REQUIRE(lines.size() == 2);
		CHECK(lines[0].text == "a");
		CHECK(lines[1].text == "\xF0\x9F\x98\x80");
	}
	{
		// Also verify multi-byte UTF-8 sequences (2-, 3-, and 4-byte codepoints) never split mid-codepoint or drop characters.
		Element* utf8_box = document->GetElementById("utf8_box");
		ElementText* text_el = rmlui_dynamic_cast<ElementText*>(utf8_box->GetFirstChild());
		text_el->SetText(multibyte_token);
		utf8_box->SetProperty("width", "16px");
		TestsShell::RenderLoop();

		const auto [joined, num_lines] = CollectLinesText(utf8_box);
		CHECK(joined == multibyte_token);
		CHECK(num_lines >= 2);
	}

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("Layout.table_shrink_to_fit")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	static const String rml = R"(<rml><head>
		<link type="text/rcss" href="/assets/rml.rcss"/>
		<style>
			body { font-family: LatoLatin; font-size: 16px; width: 800px; height: 600px; }
			td { padding: 4px; }
			#inline_tbl { display: inline-table; }
			#float_tbl { display: table; float: left; }
			#abs_tbl { display: table; position: absolute; left: 0px; top: 200px; }
			#block_tbl { display: table; }
			#flex_wrap { display: flex; width: 800px; }
			#flex_tbl { display: table; }
			#fixed_and_span { display: inline-table; }
		</style>
	</head><body>
		<div><table id="inline_tbl"><tr><td id="ic0">A</td><td id="ic1">Much Longer Column Text</td></tr></table></div>
		<div style="overflow: hidden;"><table id="float_tbl"><tr><td>A</td><td>Much Longer Column Text</td></tr></table></div>
		<table id="abs_tbl"><tr><td>A</td><td>Much Longer Column Text</td></tr></table>
		<table id="block_tbl"><tr><td id="bc0">A</td><td id="bc1">B</td></tr></table>
		<div id="flex_wrap"><table id="flex_tbl"><tr><td>A</td><td>Much Longer Column Text</td></tr></table></div>
		<div><table id="fixed_and_span"><col style="width: 60px;"/><col/><tr><td>X</td><td>Y</td></tr><tr><td colspan="2">Wide Spanning Header Content</td></tr></table></div>
	</body></rml>)";

	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	Element* inline_tbl = document->GetElementById("inline_tbl");
	Element* float_tbl = document->GetElementById("float_tbl");
	Element* abs_tbl = document->GetElementById("abs_tbl");
	Element* block_tbl = document->GetElementById("block_tbl");
	Element* flex_tbl = document->GetElementById("flex_tbl");
	Element* fixed_and_span = document->GetElementById("fixed_and_span");
	Element* ic0 = document->GetElementById("ic0");
	Element* ic1 = document->GetElementById("ic1");
	Element* bc0 = document->GetElementById("bc0");
	Element* bc1 = document->GetElementById("bc1");
	REQUIRE(inline_tbl);
	REQUIRE(float_tbl);
	REQUIRE(abs_tbl);
	REQUIRE(block_tbl);
	REQUIRE(flex_tbl);
	REQUIRE(fixed_and_span);

	const float inline_w = inline_tbl->GetBox().GetSize().x;
	CHECK(inline_w > 100.f);
	CHECK(inline_w < 400.f);
	// Float, abspos, and flex-item auto-width tables all shrink-to-fit to the exact same intrinsic width.
	CHECK(float_tbl->GetBox().GetSize().x == doctest::Approx(inline_w));
	CHECK(abs_tbl->GetBox().GetSize().x == doctest::Approx(inline_w));
	CHECK(flex_tbl->GetBox().GetSize().x == doctest::Approx(inline_w));

	// Shrink-to-fit columns size proportionally to content (no equal 50/50 split that wraps the wide column).
	CHECK(ic1->GetBox().GetSize().x > ic0->GetBox().GetSize().x * 3.f);

	// Normal-flow block table with width: auto preserves full 800px containing-block width and equal auto columns.
	CHECK(block_tbl->GetBox().GetSize().x == doctest::Approx(800.f));
	CHECK(bc0->GetBox().GetSize().x == doctest::Approx(bc1->GetBox().GetSize().x));

	// Colspan excess distributes cleanly on top of fixed + auto columns.
	CHECK(fixed_and_span->GetBox().GetSize().x > 120.f);
	CHECK(fixed_and_span->GetBox().GetSize().x < 400.f);

	document->Close();
	TestsShell::ShutdownShell();
}
