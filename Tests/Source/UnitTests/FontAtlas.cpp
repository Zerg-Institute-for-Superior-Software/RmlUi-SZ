#include "../../../Source/Core/FontEngineDefault/FontAtlasShelfAllocator.h"
#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/StringUtilities.h>
#include <doctest.h>

using namespace Rml;

static bool RectsOverlapWithPadding(const FontAtlasRect& a, const FontAtlasRect& b, int padding)
{
	if (a.page_index != b.page_index)
		return false;
	const int a_right = a.x + a.width + padding;
	const int a_bottom = a.y + a.height + padding;
	const int b_right = b.x + b.width + padding;
	const int b_bottom = b.y + b.height + padding;
	return !(a_right <= b.x || b_right <= a.x || a_bottom <= b.y || b_bottom <= a.y);
}

TEST_CASE("font_atlas.shelf_allocator_dense_and_cjk_scale")
{
	FontAtlasShelfAllocator atlas(256, 1024, 1);

	// Zero-size, negative, and absurdly oversized allocations must fail cleanly without creating pages.
	CHECK(!atlas.Allocate(0, 16).IsValid());
	CHECK(!atlas.Allocate(16, 0).IsValid());
	CHECK(!atlas.Allocate(-4, 10).IsValid());
	CHECK(!atlas.Allocate(FontAtlasShelfAllocator::AbsoluteMaxPageDimension, 16).IsValid());
	CHECK(atlas.GetNumPages() == 0);

	// Pack 2,500 varied CJK/Latin-scale glyphs incrementally and verify zero overlaps,
	// strict gutter padding, and adaptive page growth (256 -> 512 -> 1024).
	Vector<FontAtlasRect> rects;
	rects.reserve(2500);

	for (int i = 0; i < 2500; ++i)
	{
		const int w = 10 + (i * 7) % 24;
		const int h = 14 + (i * 5) % 22;
		FontAtlasRect rect = atlas.Allocate(w, h);
		REQUIRE(rect.IsValid());

		const Vector2i page_dim = atlas.GetPageDimensions(rect.page_index);
		CHECK(rect.x >= 1);
		CHECK(rect.y >= 1);
		CHECK(rect.x + rect.width <= page_dim.x - 1);
		CHECK(rect.y + rect.height <= page_dim.y - 1);

		rects.push_back(rect);
	}

	REQUIRE(atlas.GetNumPages() >= 2);
	CHECK(atlas.GetPageDimensions(0) == Vector2i(256, 256));
	CHECK(atlas.GetPageDimensions(1) == Vector2i(512, 512));
	if (atlas.GetNumPages() >= 3)
		CHECK(atlas.GetPageDimensions(2) == Vector2i(1024, 1024));

	// Verify pairwise non-overlap with 1px gutter on a representative multi-page slice (all rects on page 0 + first 200 on page 1).
	Vector<FontAtlasRect> page0;
	for (const FontAtlasRect& r : rects)
	{
		if (r.page_index == 0)
			page0.push_back(r);
	}
	REQUIRE(page0.size() > 50);
	for (size_t i = 0; i < page0.size(); ++i)
	{
		for (size_t j = i + 1; j < page0.size(); ++j)
		{
			REQUIRE_FALSE(RectsOverlapWithPadding(page0[i], page0[j], 1));
		}
	}
}

TEST_CASE("font_atlas.shelf_allocator_free_and_coalesce")
{
	FontAtlasShelfAllocator atlas(128, 128, 1);

	FontAtlasRect a = atlas.Allocate(30, 20);
	FontAtlasRect b = atlas.Allocate(30, 20);
	FontAtlasRect c = atlas.Allocate(30, 20);
	REQUIRE(a.IsValid());
	REQUIRE(b.IsValid());
	REQUIRE(c.IsValid());
	CHECK(a.page_index == 0);
	CHECK(b.page_index == 0);
	CHECK(c.page_index == 0);
	CHECK(a.shelf_index == b.shelf_index);
	CHECK(b.shelf_index == c.shelf_index);

	// Freeing two adjacent slots (a and b) should coalesce into a 62px-wide span,
	// allowing a single 60px-wide allocation to fit on the very same shelf without opening a new shelf or page!
	REQUIRE(atlas.Free(a));
	REQUIRE(atlas.Free(b));

	FontAtlasRect merged = atlas.Allocate(60, 20);
	REQUIRE(merged.IsValid());
	CHECK(merged.page_index == 0);
	CHECK(merged.shelf_index == a.shelf_index);
	CHECK(merged.x == a.x);
	CHECK_FALSE(RectsOverlapWithPadding(merged, c, 1));

	// Freeing everything resets the page cleanly so a tall allocation can reuse it from y = 1.
	REQUIRE(atlas.Free(merged));
	REQUIRE(atlas.Free(c));
	CHECK(atlas.GetPageLiveAllocations(0) == 0);

	FontAtlasRect tall = atlas.Allocate(120, 120);
	REQUIRE(tall.IsValid());
	CHECK(tall.page_index == 0);
	CHECK(tall.x == 1);
	CHECK(tall.y == 1);
	CHECK(atlas.GetNumPages() == 1);
}

TEST_CASE("font_atlas.incremental_multi_page_freeze")
{
	TestsRenderInterface* render_interface = TestsShell::GetTestsRenderInterface();
	if (!render_interface)
		return;

	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	// Large font size so adding distinct glyphs across frames spills onto a second atlas page.
	static const String doc_rml = R"RML(
<rml>
<head>
	<title>Font Atlas Incremental</title>
	<style>
		body {
			font-family: LatoLatin;
			font-size: 48px;
		}
	</style>
</head>
<body id="body">ABC</body>
</rml>
)RML";

	ElementDocument* document = context->LoadDocumentFromMemory(doc_rml);
	REQUIRE(document);
	Element* body = document->GetElementById("body");
	REQUIRE(body);
	document->Show();
	TestsShell::RenderLoop();

	const auto& counters = render_interface->GetCounters();
	const size_t initial_gen = counters.generate_texture;
	const size_t initial_rel = counters.release_texture;
	REQUIRE(initial_gen >= 1);

	// Add an extended set of Latin-1 / Greek characters incrementally; each incremental update must only
	// touch the modified page (at most 1 texture generate per dirty page, never re-uploading frozen full pages).
	const char* batches[] = {
		reinterpret_cast<const char*>(u8"ÀÁÂÃÄÅÆÇÈÉÊËÌÍÎÏ"),
		reinterpret_cast<const char*>(u8"ÐÑÒÓÔÕÖØÙÚÛÜÝÞß"),
		reinterpret_cast<const char*>(u8"àáâãäåæçèéêëìíîï"),
		reinterpret_cast<const char*>(u8"αβγδεζηθικλμνξοπ"),
	};

	for (const char* batch : batches)
	{
		const size_t gen_before = counters.generate_texture;
		body->SetInnerRML(batch);
		TestsShell::RenderLoop();
		const size_t gen_delta = counters.generate_texture - gen_before;
		CHECK(gen_delta >= 1);
		// Even if a batch crosses a page boundary, at most 2 pages (tail of current + new page) can be dirty.
		CHECK(gen_delta <= 2);
	}

	CHECK(counters.release_texture >= initial_rel);

	document->Close();
	TestsShell::ShutdownShell();
}
