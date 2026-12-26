#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/RenderManager.h>
#include <doctest.h>

using namespace Rml;

namespace {

class LayerTrackingRenderInterface : public TestsRenderInterface {
public:
	void EnableScissorRegion(bool enable) override
	{
		TestsRenderInterface::EnableScissorRegion(enable);
		scissor_enabled = enable;
		if (!enable)
			current_scissor = Rectanglei::MakeInvalid();
	}

	void EnableClipMask(bool enable) override
	{
		TestsRenderInterface::EnableClipMask(enable);
		clip_mask_enabled = enable;
	}

	void RenderToClipMask(ClipMaskOperation operation, CompiledGeometryHandle geometry, Vector2f translation) override
	{
		TestsRenderInterface::RenderToClipMask(operation, geometry, translation);
		clip_mask_scissor_enabled_states.push_back(scissor_enabled);
	}

	void SetScissorRegion(Rectanglei region) override
	{
		TestsRenderInterface::SetScissorRegion(region);
		current_scissor = region;
		submitted_scissors.push_back(region);
	}

	void RenderGeometry(CompiledGeometryHandle geometry, Vector2f translation, TextureHandle texture) override
	{
		TestsRenderInterface::RenderGeometry(geometry, translation, texture);
		rendered_scissors.push_back(scissor_enabled ? current_scissor : Rectanglei::MakeInvalid());
	}

	LayerHandle PushLayer() override
	{
		push_layer_count += 1;
		pushed_layer_scissors.push_back(scissor_enabled ? current_scissor : Rectanglei::MakeInvalid());
		++layer_depth;
		return static_cast<LayerHandle>(layer_depth);
	}

	void CompositeLayers(LayerHandle /*source*/, LayerHandle /*destination*/, BlendMode /*blend_mode*/,
		Span<const CompiledFilterHandle> /*filters*/) override
	{
		composite_layers_count += 1;
	}

	void PopLayer() override
	{
		pop_layer_count += 1;
		if (layer_depth > 0)
			--layer_depth;
	}

	CompiledFilterHandle SaveLayerAsMaskImage() override
	{
		save_mask_count += 1;
		return CompileFilter("mask-image", {});
	}

	void ResetLayerTracking()
	{
		push_layer_count = 0;
		pop_layer_count = 0;
		composite_layers_count = 0;
		save_mask_count = 0;
		pushed_layer_scissors.clear();
		submitted_scissors.clear();
		rendered_scissors.clear();
		clip_mask_scissor_enabled_states.clear();
		ResetCounters();
	}

	size_t push_layer_count = 0;
	size_t pop_layer_count = 0;
	size_t composite_layers_count = 0;
	size_t save_mask_count = 0;
	size_t layer_depth = 0;
	bool scissor_enabled = false;
	bool clip_mask_enabled = false;
	Rectanglei current_scissor = Rectanglei::MakeInvalid();
	Vector<Rectanglei> pushed_layer_scissors;
	Vector<Rectanglei> submitted_scissors;
	Vector<Rectanglei> rendered_scissors;
	Vector<bool> clip_mask_scissor_enabled_states;
};

} // namespace

