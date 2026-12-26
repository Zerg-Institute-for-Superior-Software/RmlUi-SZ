#include <RmlUi_Renderer_Batcher.h>
#include <doctest.h>

using namespace Rml;
using namespace Rml::Backend;

namespace {

void MakeQuad(Vector<Vertex>& vertices, Vector<int>& indices, float w, float h, ColourbPremultiplied c = ColourbPremultiplied(255))
{
	vertices = {
		{{0.f, 0.f}, c, {0.f, 0.f}},
		{{w, 0.f}, c, {1.f, 0.f}},
		{{w, h}, c, {1.f, 1.f}},
		{{0.f, h}, c, {0.f, 1.f}},
	};
	indices = {0, 1, 2, 0, 2, 3};
}

} // namespace

TEST_CASE("draw_batcher.coalescing_and_translation_baking")
{
	DrawBatcher batcher;
	batcher.BeginFrame();

	Vector<Vertex> quad_v;
	Vector<int> quad_i;
	MakeQuad(quad_v, quad_i, 32.f, 16.f);

	// 200 consecutive draws sharing texture, scissor, transform, and stencil state coalesce into 1 draw call.
	BatchKey key;
	key.texture = static_cast<TextureHandle>(42);
	key.scissor = Rectanglei::FromPositionSize({0, 0}, {800, 600});
	key.transform_id = batcher.GetCurrentTransformId();
	key.pipeline_tag = 1;
	key.stencil_ref = 0;

	for (int i = 0; i < 200; ++i)
	{
		REQUIRE(batcher.Submit(quad_v, quad_i, Vector2f(float(i * 10), float(i * 2)), key));
	}

	CHECK(batcher.HasPendingDraws());
	CHECK(batcher.ReferencesTexture(static_cast<TextureHandle>(42)));
	CHECK_FALSE(batcher.ReferencesTexture(static_cast<TextureHandle>(99)));

	uint32_t emitted_draws = 0;
	batcher.Flush([&](Span<const Vertex> verts, Span<const uint32_t> inds, Span<const BatchCommand> cmds, const DrawBatcher&) {
		REQUIRE(cmds.size() == 1);
		emitted_draws = static_cast<uint32_t>(cmds.size());
		CHECK(cmds[0].first_index == 0);
		CHECK(cmds[0].index_count == 200u * 6u);
		REQUIRE(verts.size() == 200u * 4u);
		REQUIRE(inds.size() == 200u * 6u);

		// Verify translation baking on first and last quad.
		CHECK(verts[0].position == Vector2f(0.f, 0.f));
		CHECK(verts[2].position == Vector2f(32.f, 16.f));
		CHECK(verts[199 * 4 + 0].position == Vector2f(1990.f, 398.f));
		CHECK(verts[199 * 4 + 2].position == Vector2f(2022.f, 414.f));

		// Verify index rebasing on the 199th quad.
		CHECK(inds[199 * 6 + 0] == 199u * 4u + 0u);
		CHECK(inds[199 * 6 + 5] == 199u * 4u + 3u);
	});

	CHECK(emitted_draws == 1);
	CHECK_FALSE(batcher.HasPendingDraws());
	CHECK(batcher.GetCurrentFrameStats().submitted_draws == 200);
	CHECK(batcher.GetCurrentFrameStats().batched_draw_calls == 1);
	CHECK(batcher.GetCurrentFrameStats().flush_count == 1);
}

