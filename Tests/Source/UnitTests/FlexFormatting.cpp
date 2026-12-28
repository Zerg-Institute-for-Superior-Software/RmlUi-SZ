#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>
#include <doctest.h>

using namespace Rml;

static const String document_flex_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 300px;
			background: #333;
		}
		#flex {
			background: #666;
			display: flex;
			width: 50%;
			height: 30%;
		}
		input.checkbox {
			background: #fff;
			border: 1px #000;
		}
	</style>
</head>

<body>
	<div id="flex">
		<input type="checkbox" id="checkbox"/>
	</div>
</body>
</rml>
)";

TEST_CASE("FlexFormatting")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_flex_rml);
	REQUIRE(document);
	document->Show();

	Element* checkbox = document->GetElementById("checkbox");
	Element* flex = document->GetElementById("flex");

	struct TestCase {
		String flex_direction;
		String align_items;
		Vector2f expected_size;
	};
	TestCase test_cases[] = {
		{"column", "stretch", Vector2f(248, 16)},
		{"column", "center", Vector2f(16, 16)},
		{"row", "stretch", Vector2f(16, 88)},
		{"row", "center", Vector2f(16, 16)},
	};

	for (auto& test_case : test_cases)
	{
		flex->SetProperty("flex-direction", test_case.flex_direction);
		flex->SetProperty("align-items", test_case.align_items);

		TestsShell::RenderLoop();

		CAPTURE(test_case.align_items);
		CAPTURE(test_case.flex_direction);
		CHECK(checkbox->GetBox().GetSize().x == doctest::Approx(test_case.expected_size.x));
		CHECK(checkbox->GetBox().GetSize().y == doctest::Approx(test_case.expected_size.y));
	}

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_flex_empty_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 500px;
		}
		.band {
			display: flex;
			position: relative;
			min-height: 40px;
			padding: 5px 0;
		}
		.column {
			flex-direction: column;
		}
		.border_box {
			box-sizing: border-box;
		}
		.art {
			position: absolute;
			top: 0;
			bottom: 0;
			left: 0;
			width: 10px;
		}
		.hidden {
			display: none;
		}
		.definite {
			height: 60px;
		}
		.row_parent {
			display: flex;
			align-items: flex-start;
		}
		.grow {
			flex: 1;
		}
	</style>
</head>

<body>
	<div class="band" id="row"/>
	<div class="band column" id="column"/>
	<div class="band" id="row_absolute">
		<div class="art"/>
	</div>
	<div class="band column" id="column_absolute">
		<div class="art"/>
	</div>
	<div class="band border_box" id="border_box"/>
	<div id="after"/>
	<div class="band column" id="hidden_rows">
		<div class="hidden"/>
		<div class="hidden"/>
	</div>
	<div class="band definite" id="definite"/>
	<div class="row_parent">
		<div class="band grow" id="nested"/>
	</div>
</body>
</rml>
)";

TEST_CASE("FlexFormatting.empty_container_min_size")
{
	// A flex container without in-flow flex items still takes its min-height when its height is auto.
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_flex_empty_rml);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	struct TestCase {
		String container_id;
		float content_height;
	};
	const TestCase test_cases[] = {
		{"row", 40.f},
		{"column", 40.f},
		{"row_absolute", 40.f},
		{"column_absolute", 40.f},
		// With border-box sizing, the min-height includes the 2 * 5px padding.
		{"border_box", 30.f},
		// Children with display: none are not flex items either.
		{"hidden_rows", 40.f},
		// A definite height is kept.
		{"definite", 60.f},
		// As a flex item that is not stretched, the container's height comes from its own layout.
		{"nested", 40.f},
	};

	for (const TestCase& test_case : test_cases)
	{
		CAPTURE(test_case.container_id);

		Element* container = document->GetElementById(test_case.container_id);
		REQUIRE(container);

		CHECK(container->GetBox().GetSize().x == doctest::Approx(500.f));
		CHECK(container->GetBox().GetSize().y == doctest::Approx(test_case.content_height));
	}

	// The containers take up their space in the normal flow: four bands of 50px and one of 40px.
	Element* after = document->GetElementById("after");
	REQUIRE(after);
	CHECK(after->GetAbsoluteTop() == doctest::Approx(240.f));

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_flex_empty_inline_rml = R"(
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
		.atomic {
			width: 20px;
			min-height: 40px;
			padding: 3px;
			margin: 2px;
		}
	</style>