TEST_CASE("render_culling.scroll_viewport_and_edge_cases")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);
	TestsRenderInterface* render_interface = TestsShell::GetTestsRenderInterface();
	if (!render_interface)
		return;

	SUBCASE("Offscreen scroll rows are culled")
	{
		String rml = R"(<rml><head><style>
			body { font-family: LatoLatin; font-size: 14px; width: 600px; height: 400px; }
			#sc { display: block; width: 400px; height: 150px; overflow-y: scroll; border: 1px #444; background-color: #111; }
			.row { display: block; height: 30px; background-color: #234; border-bottom: 1px #555; }
		</style></head><body><div id="sc">)";
		for (int i = 0; i < 80; ++i)
			rml += "<div class=\"row\">Row " + ToString(i) + "</div>";
		rml += "</div></body></rml>";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();

		context->Update();
		render_interface->ResetCounters();
		context->Render();

		const RenderFrameStats stats_top = context->GetRenderManager().GetFrameStats();
		const auto counters_top = render_interface->GetCounters();

		// Only ~5-6 rows intersect the 150px viewport; most of the 80 rows (and their text nodes) must be culled.
		CHECK(stats_top.culled_elements >= 100);
		CHECK(counters_top.render_geometry < 30);
		CHECK(counters_top.render_geometry > 0);

		// Scrolling down reveals lower rows and keeps draw count bounded to the visible window.
		Element* sc = doc->GetElementById("sc");
		REQUIRE(sc);
		sc->SetScrollTop(1200.f);
		context->Update();
		render_interface->ResetCounters();
		context->Render();

		const RenderFrameStats stats_mid = context->GetRenderManager().GetFrameStats();
		const auto counters_mid = render_interface->GetCounters();
		CHECK(stats_mid.culled_elements >= 100);
		CHECK(counters_mid.render_geometry < 30);
		CHECK(counters_mid.render_geometry > 0);

		doc->Close();
	}

	SUBCASE("Transformed, overflow-visible, and box-shadow elements are never wrongly culled")
	{
		static const String edge_rml = R"(<rml><head><style>
			body { width: 800px; height: 600px; }
			#moved_in {
				position: absolute;
				left: 10px;
				top: 2000px;
				width: 100px;
				height: 50px;
				background-color: #f00;
				transform: translateY(-1950px);
			}
			#overflow_parent {
				position: absolute;
				left: 10px;
				top: -200px;
				width: 100px;
				height: 50px;
				overflow: visible;
			}
			#overflow_child {
				position: relative;
				top: 250px;
				width: 80px;
				height: 40px;
				background-color: #0f0;
			}
			#shadow_edge {
				position: absolute;
				left: 10px;
				top: -30px;
				width: 100px;
				height: 20px;
				background-color: #00f;
				box-shadow: 0px 25px 10px #000;
			}
		</style></head><body>
			<div id="moved_in"/>
			<div id="overflow_parent"><div id="overflow_child"/></div>
			<div id="shadow_edge"/>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(edge_rml);
		REQUIRE(doc);
		doc->Show();

		context->Update();
		render_interface->ResetCounters();
		context->Render();

		// All 3 visible visuals (#moved_in via transform, #overflow_child via overflow:visible, #shadow_edge via box-shadow) must render.
		CHECK(render_interface->GetCounters().render_geometry >= 3);

		doc->Close();
	}

	SUBCASE("Unused clip masks on empty or culled rounded containers are skipped")
	{
		static const String clip_rml = R"(<rml><head><style>
			body { width: 800px; height: 600px; }
			.rounded_empty {
				display: block;
				width: 120px;
				height: 40px;
				overflow: hidden;
				border-radius: 12px;
			}
			.empty_child {
				display: block;
				width: 0px;
				height: 20px;
			}
		</style></head><body>
			<div class="rounded_empty"><div class="empty_child"/></div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(clip_rml);
		REQUIRE(doc);
		doc->Show();

		context->Update();
		render_interface->ResetCounters();
		context->Render();

		// Neither the rounded parent nor its zero-size transparent child issues any clipped geometry, so no stencil pass is needed.
		CHECK(render_interface->GetCounters().render_to_clip_mask == 0);
		CHECK(context->GetRenderManager().GetFrameStats().applied_clip_masks == 0);

		doc->Close();
	}

	TestsShell::ShutdownShell();
}

TEST_CASE("render_culling.offscreen_layers_and_tight_layer_bounds")
{
	TestsSystemInterface system_interface;
	LayerTrackingRenderInterface render_interface;
	SetSystemInterface(&system_interface);
	SetRenderInterface(&render_interface);
	REQUIRE(Rml::Initialise());

	Context* context = Rml::CreateContext("layer_culling", Vector2i(1024, 768));
	REQUIRE(context);

	static const String layers_rml = R"(<rml><head><style>
		body { width: 1024px; height: 768px; }
		#sc { display: block; width: 400px; height: 200px; overflow-y: scroll; }
		.visible_fx {
			display: block;
			width: 120px;
			height: 40px;
			margin: 10px;
			background-color: #38bdf8;
			filter: opacity(0.75);
		}
		.spacer { display: block; height: 600px; }
		.offscreen_fx {
			display: block;
			width: 120px;
			height: 40px;
			background-color: #f43f5e;
			filter: opacity(0.5);
			backdrop-filter: blur(4px);
		}
	</style></head><body>
		<div id="sc">
			<div class="visible_fx"/>
			<div class="spacer"/>
			<div class="offscreen_fx"/>
		</div>
	</body></rml>)";

	ElementDocument* doc = context->LoadDocumentFromMemory(layers_rml);
	REQUIRE(doc);
	doc->Show();
	context->Update();

	render_interface.ResetLayerTracking();
	context->Render();

	const RenderFrameStats stats = context->GetRenderManager().GetFrameStats();

	// Visible filtered element pushes 1 layer with tight bounds strictly smaller than the 1024x768 viewport.
	CHECK(render_interface.push_layer_count == 1);
	CHECK(render_interface.pop_layer_count == 1);
	CHECK(render_interface.composite_layers_count == 1);
	REQUIRE(render_interface.pushed_layer_scissors.size() == 1);
	const Rectanglei tight_bounds = render_interface.pushed_layer_scissors[0];
	CHECK(tight_bounds.Valid());
	CHECK(tight_bounds.Width() > 0);
	CHECK(tight_bounds.Height() > 0);
	CHECK(tight_bounds.Width() < 300);
	CHECK(tight_bounds.Height() < 150);

	// Offscreen filtered + backdrop-filtered element skips layer pushes completely.
	CHECK(stats.skipped_empty_layers >= 1);

	doc->Close();
	Rml::RemoveContext("layer_culling");
	Rml::Shutdown();
}

