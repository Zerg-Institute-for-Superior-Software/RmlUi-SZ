#pragma once

#include <RmlUi/Core/Types.h>

#include <RmlUi/Core/Matrix4.h>
#include <RmlUi/Core/Rectangle.h>
#include <RmlUi/Core/Span.h>
#include <RmlUi/Core/Vertex.h>
#include <cstdint>
#include <limits>

namespace Rml {
namespace Backend {

struct BatchKey {
	Rml::TextureHandle texture = 0;
	Rml::Rectanglei scissor = Rml::Rectanglei::MakeInvalid();
	uint32_t transform_id = 0;
	uint8_t pipeline_tag = 0;
	uint8_t stencil_ref = 0;

	bool operator==(const BatchKey& rhs) const noexcept
	{
		return texture == rhs.texture && scissor == rhs.scissor && transform_id == rhs.transform_id && pipeline_tag == rhs.pipeline_tag &&
			stencil_ref == rhs.stencil_ref;
	}
	bool operator!=(const BatchKey& rhs) const noexcept { return !(*this == rhs); }
};

struct BatchCommand {
	uint32_t first_index = 0;
	uint32_t index_count = 0;
	BatchKey key;
};

struct BatchStats {
	uint32_t submitted_draws = 0;
	uint32_t batched_draw_calls = 0;
	uint32_t submitted_vertices = 0;
	uint32_t submitted_indices = 0;
	uint32_t flush_count = 0;
};

/**
    Backend-agnostic consecutive draw-call batcher shared by OpenGL 3, DirectX 12, and Vulkan renderers.

    Accumulates compatible RenderGeometry submissions in painter's order (strictly preserving premultiplied-alpha
    z-order), baking per-draw translations into vertex positions and rebasing indices into a contiguous per-flush
    stream. Consecutive draws sharing the same BatchKey (texture, scissor, transform, pipeline/stencil mode, and
    stencil reference) coalesce into a single indexed draw command.
 */
class DrawBatcher {
public:
	static constexpr uint32_t kDefaultMaxVerticesPerFlush = 1u << 18; // 262,144 vertices (~5 MB)
	static constexpr uint32_t kDefaultMaxIndicesPerFlush = 3u << 18;  // 786,432 indices (~3 MB)

	DrawBatcher(uint32_t max_vertices = kDefaultMaxVerticesPerFlush, uint32_t max_indices = kDefaultMaxIndicesPerFlush) :
		max_vertices_per_flush(max_vertices), max_indices_per_flush(max_indices)
	{
		transforms.push_back(Rml::Matrix4f::Identity());
	}

	void BeginFrame()
	{
		last_frame_stats = current_frame_stats;
		current_frame_stats = {};
		vertices.clear();
		indices.clear();
		commands.clear();
		transforms.clear();
		transforms.push_back(Rml::Matrix4f::Identity());
		current_transform = Rml::Matrix4f::Identity();
		current_transform_id = 0;
	}

	void EndFrameStats() { last_frame_stats = current_frame_stats; }

	uint32_t SetTransform(const Rml::Matrix4f& matrix)
	{
		if (matrix == current_transform)
			return current_transform_id;

		current_transform = matrix;
		if (matrix == transforms[0])
		{
			current_transform_id = 0;
			return 0;
		}

		// Search recent transforms before appending to keep the intern table compact.
		const size_t search_begin = (transforms.size() > 8) ? (transforms.size() - 8) : 0;
		for (size_t i = transforms.size(); i > search_begin; --i)
		{
			if (transforms[i - 1] == matrix)
			{
				current_transform_id = static_cast<uint32_t>(i - 1);
				return current_transform_id;
			}
		}

		current_transform_id = static_cast<uint32_t>(transforms.size());
		transforms.push_back(matrix);
		return current_transform_id;
	}

	uint32_t GetCurrentTransformId() const noexcept { return current_transform_id; }

	const Rml::Matrix4f& GetTransform(uint32_t id) const noexcept
	{
		RMLUI_ASSERT(id < transforms.size());
		return transforms[id];
	}

	bool HasPendingDraws() const noexcept { return !commands.empty(); }

	bool ReferencesTexture(Rml::TextureHandle texture) const noexcept
	{
		for (const BatchCommand& cmd : commands)
		{
			if (cmd.key.texture == texture)
				return true;
		}
		return false;
	}