TEST_CASE("draw_batcher.state_boundaries_preserve_order")
{
	DrawBatcher batcher;
	batcher.BeginFrame();

	Vector<Vertex> quad_v;
	Vector<int> quad_i;
	MakeQuad(quad_v, quad_i, 10.f, 10.f);

	const TextureHandle white_tex = static_cast<TextureHandle>(1);
	const TextureHandle font_tex = static_cast<TextureHandle>(2);

	BatchKey k_white;
	k_white.texture = white_tex;
	k_white.scissor = Rectanglei::FromPositionSize({0, 0}, {500, 500});
	k_white.transform_id = batcher.GetCurrentTransformId();
	k_white.pipeline_tag = 1;

	BatchKey k_font = k_white;
	k_font.texture = font_tex;

	BatchKey k_scissor = k_font;
	k_scissor.scissor = Rectanglei::FromPositionSize({10, 10}, {200, 200});

	BatchKey k_stencil = k_scissor;
	k_stencil.pipeline_tag = 2;
	k_stencil.stencil_ref = 1;

	const Matrix4f rotated = Matrix4f::RotateZ(0.5f);
	BatchKey k_transform = k_stencil;
	k_transform.transform_id = batcher.SetTransform(rotated);

	// 2 white -> 3 font -> 2 scissor -> 1 stencil -> 2 transformed -> 1 back to white (cannot merge with first white due to painter's order!)
	REQUIRE(batcher.Submit(quad_v, quad_i, {0.f, 0.f}, k_white));
	REQUIRE(batcher.Submit(quad_v, quad_i, {10.f, 0.f}, k_white));
	REQUIRE(batcher.Submit(quad_v, quad_i, {20.f, 0.f}, k_font));
	REQUIRE(batcher.Submit(quad_v, quad_i, {30.f, 0.f}, k_font));
	REQUIRE(batcher.Submit(quad_v, quad_i, {40.f, 0.f}, k_font));
	REQUIRE(batcher.Submit(quad_v, quad_i, {50.f, 0.f}, k_scissor));
	REQUIRE(batcher.Submit(quad_v, quad_i, {60.f, 0.f}, k_scissor));
	REQUIRE(batcher.Submit(quad_v, quad_i, {70.f, 0.f}, k_stencil));
	REQUIRE(batcher.Submit(quad_v, quad_i, {80.f, 0.f}, k_transform));
	REQUIRE(batcher.Submit(quad_v, quad_i, {90.f, 0.f}, k_transform));

	k_white.transform_id = batcher.SetTransform(Matrix4f::Identity());
	REQUIRE(batcher.Submit(quad_v, quad_i, {100.f, 0.f}, k_white));

	batcher.Flush([&](Span<const Vertex>, Span<const uint32_t>, Span<const BatchCommand> cmds, const DrawBatcher& b) {
		REQUIRE(cmds.size() == 6);
		CHECK(cmds[0].index_count == 12);
		CHECK(cmds[0].key.texture == white_tex);
		CHECK(cmds[1].index_count == 18);
		CHECK(cmds[1].key.texture == font_tex);
		CHECK(cmds[2].index_count == 12);
		CHECK(cmds[2].key.scissor == k_scissor.scissor);
		CHECK(cmds[3].index_count == 6);
		CHECK(cmds[3].key.stencil_ref == 1);
		CHECK(cmds[4].index_count == 12);
		CHECK(b.GetTransform(cmds[4].key.transform_id) == rotated);
		CHECK(cmds[5].index_count == 6);
		CHECK(cmds[5].key.texture == white_tex);
		CHECK(b.GetTransform(cmds[5].key.transform_id) == Matrix4f::Identity());
	});

	CHECK(batcher.GetCurrentFrameStats().submitted_draws == 11);
	CHECK(batcher.GetCurrentFrameStats().batched_draw_calls == 6);
}

TEST_CASE("draw_batcher.capacity_split_and_overflow_safety")
{
	// Tiny capacity (10 vertices, 18 indices) forces clean split across flushes.
	DrawBatcher batcher(10, 18);
	batcher.BeginFrame();

	Vector<Vertex> quad_v;
	Vector<int> quad_i;
	MakeQuad(quad_v, quad_i, 8.f, 8.f);

	BatchKey key;
	key.texture = static_cast<TextureHandle>(7);

	uint32_t flush_calls = 0;
	for (int i = 0; i < 5; ++i)
	{
		if (!batcher.Submit(quad_v, quad_i, {float(i), 0.f}, key))
		{
			batcher.Flush([&](Span<const Vertex>, Span<const uint32_t>, Span<const BatchCommand>, const DrawBatcher&) { ++flush_calls; });
			REQUIRE(batcher.Submit(quad_v, quad_i, {float(i), 0.f}, key));
		}
	}
	batcher.Flush([&](Span<const Vertex>, Span<const uint32_t>, Span<const BatchCommand>, const DrawBatcher&) { ++flush_calls; });

	// 2 quads (8 verts) fit per flush -> 5 quads require 3 flushes (2 + 2 + 1).
	CHECK(flush_calls == 3);
	CHECK(batcher.GetCurrentFrameStats().submitted_draws == 5);
	CHECK(batcher.GetCurrentFrameStats().batched_draw_calls == 3);
	CHECK(batcher.GetCurrentFrameStats().flush_count == 3);
}