</head>

<body>
	<p>Text <div class="atomic" id="inline_flex" style="display: inline-flex"/> <div class="atomic" id="inline_block" style="display: inline-block"/> text</p>
</body>
</rml>
)";

TEST_CASE("FlexFormatting.empty_inline_flex_baseline")
{
	// An inline-flex container without flex items has no baseline. Like an inline-block without line boxes, it sits on
	// the line's baseline with its bottom margin edge, instead of hanging below it.
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_flex_empty_inline_rml);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	Element* inline_flex = document->GetElementById("inline_flex");
	Element* inline_block = document->GetElementById("inline_block");
	REQUIRE(inline_flex);
	REQUIRE(inline_block);

	CHECK(inline_flex->GetBox().GetSize().y == doctest::Approx(40.f));
	CHECK(inline_flex->GetBaseline() == doctest::Approx(0.f));
	CHECK(inline_flex->GetBaseline() == doctest::Approx(inline_block->GetBaseline()));
	CHECK(inline_flex->GetAbsoluteTop() == doctest::Approx(inline_block->GetAbsoluteTop()));

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_flex_dp_ratio_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 100%;
			height: 100%;
		}
		.window {
			width: 1920dp;
			height: 1080dp;
			margin: 0 auto;
			display: flex;
			flex-direction: column;
		}
		.inner {
			flex-grow: 1;
			display: flex;
			flex-direction: row;
		}
		.left {
			width: 30%;
			margin: 32dp;
			overflow: auto;
			background: #522;
		}
		.right {
			flex: 1;
			margin: 32dp;
			overflow: auto;
			background: #252;
		}
	</style>
</head>

<body>
	<div class="window">
		<div class="inner">
			<div class="left"/>
			<div class="right"/>
		</div>
	</div>
</body>
</rml>
)";

TEST_CASE("FlexFormatting.dp_ratio")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_flex_dp_ratio_rml);
	REQUIRE(document);
	document->Show();

	Element* window = document->GetChild(0);

	constexpr float native_width = 1920.f;
	constexpr float native_height = 1080.f;

	const float test_window_widths[] = {
		3440.f,
		2960.f,
		2880.f,
		2560.f,
		2400.f,
		2048.f,
		1921.f,
		1920.f,
		1919.f,
		1600.f,
		1366.f,
		1280.f,
		1024.f,
	};

	for (float window_width : test_window_widths)
	{
		const float dp_ratio = window_width / native_width;
		CAPTURE(window_width);
		CAPTURE(dp_ratio);

		context->SetDensityIndependentPixelRatio(dp_ratio);

		TestsShell::RenderLoop();

		CHECK(window->GetBox().GetSize().x == window_width);
		CHECK(window->GetBox().GetSize().y == doctest::Approx((window_width / native_width) * native_height));
	}

	document->Close();

	TestsShell::ShutdownShell();
}

static const String document_flex_absolute_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body {
			width: 500px;
			height: 500px;
		}
		.band {
			display: flex;
			position: relative;
			min-height: 40px;
			padding: 5px 0;
		}
		.column {
			flex-direction: column;
			min-height: 0;
		}
		.floating {
			position: absolute;
			top: 0;
			right: 0;
		}
		.floated {
			float: right;
		}
		scrollbarvertical {
			width: 10px;
		}
		.scroll {
			flex-direction: column;
			min-height: 0;
			width: 100px;
			overflow: auto;
		}
		.scroll .tall {
			flex-shrink: 0;
		}
		.limited {
			max-height: 50px;
		}
		.fixed {
			height: 50px;
		}
		.short {
			width: 20px;
			height: 10px;
		}
		.tall {
			width: 20px;
			height: 60px;
		}
		.art {
			position: absolute;
			top: 0;
			bottom: 0;
			left: 0;
			width: 10px;
		}
		.half {
			position: absolute;
			top: 0;
			left: 0;
			width: 10px;
			height: 50%;
		}
		.bottom_half {
			position: absolute;
			bottom: 0;
			left: 0;
			width: 10px;
			height: 50%;
		}
		.centred {
			position: absolute;
			top: 0;
			bottom: 0;
			left: 0;
			width: 10px;
			height: 20px;
			margin: auto 0;
		}
	</style>