	// Attempts to append geometry into the pending batch. Returns false when the batch would exceed its
	// vertex/index flush threshold (in which case the caller should Flush() and submit again, or fall back to direct
	// rendering if the single draw itself exceeds the configured threshold).
	bool CanFit(size_t vertex_count, size_t index_count) const noexcept
	{
		if (vertex_count > max_vertices_per_flush || index_count > max_indices_per_flush)
			return false;
		if (vertices.size() + vertex_count > max_vertices_per_flush)
			return false;
		if (indices.size() + index_count > max_indices_per_flush)
			return false;
		return true;
	}

	bool ExceedsSingleFlushCapacity(size_t vertex_count, size_t index_count) const noexcept
	{
		return vertex_count > max_vertices_per_flush || index_count > max_indices_per_flush;
	}

	bool Submit(Rml::Span<const Rml::Vertex> src_vertices, Rml::Span<const int> src_indices, Rml::Vector2f translation, const BatchKey& key)
	{
		if (src_vertices.empty() || src_indices.empty())
			return true;

		if (!CanFit(src_vertices.size(), src_indices.size()))
			return false;

		const uint32_t base_vertex = static_cast<uint32_t>(vertices.size());
		const uint32_t first_index = static_cast<uint32_t>(indices.size());
		const uint32_t vertex_count = static_cast<uint32_t>(src_vertices.size());
		const uint32_t index_count = static_cast<uint32_t>(src_indices.size());

		vertices.resize(base_vertex + vertex_count);
		Rml::Vertex* dst_vertices = vertices.data() + base_vertex;
		const Rml::Vertex* src_v = src_vertices.data();

		if (translation.x == 0.f && translation.y == 0.f)
		{
			for (uint32_t i = 0; i < vertex_count; ++i)
				dst_vertices[i] = src_v[i];
		}
		else
		{
			for (uint32_t i = 0; i < vertex_count; ++i)
			{
				dst_vertices[i].position = src_v[i].position + translation;
				dst_vertices[i].colour = src_v[i].colour;
				dst_vertices[i].tex_coord = src_v[i].tex_coord;
			}
		}

		indices.resize(first_index + index_count);
		uint32_t* dst_indices = indices.data() + first_index;
		const int* src_i = src_indices.data();
		for (uint32_t i = 0; i < index_count; ++i)
		{
			const int raw_index = src_i[i];
			RMLUI_ASSERT(raw_index >= 0 && static_cast<uint32_t>(raw_index) < vertex_count);
			dst_indices[i] = base_vertex + static_cast<uint32_t>(raw_index);
		}

		if (!commands.empty() && commands.back().key == key)
		{
			commands.back().index_count += index_count;
		}
		else
		{
			commands.push_back(BatchCommand{first_index, index_count, key});
		}

		current_frame_stats.submitted_draws += 1;
		current_frame_stats.submitted_vertices += vertex_count;
		current_frame_stats.submitted_indices += index_count;
		return true;
	}

	template <typename EmitFn>
	void Flush(EmitFn&& emit)
	{
		if (commands.empty())
			return;

		emit(Rml::Span<const Rml::Vertex>(vertices.data(), vertices.size()), Rml::Span<const uint32_t>(indices.data(), indices.size()),
			Rml::Span<const BatchCommand>(commands.data(), commands.size()), *this);

		current_frame_stats.batched_draw_calls += static_cast<uint32_t>(commands.size());
		current_frame_stats.flush_count += 1;

		vertices.clear();
		indices.clear();
		commands.clear();

		// Keep current_transform interned across flushes without letting the transform table grow unbounded.
		transforms.clear();
		transforms.push_back(Rml::Matrix4f::Identity());
		if (current_transform == transforms[0])
		{
			current_transform_id = 0;
		}
		else
		{
			transforms.push_back(current_transform);
			current_transform_id = 1;
		}
	}

	const BatchStats& GetCurrentFrameStats() const noexcept { return current_frame_stats; }
	const BatchStats& GetLastFrameStats() const noexcept { return last_frame_stats; }

private:
	uint32_t max_vertices_per_flush;
	uint32_t max_indices_per_flush;

	Rml::Vector<Rml::Vertex> vertices;
	Rml::Vector<uint32_t> indices;
	Rml::Vector<BatchCommand> commands;
	Rml::Vector<Rml::Matrix4f> transforms;

	Rml::Matrix4f current_transform = Rml::Matrix4f::Identity();
	uint32_t current_transform_id = 0;

	BatchStats current_frame_stats;
	BatchStats last_frame_stats;
};

} // namespace Backend
} // namespace Rml
