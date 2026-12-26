#pragma once

#include "../../../Include/RmlUi/Core/CallbackTexture.h"
#include "../../../Include/RmlUi/Core/FontGlyph.h"
#include "../../../Include/RmlUi/Core/Geometry.h"
#include "../../../Include/RmlUi/Core/MeshUtilities.h"
#include "FontAtlasShelfAllocator.h"
#include <cstdint>

namespace Rml {

class FontEffect;
class FontFaceHandleDefault;

/**
    A textured layer stored as part of a font face handle. Each handle will have at least a base
    layer for the standard font. Further layers can be added to allow rendering of text effects.
 */

class FontFaceLayer {
public:
	FontFaceLayer(const SharedPtr<const FontEffect>& _effect);
	~FontFaceLayer();

	/// Generates or incrementally updates the character and shelf-packed texture data for the layer.
	/// @param[in] handle The handle generating this layer.
	/// @param[in] clone The layer to optionally clone geometry and texture data from.
	/// @param[in] clone_glyph_origins True to keep the character origins from the cloned layer, false to generate new ones.
	/// @return True if the layer was generated successfully, false if not.
	bool Generate(const FontFaceHandleDefault* handle, const FontFaceLayer* clone = nullptr, bool clone_glyph_origins = false);

	/// Uploads a shelf-packed atlas page directly to the callback texture interface.
	/// @param[in] texture_interface Target interface receiving texture pixel data.
	/// @param[in] texture_id The index of the atlas page within the layer.
	/// @param[in] expected_generation Expected page generation counter to guard against stale callbacks.
	bool UploadTexture(const CallbackTextureInterface& texture_interface, int texture_id, uint64_t expected_generation) const;

	/// Generates the geometry required to render a single character.
	/// @param[out] mesh_list An array of meshes this layer will write to. It must be at least as big as the number of textures in this layer.
	/// @param[in] character_code The character to generate geometry for.
	/// @param[in] position The position of the baseline.
	/// @param[in] colour The colour of the string.
	inline void GenerateGeometry(TexturedMesh* mesh_list, const Character character_code, const Vector2f position,
		const ColourbPremultiplied colour) const
	{
		auto it = character_boxes.find(character_code);
		if (it == character_boxes.end())
			return;

		const TextureBox& box = it->second;

		if (box.texture_index < 0)
			return;

		// Generate the geometry for the character.
		Mesh& mesh = mesh_list[box.texture_index].mesh;
		MeshUtilities::GenerateQuad(mesh, (position + box.origin).Round(), box.dimensions, colour, box.texcoords[0], box.texcoords[1]);
	}

	/// Returns the effect used to generate the layer.
	const FontEffect* GetFontEffect() const;

	/// Returns one of the layer's textures.
	Texture GetTexture(RenderManager& render_manager, int index);
	/// Returns the number of textures employed by this layer.
	int GetNumTextures() const;

	/// Returns the layer's colour after applying the given opacity.
	ColourbPremultiplied GetColour(float opacity) const;

private:
	struct TextureBox {
		// The offset, in pixels, of the baseline from the start of this character's geometry.
		Vector2f origin;
		// The width and height, in pixels, of this character's geometry.
		Vector2f dimensions;
		// The texture coordinates for the character's geometry.
		Vector2f texcoords[2];

		// The texture this character renders from.
		int texture_index = -1;
	};

	struct AtlasPageBuffer {
		Vector2i dimensions = {0, 0};
		Vector<byte> pixels;
		uint64_t generation = 0;
	};

	using CharacterMap = UnorderedMap<Character, TextureBox>;
	using TextureList = Vector<CallbackTextureSource>;

	SharedPtr<const FontEffect> effect;

	TextureList textures_owned;
	TextureList* textures_ptr = &textures_owned;

	FontAtlasShelfAllocator atlas;
	Vector<AtlasPageBuffer> page_buffers;
	CharacterMap character_boxes;
	Colourb colour;
};

} // namespace Rml
