#include "FontFaceLayer.h"
#include "../../../Include/RmlUi/Core/RenderManager.h"
#include "FontFaceHandleDefault.h"
#include <algorithm>
#include <string.h>
#include <type_traits>

namespace Rml {

static void BlitGlyphToPage(byte* page_pixels, Vector2i page_dimensions, const FontAtlasRect& rect, const FontGlyph& glyph, const FontEffect* effect)
{
	const int stride = page_dimensions.x * 4;
	byte* destination = page_pixels + (size_t(rect.y) * size_t(stride) + size_t(rect.x) * 4u);

	if (effect == nullptr)
	{
		if (!glyph.bitmap_data)
			return;

		const byte* source = glyph.bitmap_data;
		const int copy_width = Math::Min(rect.width, glyph.bitmap_dimensions.x);
		const int copy_height = Math::Min(rect.height, glyph.bitmap_dimensions.y);
		const int bytes_per_pixel = (glyph.color_format == ColorFormat::RGBA8 ? 4 : 1);
		const int src_stride = glyph.bitmap_dimensions.x * bytes_per_pixel;

		for (int j = 0; j < copy_height; ++j)
		{
			switch (glyph.color_format)
			{
			case ColorFormat::A8:
			{
				// Premultiplied alpha: replicate alpha across all four channels.
				for (int k = 0; k < copy_width; ++k)
				{
					const byte alpha = source[k];
					destination[k * 4 + 0] = alpha;
					destination[k * 4 + 1] = alpha;
					destination[k * 4 + 2] = alpha;
					destination[k * 4 + 3] = alpha;
				}
			}
			break;
			case ColorFormat::RGBA8:
			{
				memcpy(destination, source, size_t(copy_width) * 4u);
			}
			break;
			}

			destination += stride;
			source += src_stride;
		}
	}
	else
	{
		effect->GenerateGlyphTexture(destination, Vector2i(rect.width, rect.height), stride, glyph);
	}
}

FontFaceLayer::FontFaceLayer(const SharedPtr<const FontEffect>& _effect) : colour(255, 255, 255)
{
	effect = _effect;
	if (effect)
		colour = effect->GetColour();
}

FontFaceLayer::~FontFaceLayer() {}

bool FontFaceLayer::Generate(const FontFaceHandleDefault* handle, const FontFaceLayer* clone, bool clone_glyph_origins)
{
	const FontGlyphMap& glyphs = handle->GetGlyphs();

	if (clone)
	{
		// Share textures with the cloned layer and incrementally populate any newly added characters.
		textures_ptr = clone->textures_ptr;
		character_boxes.reserve(glyphs.size());

		for (const auto& pair : glyphs)
		{
			const Character character = pair.first;
			if (character_boxes.find(character) != character_boxes.end())
				continue;

			auto clone_it = clone->character_boxes.find(character);
			if (clone_it == clone->character_boxes.end())
				continue;

			TextureBox box = clone_it->second;

			if (effect && !clone_glyph_origins && box.texture_index >= 0)
			{
				Vector2i glyph_origin = Vector2i(box.origin);
				Vector2i glyph_dimensions = Vector2i(box.dimensions);
				if (effect->GetGlyphMetrics(glyph_origin, glyph_dimensions, pair.second))
					box.origin = Vector2f(glyph_origin);
				else
					box.texture_index = -1;
			}

			character_boxes.emplace(character, box);
		}

		return true;
	}

	textures_ptr = &textures_owned;

	struct PendingGlyph {
		Character character;
		const FontGlyph* glyph;
		Vector2i origin;
		Vector2i dimensions;
	};

	Vector<PendingGlyph> pending;
	character_boxes.reserve(glyphs.size());

	int64_t remaining_area = 0;

	// Collect only glyphs that have not yet been packed into the incremental shelf atlas.
	for (const auto& pair : glyphs)
	{
		const Character character = pair.first;
		if (character_boxes.find(character) != character_boxes.end())
			continue;

		const FontGlyph& glyph = pair.second;
		Vector2i glyph_origin(0, 0);
		Vector2i glyph_dimensions = glyph.bitmap_dimensions;

		if (effect)
		{
			if (!effect->GetGlyphMetrics(glyph_origin, glyph_dimensions, glyph))
			{
				character_boxes.emplace(character, TextureBox{});
				continue;
			}
		}

		TextureBox box;
		box.origin = Vector2f(float(glyph_origin.x + glyph.bearing.x), float(glyph_origin.y - glyph.bearing.y));
		box.dimensions = Vector2f(glyph_dimensions);
		RMLUI_ASSERT(box.dimensions.x >= 0 && box.dimensions.y >= 0);

		character_boxes.emplace(character, box);

		// Skip empty/invisible glyphs (e.g. space) without consuming atlas space.
		if (glyph_dimensions.x <= 0 || glyph_dimensions.y <= 0 || (!effect && !glyph.bitmap_data))
			continue;

		const int pad = atlas.GetPadding();
		remaining_area += int64_t(glyph_dimensions.x + pad) * int64_t(glyph_dimensions.y + pad);
		pending.push_back(PendingGlyph{character, &glyph, glyph_origin, glyph_dimensions});
	}

	if (pending.empty())
		return true;

	// Sorting the new batch by descending height packs tight horizontal shelves on both initial load and bulk updates.
	if (pending.size() > 1)
	{
		std::sort(pending.begin(), pending.end(), [](const PendingGlyph& a, const PendingGlyph& b) {
			if (a.dimensions.y != b.dimensions.y)
				return a.dimensions.y > b.dimensions.y;
			return a.dimensions.x > b.dimensions.x;
		});
	}

	Vector<bool> page_dirty(page_buffers.size(), false);
	const int pad = atlas.GetPadding();

	for (const PendingGlyph& item : pending)
	{
		const FontAtlasRect rect = atlas.Allocate(item.dimensions.x, item.dimensions.y, remaining_area);
		remaining_area = Math::Max<int64_t>(0, remaining_area - int64_t(item.dimensions.x + pad) * int64_t(item.dimensions.y + pad));

		if (!rect.IsValid())
			continue;

		// Ensure persistent RGBA8 pixel buffers exist for any newly created atlas pages.
		while ((int)page_buffers.size() < atlas.GetNumPages())
		{
			const int new_page_idx = (int)page_buffers.size();
			const Vector2i page_dim = atlas.GetPageDimensions(new_page_idx);
			const uint64_t byte_size = FontAtlasShelfAllocator::ComputePageByteSize(page_dim);
			if (byte_size == 0)
				return false;

			AtlasPageBuffer buffer;
			buffer.dimensions = page_dim;
			buffer.pixels.resize(size_t(byte_size), 0);
			buffer.generation = 0;
			page_buffers.push_back(std::move(buffer));
			page_dirty.push_back(true);
		}

		AtlasPageBuffer& page_buf = page_buffers[rect.page_index];
		BlitGlyphToPage(page_buf.pixels.data(), page_buf.dimensions, rect, *item.glyph, effect.get());
		page_dirty[rect.page_index] = true;

		TextureBox& box = character_boxes[item.character];
		box.texture_index = rect.page_index;
		box.texcoords[0].x = float(rect.x) / float(page_buf.dimensions.x);
		box.texcoords[0].y = float(rect.y) / float(page_buf.dimensions.y);
		box.texcoords[1].x = float(rect.x + rect.width) / float(page_buf.dimensions.x);
		box.texcoords[1].y = float(rect.y + rect.height) / float(page_buf.dimensions.y);
	}

	const FontEffect* effect_ptr = effect.get();

	static_assert(std::is_nothrow_move_constructible<CallbackTextureSource>::value,
		"CallbackTextureSource must be nothrow move constructible so that it can be placed in the vector below.");

	// Only re-create CallbackTextureSource entries for atlas pages that actually received new glyphs.
	// Unchanged full pages retain their existing GPU textures without re-blitting or re-uploading.
	for (int page_idx = 0; page_idx < (int)page_buffers.size(); ++page_idx)
	{
		if (!page_dirty[page_idx])
			continue;

		const uint64_t page_generation = ++page_buffers[page_idx].generation;

		CallbackTextureFunction texture_callback = [handle, effect_ptr, page_idx, page_generation](
													   const CallbackTextureInterface& texture_interface) -> bool {
			return handle->UploadLayerTexture(texture_interface, effect_ptr, page_idx, page_generation);
		};

		if (page_idx < (int)textures_owned.size())
			textures_owned[page_idx] = CallbackTextureSource(std::move(texture_callback));
		else
			textures_owned.emplace_back(std::move(texture_callback));
	}

	return true;
}

bool FontFaceLayer::UploadTexture(const CallbackTextureInterface& texture_interface, int texture_id, uint64_t expected_generation) const
{
	if (texture_id < 0 || texture_id >= (int)page_buffers.size())
		return false;

	const AtlasPageBuffer& page_buf = page_buffers[texture_id];
	if (page_buf.generation != expected_generation || page_buf.pixels.empty())
		return false;

	return texture_interface.GenerateTexture(page_buf.pixels, page_buf.dimensions);
}

const FontEffect* FontFaceLayer::GetFontEffect() const
{
	return effect.get();
}

Texture FontFaceLayer::GetTexture(RenderManager& render_manager, int index)
{
	RMLUI_ASSERT(index >= 0);
	RMLUI_ASSERT(index < GetNumTextures());

	return (*textures_ptr)[index].GetTexture(render_manager);
}

int FontFaceLayer::GetNumTextures() const
{
	return (int)textures_ptr->size();
}

ColourbPremultiplied FontFaceLayer::GetColour(float opacity) const
{
	return colour.ToPremultiplied(opacity);
}

} // namespace Rml