TEST_CASE("render_culling.nested_clip_and_stencil_safety")
{
	TestsSystemInterface system_interface;
	LayerTrackingRenderInterface render_interface;
	SetSystemInterface(&system_interface);
	SetRenderInterface(&render_interface);
	REQUIRE(Rml::Initialise());

	Context* context = Rml::CreateContext("nested_clip", Vector2i(800, 600));
	REQUIRE(context);

	SUBCASE("Disjoint nested clip: always regions cull completely without submitting empty scissors")
	{
		static const String disjoint_rml = R"(<rml><head><style>
			body { display: block; width: 800px; height: 600px; }
			div { display: block; }
			#outer {
				position: absolute; left: 0px; top: 0px; width: 200px; height: 100px;
				overflow: hidden; clip: always;
			}
			#inner_disjoint {
				position: absolute; left: 0px; top: 200px; width: 150px; height: 80px;
				overflow: hidden; clip: always;
			}
			#culled_leaf {
				width: 100px; height: 50px; background-color: #f00;
			}
			#escaped_leaf {
				position: absolute; left: 0px; top: 0px; width: 40px; height: 40px;
				background-color: #0f0; clip: none;
			}
		</style></head><body>
			<div id="outer">
				<div id="inner_disjoint">
					<div id="culled_leaf"/>
					<div id="escaped_leaf"/>
				</div>
			</div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(disjoint_rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		render_interface.ResetLayerTracking();
		context->Render();

		// Only #escaped_leaf (clip: none) should render; #culled_leaf inside disjoint nested clip is skipped.
		CHECK(render_interface.GetCounters().render_geometry == 1);
		// Zero-area or out-of-viewport scissors must never be dispatched to the render interface.
		for (const Rectanglei& scissor : render_interface.submitted_scissors)
		{
			CHECK(scissor.Left() >= 0);
			CHECK(scissor.Top() >= 0);
			CHECK(scissor.Right() <= 800);
			CHECK(scissor.Bottom() <= 600);
			CHECK(scissor.Width() > 0);
			CHECK(scissor.Height() > 0);
		}

		doc->Close();
	}

	SUBCASE("Lazy rounded ancestor clip mask disables child scissor during stencil write and restores it for draw")
	{
		static const String stencil_rml = R"(<rml><head><style>
			body { display: block; width: 800px; height: 600px; }
			div { display: block; }
			#rounded {
				position: relative; width: 300px; height: 200px;
				overflow: hidden; border-radius: 16px; clip: always;
			}
			#narrow_child {
				position: relative; width: 80px; height: 60px;
				overflow: hidden; clip: always;
			}
			#narrow_leaf {
				width: 120px; height: 80px; background-color: #0af;
			}
			#sibling_leaf {
				position: relative; width: 250px; height: 80px; background-color: #fa0;
			}
		</style></head><body>
			<div id="rounded">
				<div id="narrow_child"><div id="narrow_leaf"/></div>
				<div id="sibling_leaf"/>
			</div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(stencil_rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		render_interface.ResetLayerTracking();
		context->Render();

		REQUIRE(!render_interface.clip_mask_scissor_enabled_states.empty());
		for (bool scissor_was_enabled : render_interface.clip_mask_scissor_enabled_states)
			CHECK(!scissor_was_enabled);

		// Both #narrow_leaf (clipped to 80x60) and #sibling_leaf (clipped to 300x200) must render with restored scissors.
		REQUIRE(render_interface.rendered_scissors.size() == 2);
		const Rectanglei s0 = render_interface.rendered_scissors[0];
		const Rectanglei s1 = render_interface.rendered_scissors[1];
		INFO("s0=", s0.Left(), ",", s0.Top(), ",", s0.Right(), ",", s0.Bottom());
		INFO("s1=", s1.Left(), ",", s1.Top(), ",", s1.Right(), ",", s1.Bottom());
		CHECK(s0 == Rectanglei::FromPositionSize({0, 0}, {80, 60}));
		CHECK(s1 == Rectanglei::FromPositionSize({0, 0}, {300, 200}));

		doc->Close();
	}

	SUBCASE("Zero-sized transformed overflow:hidden ancestor clips its children completely")
	{
		static const String zero_transform_rml = R"(<rml><head><style>
			body { display: block; width: 800px; height: 600px; }
			div { display: block; }
			#zero_clip {
				width: 0px; height: 60px; overflow: hidden;
				transform: translateX(40px);
			}
			#child {
				width: 100px; height: 50px; background-color: #f0f;
			}
		</style></head><body>
			<div id="zero_clip"><div id="child"/></div>
		</body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(zero_transform_rml);
		REQUIRE(doc);
		doc->Show();
		context->Update();

		render_interface.ResetLayerTracking();
		context->Render();

		CHECK(render_interface.GetCounters().render_geometry == 0);
		CHECK(render_interface.GetCounters().render_to_clip_mask == 0);

		doc->Close();
	}

	Rml::RemoveContext("nested_clip");
	Rml::Shutdown();
}
