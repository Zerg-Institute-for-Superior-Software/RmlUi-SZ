#pragma once

#include "CallbackTexture.h"
#include "Mesh.h"
#include "RenderInterface.h"
#include "StableVector.h"
#include "Types.h"

namespace Rml {

class Geometry;
class CompiledFilter;
class CompiledShader;
class TextureDatabase;
class Texture;
class RenderManagerAccess;

struct ClipMaskGeometry {
	ClipMaskOperation operation;
	Geometry* geometry;
	Vector2f absolute_offset;
	const Matrix4f* transform;
};
inline bool operator==(const ClipMaskGeometry& a, const ClipMaskGeometry& b)
{
	return a.operation == b.operation && a.geometry == b.geometry && a.absolute_offset == b.absolute_offset && a.transform == b.transform;
}
inline bool operator!=(const ClipMaskGeometry& a, const ClipMaskGeometry& b)
{
	return !(a == b);
}
using ClipMaskGeometryList = Vector<ClipMaskGeometry>;

struct RenderState {
	Rectanglei scissor_region = Rectanglei::MakeInvalid();
	ClipMaskGeometryList clip_mask_list;
	Matrix4f transform = Matrix4f::Identity();
};

struct RenderFrameStats {
	uint32_t rendered_geometries = 0;
	uint32_t culled_geometries = 0;
	uint32_t culled_elements = 0;
	uint32_t pushed_layers = 0;
	uint32_t skipped_empty_layers = 0;
	uint32_t applied_clip_masks = 0;
	uint32_t skipped_clip_masks = 0;
};

/**
    A wrapper over the render interface, which tracks its state and resources.

    All operations to be submitted to the render interface should go through this class.
 */
class RMLUICORE_API RenderManager : NonCopyMoveable {
public:
	RenderManager(RenderInterface* render_interface);
	~RenderManager();

	void PrepareRender(Vector2i dimensions);
	void SetViewport(Vector2i dimensions);
	Vector2i GetViewport() const;

	void DisableScissorRegion();
	void SetScissorRegion(Rectanglei region);
	Rectanglei GetScissorRegion() const;
	Rectanglei GetEffectiveClipRegion() const;
	bool IsScissorEmpty() const;

	void DisableClipMask();
	void SetClipMask(ClipMaskGeometryList clip_elements);
	void SetClipMask(ClipMaskOperation operation, Geometry* geometry, Vector2f translation);

	void SetTransform(const Matrix4f* new_transform);
	bool IsIdentityTransform() const { return is_identity_transform; }

	// Retrieves the cached render state. If setting this state again, ensure the lifetimes of referenced objects are
	// still valid. Possibly invalidating actions include destroying an element, or altering its transform property.
	const RenderState& GetState() const { return state; }
	void SetState(const RenderState& next);
	void ResetState();

	RMLUI_NODISCARD Geometry MakeGeometry(Mesh&& mesh);

	RMLUI_NODISCARD Texture LoadTexture(const String& source, const String& document_path = String());
	RMLUI_NODISCARD CallbackTexture MakeCallbackTexture(CallbackTextureFunction callback);

	RMLUI_NODISCARD CompiledFilter CompileFilter(const String& name, const Dictionary& parameters);
	RMLUI_NODISCARD CompiledShader CompileShader(const String& name, const Dictionary& parameters);

	LayerHandle PushLayer();
	void CompositeLayers(LayerHandle source, LayerHandle destination, BlendMode blend_mode, Span<const CompiledFilterHandle> filters);
	void PopLayer();

	LayerHandle GetTopLayer() const;
	LayerHandle GetNextLayer() const;

	// Returns the tight window-coordinate bounds captured for the current top layer (or viewport for base layer 0).
	Rectanglei GetLayerBounds() const;

	// Per-frame rendering and culling statistics, reset on PrepareRender().
	const RenderFrameStats& GetFrameStats() const { return frame_stats; }
	void RecordCulledElement() { frame_stats.culled_elements += 1; }
	void RecordSkippedEmptyLayer() { frame_stats.skipped_empty_layers += 1; }

	RMLUI_NODISCARD CompiledFilter SaveLayerAsMaskImage();

private:
	void ApplyScissorRegion(Rectanglei region);
	void FlushClipMask();
	void ApplyClipMask(const ClipMaskGeometryList& clip_elements);
	void InvalidateClipCache();

	StableVectorIndex InsertGeometry(Mesh&& mesh);
	CompiledGeometryHandle GetCompiledGeometryHandle(StableVectorIndex index);

	void Render(const Geometry& geometry, Vector2f translation, Texture texture, const CompiledShader& shader);

	void GetTextureSourceList(StringList& source_list) const;
	const Mesh& GetMesh(const Geometry& geometry) const;

	bool ReleaseTexture(const String& texture_source);
	void ReleaseAllTextures();
	void ReleaseAllCompiledGeometry();

	void ReleaseResource(const CallbackTexture& texture);
	Mesh ReleaseResource(const Geometry& geometry);
	void ReleaseResource(const CompiledFilter& filter);
	void ReleaseResource(const CompiledShader& shader);

	struct GeometryData {
		Mesh mesh;
		CompiledGeometryHandle handle = {};
	};

	RenderInterface* render_interface = nullptr;

	StableVector<GeometryData> geometry_list;
	UniquePtr<TextureDatabase> texture_database;

	int compiled_filter_count = 0;
	int compiled_shader_count = 0;

	RenderState state;
	Rectanglei applied_scissor_region = Rectanglei::MakeInvalid();
	Vector2i viewport_dimensions;

	Vector<LayerHandle> render_stack;
	Vector<Rectanglei> layer_bounds_stack;

	RenderFrameStats frame_stats;

	bool clip_mask_dirty = false;
	bool clip_mask_currently_enabled = false;
	bool is_identity_transform = true;
	uint64_t clip_state_version = 0;

	struct ClipAnchorCache {
		bool valid = false;
		const Element* anchor = nullptr;
		bool scissoring_enabled = false;
		Rectanglei clip_region = Rectanglei::MakeInvalid();
		ClipMaskGeometryList clip_mask_list;
		uint64_t applied_version = 0;
	};
	ClipAnchorCache clip_cache;

	friend class ElementUtilities;
	friend class RenderManagerAccess;
};

} // namespace Rml
