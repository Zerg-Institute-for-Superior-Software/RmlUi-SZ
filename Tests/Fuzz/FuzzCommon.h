#pragma once

#include <RmlUi/Core.h>
#include <cstdlib>
#include <cstring>

namespace RmlFuzz {

class SilentSystemInterface final : public Rml::SystemInterface {
public:
	double GetElapsedTime() override { return 0.0; }
	bool LogMessage(Rml::Log::Type /*type*/, const Rml::String& /*message*/) override { return true; }
};

class DummyFileInterface final : public Rml::FileInterface {
public:
	Rml::FileHandle Open(const Rml::String& /*path*/) override { return 0; }
	void Close(Rml::FileHandle /*file*/) override {}
	size_t Read(void* /*buffer*/, size_t /*size*/, Rml::FileHandle /*file*/) override { return 0; }
	bool Seek(Rml::FileHandle /*file*/, long /*offset*/, int /*origin*/) override { return false; }
	size_t Tell(Rml::FileHandle /*file*/) override { return 0; }
};

class DummyRenderInterface final : public Rml::RenderInterface {
public:
	Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> /*vertices*/, Rml::Span<const int> /*indices*/) override
	{
		return ++next_handle;
	}
	void RenderGeometry(Rml::CompiledGeometryHandle /*geometry*/, Rml::Vector2f /*translation*/, Rml::TextureHandle /*texture*/) override {}
	void ReleaseGeometry(Rml::CompiledGeometryHandle /*geometry*/) override {}
	Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String& /*source*/) override
	{
		texture_dimensions = {16, 16};
		return ++next_handle;
	}
	Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> /*source*/, Rml::Vector2i /*source_dimensions*/) override
	{
		return ++next_handle;
	}
	void ReleaseTexture(Rml::TextureHandle /*texture*/) override {}
	void EnableScissorRegion(bool /*enable*/) override {}
	void SetScissorRegion(Rml::Rectanglei /*region*/) override {}

private:
	uintptr_t next_handle = 1;
};

class DummyFontEngineInterface final : public Rml::FontEngineInterface {
public:
	Rml::FontFaceHandle GetFontFaceHandle(const Rml::String& /*family*/, Rml::Style::FontStyle /*style*/, Rml::Style::FontWeight /*weight*/,
		int size) override
	{
		return static_cast<Rml::FontFaceHandle>(size > 0 ? size : 16);
	}
	Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle /*handle*/, const Rml::FontEffectList& /*font_effects*/) override { return 1; }
	const Rml::FontMetrics& GetFontMetrics(Rml::FontFaceHandle /*handle*/) override { return metrics; }
	int GetStringWidth(Rml::FontFaceHandle /*handle*/, Rml::StringView string, const Rml::TextShapingContext& /*context*/,
		Rml::Character /*prior_character*/) override
	{
		int count = 0;
		for (auto it = Rml::StringIteratorU8(string); it; ++it)
			++count;
		return count * 8;
	}
	int GenerateString(Rml::RenderManager& /*render_manager*/, Rml::FontFaceHandle /*handle*/, Rml::FontEffectsHandle /*font_effects_handle*/,
		Rml::StringView string, Rml::Vector2f /*position*/, Rml::ColourbPremultiplied /*colour*/, float /*opacity*/,
		const Rml::TextShapingContext& /*context*/, Rml::TexturedMeshList& /*mesh_list*/) override
	{
		return GetStringWidth(0, string, Rml::TextShapingContext{empty_lang, Rml::Style::Direction::Auto, Rml::Style::FontKerning::Auto, 0.f},
			Rml::Character::Null);
	}

private:
	Rml::FontMetrics metrics = {16, 12, 4, 18, 8, -2.f, 1.f, false};
	Rml::String empty_lang;
};

class FuzzRmlEnv {
public:
	static FuzzRmlEnv& Get()
	{
		static FuzzRmlEnv env;
		return env;
	}

	Rml::Context* GetContext() const { return context; }

private:
	FuzzRmlEnv()
	{
		Rml::SetSystemInterface(&system_interface);
		Rml::SetFileInterface(&file_interface);
		Rml::SetRenderInterface(&render_interface);
		Rml::SetFontEngineInterface(&font_engine_interface);
		if (!Rml::Initialise())
			std::abort();

		context = Rml::CreateContext("fuzz", Rml::Vector2i(800, 600));
		if (!context)
			std::abort();
	}

	~FuzzRmlEnv()
	{
		if (context)
		{
			context->UnloadAllDocuments();
			context->Update();
			Rml::RemoveContext("fuzz");
			context = nullptr;
		}
		Rml::Shutdown();
	}

	SilentSystemInterface system_interface;
	DummyFileInterface file_interface;
	DummyRenderInterface render_interface;
	DummyFontEngineInterface font_engine_interface;
	Rml::Context* context = nullptr;
};

} // namespace RmlFuzz
