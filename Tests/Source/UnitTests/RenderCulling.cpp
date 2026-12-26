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

	void SetScissorRegion(Rectanglei region) override
	{
		TestsRenderInterface::SetScissorRegion(region);
		current_scissor = region;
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
		ResetCounters();
	}

	size_t push_layer_count = 0;
	size_t pop_layer_count = 0;
	size_t composite_layers_count = 0;
	size_t save_mask_count = 0;
	size_t layer_depth = 0;
	bool scissor_enabled = false;
	Rectanglei current_scissor = Rectanglei::MakeInvalid();
	Vector<Rectanglei> pushed_layer_scissors;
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