</head>

<body>
	<div class="band" id="min_height">
		<div class="short"/>
		<div class="art" id="min_height_art"/>
	</div>
	<div class="band" id="grown">
		<div class="tall"/>
		<div class="art" id="grown_art"/>
		<div class="half" id="grown_half"/>
		<div class="bottom_half" id="grown_bottom_half"/>
		<div class="centred" id="grown_centred"/>
	</div>
	<div class="band column" id="column">
		<div class="tall"/>
		<div class="tall"/>
		<div class="art" id="column_art"/>
	</div>
	<div class="band" id="nested">
		<div class="short"><div class="art" id="nested_art"/></div>
	</div>
	<div class="band floating" id="floating">
		<div class="tall"/>
		<div class="art" id="floating_art"/>
	</div>
	<div class="band floated" id="floated">
		<div class="tall"/>
		<div class="art" id="floated_art"/>
	</div>
	<div class="band scroll limited" id="limited">
		<div class="tall"/>
		<div class="tall"/>
		<div class="art" id="limited_art"/>
	</div>
	<div class="band scroll fixed" id="fixed">
		<div class="tall"/>
		<div class="tall"/>
		<div class="art" id="fixed_art"/>
	</div>
</body>
</rml>
)";

TEST_CASE("FlexFormatting.absolute_child_of_auto_height_container")
{
	// Absolutely positioned children of an auto-height flex container must be sized against the container's final
	// height, not the indefinite height it had before its flex items were laid out.
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_flex_absolute_rml);
	REQUIRE(document);
	document->Show();

	TestsShell::RenderLoop();

	struct TestCase {
		String container_id;
		String child_id;
		float container_height;
		float child_height;
		float child_offset; // Top of the child's border box, relative to the container's border box.
	};
	const TestCase test_cases[] = {
		// A 10px flex item leaves the band at its min-height: 40 + 2 * 5 padding.
		{"min_height", "min_height_art", 40.f, 50.f, 0.f},
		// A 60px flex item grows the band past its min-height.
		{"grown", "grown_art", 60.f, 70.f, 0.f},
		{"grown", "grown_half", 60.f, 35.f, 0.f},
		// Placed from the bottom, so the position depends on the size: 70 - 35.
		{"grown", "grown_bottom_half", 60.f, 35.f, 35.f},
		// Auto margins centre a 20px child between top: 0 and bottom: 0: (70 - 20) / 2.
		{"grown", "grown_centred", 60.f, 20.f, 25.f},
		// Column direction: two 60px items stacked.
		{"column", "column_art", 120.f, 130.f, 0.f},
		// Inside a static flex item: the band is still the containing block.
		{"nested", "nested_art", 40.f, 50.f, 0.f},
		// Absolutely positioned and floated flex containers, which get a shrink-to-fit width.
		{"floating", "floating_art", 60.f, 70.f, 0.f},
		{"floated", "floated_art", 60.f, 70.f, 0.f},
		// Scroll containers formatted again after enabling a scrollbar: auto height limited by max-height, and a fixed
		// height whose first Close() fails. The box stored for the child is the one from the accepted pass.
		{"limited", "limited_art", 50.f, 60.f, 0.f},
		{"fixed", "fixed_art", 50.f, 60.f, 0.f},
	};

	for (const TestCase& test_case : test_cases)
	{
		CAPTURE(test_case.child_id);

		Element* container = document->GetElementById(test_case.container_id);
		Element* child = document->GetElementById(test_case.child_id);
		// CHECK rather than REQUIRE, so that a missing element still lets the test close its document.
		CHECK(container);
		CHECK(child);
		if (!container || !child)
			continue;

		CHECK(container->GetBox().GetSize().y == doctest::Approx(test_case.container_height));
		CHECK(child->GetBox().GetSize().y == doctest::Approx(test_case.child_height));
		CHECK(child->GetRelativeOffset().y == doctest::Approx(test_case.child_offset));
	}

	// The scroll containers did enable their vertical scrollbar, so they went through the second formatting pass.
	for (const String id : {"limited", "fixed"})
	{
		CAPTURE(id);
		Element* scroll_container = document->GetElementById(id);
		CHECK(scroll_container);
		if (scroll_container)
			CHECK(scroll_container->GetClientWidth() == doctest::Approx(90.f));
	}

	document->Close();

	TestsShell::ShutdownShell();
}

