#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/FontEffect.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <doctest.h>

using namespace Rml;

namespace {

class RecordingFontEngineInterface : public FontEngineInterface {
public:
	FontFaceHandle GetFontFaceHandle(const String& /*family*/, Style::FontStyle /*style*/, Style::FontWeight /*weight*/, int size) override
	{
		return static_cast<FontFaceHandle>(size > 0 ? size : 16);
	}

	FontEffectsHandle PrepareFontEffects(FontFaceHandle /*handle*/, const FontEffectList& font_effects) override
	{
		last_effects = font_effects;
		return ++next_handle;
	}

	const FontMetrics& GetFontMetrics(FontFaceHandle /*handle*/) override { return metrics; }
	int GetStringWidth(FontFaceHandle /*handle*/, StringView string, const TextShapingContext& /*context*/, Character /*prior*/) override
	{
		return static_cast<int>(string.size()) * 8;
	}
	int GenerateString(RenderManager& /*rm*/, FontFaceHandle /*face*/, FontEffectsHandle /*fx*/, StringView string, Vector2f /*pos*/,
		ColourbPremultiplied /*colour*/, float /*opacity*/, const TextShapingContext& /*ctx*/, TexturedMeshList& /*mesh_list*/) override
	{
		return static_cast<int>(string.size()) * 8;
	}

	FontMetrics metrics = []() {
		FontMetrics m{};
		m.size = 16;
		m.ascent = 12.f;
		m.descent = 4.f;
		m.line_spacing = 18.f;
		return m;
	}();
	FontEffectList last_effects;
	FontEffectsHandle next_handle = 1;
};

} // namespace

TEST_CASE("font_effect.dp_and_length_units")
{
	TestsSystemInterface system_interface;
	TestsRenderInterface render_interface;
	RecordingFontEngineInterface font_engine;
	SetSystemInterface(&system_interface);
	SetRenderInterface(&render_interface);
	SetFontEngineInterface(&font_engine);
	REQUIRE(Rml::Initialise());

	Context* context = Rml::CreateContext("font_effect_units", Vector2i(800, 600));
	REQUIRE(context);

	FontGlyph dummy_glyph{};
	dummy_glyph.bitmap_dimensions = Vector2i(10, 12);
	dummy_glyph.color_format = ColorFormat::A8;

	SUBCASE("dp units rescale outline, shadow, blur, and glow on dp-ratio change with fixed px font-size")
	{
		static const String rml = R"(<rml><head><style>
			body { font-size: 16px; width: 400px; height: 200px; }
			#target {
				font-size: 16px;
				font-effect: outline(2dp #000), shadow(2dp 3dp #111), blur(2dp #222), glow(2dp 1dp 1dp 2dp #333);
			}
		</style></head><body><p id="target">Hello</p></body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();

		// 1x DPI: outline=2, shadow=(2,3), blur=2, glow=(outline=2, blur=1 => combined=3, offset=(1,2))
		context->SetDensityIndependentPixelRatio(1.0f);
		context->Update();
		context->Render();

		REQUIRE(font_engine.last_effects.size() == 4);
		{
			Vector2i o(0, 0), d(10, 12);
			CHECK(font_engine.last_effects[0]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-2, -2));
			CHECK(d == Vector2i(14, 16));

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[1]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(2, 3));

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[2]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-2, -2));
			CHECK(d == Vector2i(14, 16));

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[3]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(1 - 3, 2 - 3));
			CHECK(d == Vector2i(16, 18));
		}

		const size_t fp_outline_1x = font_engine.last_effects[0]->GetFingerprint();

		// 2x DPI (same 16px font-size!): outline=4, shadow=(4,6), blur=4, glow=(outline=4, blur=2 => combined=6, offset=(2,4))
		context->SetDensityIndependentPixelRatio(2.0f);
		context->Update();
		context->Render();

		REQUIRE(font_engine.last_effects.size() == 4);
		{
			Vector2i o(0, 0), d(10, 12);
			CHECK(font_engine.last_effects[0]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-4, -4));
			CHECK(d == Vector2i(18, 20));
			CHECK(font_engine.last_effects[0]->GetFingerprint() != fp_outline_1x);

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[1]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(4, 6));

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[2]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-4, -4));
			CHECK(d == Vector2i(18, 20));

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[3]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(2 - 6, 4 - 6));
			CHECK(d == Vector2i(22, 24));
		}

		doc->Close();
	}

	SUBCASE("em and rem units resolve dynamically against font-size and document root font-size")
	{
		static const String rml = R"(<rml><head><style>
			body { font-size: 10px; width: 400px; height: 200px; }
			#target {
				font-size: 16px;
				font-effect: outline(0.25em #000), shadow(0.5rem 0px #000);
			}
		</style></head><body><p id="target">Scale</p></body></rml>)";

		ElementDocument* doc = context->LoadDocumentFromMemory(rml);
		REQUIRE(doc);
		doc->Show();
		context->SetDensityIndependentPixelRatio(1.0f);
		context->Update();
		context->Render();

		REQUIRE(font_engine.last_effects.size() == 2);
		{
			Vector2i o(0, 0), d(10, 12);
			CHECK(font_engine.last_effects[0]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-4, -4)); // 0.25 * 16px = 4px

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[1]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(5, 0)); // 0.5 * 10px = 5px
		}

		Element* target = doc->GetElementById("target");
		REQUIRE(target);
		target->SetProperty("font-size", "32px");
		doc->SetProperty("font-size", "20px");
		context->Update();
		context->Render();

		REQUIRE(font_engine.last_effects.size() == 2);
		{
			Vector2i o(0, 0), d(10, 12);
			CHECK(font_engine.last_effects[0]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(-8, -8)); // 0.25 * 32px = 8px

			o = {0, 0};
			d = {10, 12};
			CHECK(font_engine.last_effects[1]->GetGlyphMetrics(o, d, dummy_glyph));
			CHECK(o == Vector2i(10, 0)); // 0.5 * 20px = 10px
		}

		doc->Close();
	}

	Rml::RemoveContext("font_effect_units");
	Rml::Shutdown();
}

TEST_CASE("font_effect.default_engine_layer_deduplication_and_dpi")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	static const String rml = R"(<rml><head><style>
		body { font-family: LatoLatin; font-size: 16px; width: 400px; height: 200px; }
		p { font-effect: outline(2dp #f00); }
	</style></head><body><p id="a">Alpha</p><p id="b">Beta</p></body></rml>)";

	ElementDocument* doc = context->LoadDocumentFromMemory(rml);
	REQUIRE(doc);
	doc->Show();

	context->SetDensityIndependentPixelRatio(1.0f);
	context->Update();
	context->Render();

	context->SetDensityIndependentPixelRatio(2.0f);
	context->Update();
	context->Render();

	// Switching back to 1x DPI should cleanly reuse the previously cached 1x layer configuration without errors.
	context->SetDensityIndependentPixelRatio(1.0f);
	context->Update();
	context->Render();

	doc->Close();
	TestsShell::ShutdownShell();
}