TEST_CASE("FlexFormatting.deeply_nested_measure_cache")
{
	// Deeply nested auto-sized flex containers used to trigger exponential re-measurement.
	// With LayoutMeasureCache, 16 levels of nesting must lay out cleanly and accurately.
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	String body_rml;
	constexpr int depth = 16;
	for (int i = 0; i < depth; ++i)
		body_rml += CreateString("<div class=\"%s\" id=\"lvl_%d\">", (i % 2 == 0) ? "row" : "col", i);
	body_rml += "<div class=\"leaf\" id=\"leaf\"/>";
	for (int i = 0; i < depth; ++i)
		body_rml += "</div>";

	const String document_rml = R"(
<rml>
<head>
	<link type="text/rcss" href="/assets/rml.rcss"/>
	<style>
		body { width: 800px; height: 600px; }
		.row { display: flex; flex-direction: row; padding: 1px; }
		.col { display: flex; flex-direction: column; padding: 1px; }
		.leaf { width: 40px; height: 20px; flex-shrink: 0; }
	</style>
</head>
<body>)" + body_rml + R"(</body>
</rml>
)";

	ElementDocument* document = context->LoadDocumentFromMemory(document_rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	Element* leaf = document->GetElementById("leaf");
	REQUIRE(leaf);
	CHECK(leaf->GetBox().GetSize().x == doctest::Approx(40.f));
	CHECK(leaf->GetBox().GetSize().y == doctest::Approx(20.f));

	Element* outer = document->GetElementById("lvl_0");
	REQUIRE(outer);
	// Outer row container has auto width (fills body = 800px minus its own 2px padding) and auto height = leaf(20) + 15 inner 2px paddings.
	CHECK(outer->GetBox().GetSize().y == doctest::Approx(20.f + float(depth - 1) * 2.f));

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("FlexFormatting.wrapped_text_cards")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	ElementDocument* document = context->LoadDocumentFromMemory(R"(<rml><head>
		<link type="text/rcss" href="/assets/rml.rcss"/>
		<style>
			body { width: 700px; height: 500px; font-family: LatoLatin; font-size: 16px; }
			#grid { display: flex; flex-wrap: wrap; width: 310px; gap: 10px; justify-content: space-between; }
			.card { display: flex; flex-direction: column; width: 140px; height: 100px; padding: 4px; box-sizing: border-box; }
			.label { padding: 2px; border: 1px #ccc; }
			.filler { display: none; }
		</style>
	</head><body>
		<div id="grid">
			<div class="card"><div class="label">Title</div><div class="label">Subtitle</div></div>
			<div class="card">
				<div class="label">Title<span class="filler"/></div>
				<div class="label">Subtitle<span class="filler"/></div>
			</div>
			<div class="card"/>
		</div>
	</body></rml>)");
	REQUIRE(document);
	document->Show();
	Element* grid = document->GetElementById("grid");
	REQUIRE(grid);
	REQUIRE(grid->GetNumChildren() == 3);
	Element* first = grid->GetChild(0);
	Element* reference = grid->GetChild(1);
	REQUIRE(first->GetNumChildren() == 2);
	REQUIRE(reference->GetNumChildren() == 2);
	auto* title = rmlui_dynamic_cast<ElementText*>(first->GetFirstChild()->GetFirstChild());
	auto* reference_title = rmlui_dynamic_cast<ElementText*>(reference->GetFirstChild()->GetFirstChild());
	REQUIRE(title);
	REQUIRE(reference_title);

	// An extra display:none child keeps the reference card on the general formatting path.
	auto compare_cards = [&] {
		context->Update();
		CHECK(first->GetBaseline() == doctest::Approx(reference->GetBaseline()));
		for (int i = 0; i < 2; ++i)
		{
			Element* a = first->GetChild(i);
			Element* b = reference->GetChild(i);
			CHECK(a->GetBox() == b->GetBox());
			CHECK(a->GetRelativeOffset() == b->GetRelativeOffset());
			CHECK(a->GetScrollWidth() == b->GetScrollWidth());
		}
		REQUIRE(title->GetLines().size() == reference_title->GetLines().size());
		for (size_t i = 0; i < title->GetLines().size(); ++i)
		{
			CHECK(title->GetLines()[i].text == reference_title->GetLines()[i].text);
			CHECK(title->GetLines()[i].position == reference_title->GetLines()[i].position);
		}
	};

	compare_cards();
	CHECK(title->GetLines().size() == 1);
	CHECK(reference->GetRelativeOffset(BoxArea::Border) == Vector2f(170, 0));
	CHECK(grid->GetChild(2)->GetRelativeOffset(BoxArea::Border) == Vector2f(0, 110));

	grid->SetProperty("width", "280px");
	title->SetText("A longer title that wraps onto several lines");
	reference_title->SetText(title->GetText());
	compare_cards();
	CHECK(title->GetLines().size() > 1);
	CHECK(reference->GetRelativeOffset(BoxArea::Border) == Vector2f(0, 110));

	grid->SetProperty("width", "440px");
	title->SetText("New");
	reference_title->SetText(title->GetText());
	first->GetFirstChild()->SetProperty("flex-grow", "1");
	reference->GetFirstChild()->SetProperty("flex-grow", "1");
	compare_cards();
	CHECK(title->GetLines().size() == 1);
	CHECK(grid->GetChild(2)->GetRelativeOffset(BoxArea::Border) == Vector2f(300, 0));

	// A non-stretched label gets a separate shrink-to-fit measurement.
	first->SetProperty("align-items", "flex-start");
	reference->SetProperty("align-items", "flex-start");
	compare_cards();
	CHECK(first->GetFirstChild()->GetBox().GetSize().x < first->GetBox().GetSize().x);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("FlexFormatting.direct_text_nodes")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	static const String rml = R"(<rml><head>
		<link type="text/rcss" href="/assets/rml.rcss"/>
		<style>
			body { font-family: LatoLatin; font-size: 16px; width: 600px; height: 400px; }
			.flex_row { display: flex; flex-direction: row; padding: 6px; width: 300px; }
			.flex_narrow { display: flex; flex-direction: row; width: 70px; text-align: center; }
			.flex_inline { display: inline-flex; padding: 4px; }
			.flex_gap { display: flex; flex-direction: row; gap: 20px; width: 300px; }
			.pill { width: 40px; height: 20px; }
		</style>
	</head><body>
		<div class="flex_row" id="direct">Hello Flex World</div>
		<div class="flex_row" id="wrapped"><span id="wrap_span">Hello Flex World</span></div>
		<div class="flex_narrow" id="narrow_direct">Alpha Beta Gamma</div>
		<div class="flex_narrow" id="narrow_wrapped"><span>Alpha Beta Gamma</span></div>
		<div class="flex_inline" id="inline_direct">Inline Flex Text</div>
		<div class="flex_inline" id="inline_wrapped"><span>Inline Flex Text</span></div>
		<div class="flex_gap" id="gap_box"><div class="pill" id="p1"/>   <div class="pill" id="p2"/></div>
	</body></rml>)";

	ElementDocument* document = context->LoadDocumentFromMemory(rml);
	REQUIRE(document);
	document->Show();
	TestsShell::RenderLoop();

	// Single-line direct text node matches wrapped <span> box dimensions AND exact screen baseline position.
	Element* direct = document->GetElementById("direct");
	Element* wrapped = document->GetElementById("wrapped");
	REQUIRE(direct);
	REQUIRE(wrapped);
	CHECK(direct->GetBox().GetSize().y == doctest::Approx(wrapped->GetBox().GetSize().y));
	CHECK(direct->GetBox().GetSize().y > 0.f);

	auto* direct_text = rmlui_dynamic_cast<ElementText*>(direct->GetFirstChild());
	auto* wrapped_text = rmlui_dynamic_cast<ElementText*>(wrapped->GetFirstChild()->GetFirstChild());
	REQUIRE(direct_text);
	REQUIRE(wrapped_text);
	REQUIRE(direct_text->GetLines().size() == 1);
	REQUIRE(wrapped_text->GetLines().size() == 1);
	CHECK(direct_text->GetBox().GetSize().x == doctest::Approx(wrapped_text->GetParentNode()->GetBox().GetSize().x));
	CHECK(direct_text->GetBox().GetSize().y == doctest::Approx(wrapped_text->GetParentNode()->GetBox().GetSize().y));
	// Baseline relative to container top must match wrapped <span> bit-for-bit (regression check against PR #940 shift bug).
	const Vector2f direct_baseline = (direct_text->GetAbsoluteOffset() + direct_text->GetLines()[0].position) - direct->GetAbsoluteOffset();
	const Vector2f wrapped_baseline = (wrapped_text->GetAbsoluteOffset() + wrapped_text->GetLines()[0].position) - wrapped->GetAbsoluteOffset();
	CHECK(direct_baseline.x == doctest::Approx(wrapped_baseline.x));
	CHECK(direct_baseline.y == doctest::Approx(wrapped_baseline.y));

	// Multi-line wrapping + text-align: center matches wrapped <span> on every line.
	Element* narrow_direct = document->GetElementById("narrow_direct");
	Element* narrow_wrapped = document->GetElementById("narrow_wrapped");
	auto* narrow_d_text = rmlui_dynamic_cast<ElementText*>(narrow_direct->GetFirstChild());
	auto* narrow_w_text = rmlui_dynamic_cast<ElementText*>(narrow_wrapped->GetFirstChild()->GetFirstChild());
	REQUIRE(narrow_d_text);
	REQUIRE(narrow_w_text);
	CHECK(narrow_d_text->GetLines().size() >= 2);
	REQUIRE(narrow_d_text->GetLines().size() == narrow_w_text->GetLines().size());
	for (size_t i = 0; i < narrow_d_text->GetLines().size(); i++)
	{
		const Vector2f d_pos = (narrow_d_text->GetAbsoluteOffset() + narrow_d_text->GetLines()[i].position) - narrow_direct->GetAbsoluteOffset();
		const Vector2f w_pos = (narrow_w_text->GetAbsoluteOffset() + narrow_w_text->GetLines()[i].position) - narrow_wrapped->GetAbsoluteOffset();
		CHECK(d_pos.x == doctest::Approx(w_pos.x));
		CHECK(d_pos.y == doctest::Approx(w_pos.y));
	}

	// inline-flex shrink-to-fit width and height with direct text match wrapped <span>.
	Element* inline_direct = document->GetElementById("inline_direct");
	Element* inline_wrapped = document->GetElementById("inline_wrapped");
	CHECK(inline_direct->GetBox().GetSize().x == doctest::Approx(inline_wrapped->GetBox().GetSize().x));
	CHECK(inline_direct->GetBox().GetSize().y == doctest::Approx(inline_wrapped->GetBox().GetSize().y));
	CHECK(inline_direct->GetBox().GetSize().x > 40.f);

	// Whitespace-only direct text between flex items must not generate a phantom flex item or extra gap.
	Element* p1 = document->GetElementById("p1");
	Element* p2 = document->GetElementById("p2");
	REQUIRE(p1);
	REQUIRE(p2);
	CHECK(p2->GetAbsoluteLeft() - p1->GetAbsoluteLeft() == doctest::Approx(60.f)); // 40px pill + 20px single gap

	document->Close();
	TestsShell::ShutdownShell();
}
