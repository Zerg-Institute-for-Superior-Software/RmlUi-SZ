/*
 * RmlUi-SZ vs. Upstream RmlUi Public-API Head-to-Head Benchmark Harness
 *
 * Strictly uses only standard public <RmlUi/Core.h> APIs and supplies
 * deterministic, zero-dependency mock System/Render/FontEngine interfaces so
 * the exact same translation unit compiles and runs apples-to-apples against
 * both RmlUi-SZ `main` and `upstream/master` with `-DRMLUI_FONT_ENGINE=none`.
 */

#include <RmlUi/Core.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
#include <string>
#include <thread>
#include <vector>

// ---------------------------------------------------------------------------
// Global steady-state allocation counter (enabled only during timed loops)
// ---------------------------------------------------------------------------
static std::atomic<bool> g_track_allocs{false};
static std::atomic<uint64_t> g_alloc_count{0};

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define RMLUI_SZ_BENCH_HAS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
#define RMLUI_SZ_BENCH_HAS_SANITIZER 1
#endif
#endif

#if !defined(RMLUI_SZ_BENCH_HAS_SANITIZER)

#if defined(__GNUC__) && !defined(__clang__)
#define RMLUI_SZ_BENCH_NOINLINE __attribute__((noinline, noipa))
#elif defined(__clang__)
#define RMLUI_SZ_BENCH_NOINLINE __attribute__((noinline))
#else
#define RMLUI_SZ_BENCH_NOINLINE
#endif

static RMLUI_SZ_BENCH_NOINLINE void* BenchAllocBytes(std::size_t size) noexcept
{
	if (g_track_allocs.load(std::memory_order_relaxed))
		g_alloc_count.fetch_add(1, std::memory_order_relaxed);
	return std::malloc(size == 0 ? 1 : size);
}

static RMLUI_SZ_BENCH_NOINLINE void BenchFreeBytes(void* ptr) noexcept
{
	std::free(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void* operator new(std::size_t size)
{
	void* p = BenchAllocBytes(size);
	if (!p)
		throw std::bad_alloc();
	return p;
}

RMLUI_SZ_BENCH_NOINLINE void* operator new[](std::size_t size)
{
	return ::operator new(size);
}

RMLUI_SZ_BENCH_NOINLINE void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
	return BenchAllocBytes(size);
}

RMLUI_SZ_BENCH_NOINLINE void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
	return BenchAllocBytes(size);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr) noexcept
{
	BenchFreeBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr) noexcept
{
	BenchFreeBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr, std::size_t) noexcept
{
	BenchFreeBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr, std::size_t) noexcept
{
	BenchFreeBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr, const std::nothrow_t&) noexcept
{
	BenchFreeBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr, const std::nothrow_t&) noexcept
{
	BenchFreeBytes(ptr);
}

#if __cpp_aligned_new >= 201606L
static RMLUI_SZ_BENCH_NOINLINE void* BenchAllocAlignedBytes(std::size_t size, std::size_t alignment) noexcept
{
	if (g_track_allocs.load(std::memory_order_relaxed))
		g_alloc_count.fetch_add(1, std::memory_order_relaxed);
	if (alignment < sizeof(void*))
		alignment = sizeof(void*);
	std::size_t rounded = ((size == 0 ? 1 : size) + alignment - 1) & ~(alignment - 1);
#if defined(_MSC_VER)
	return _aligned_malloc(rounded, alignment);
#else
	return std::aligned_alloc(alignment, rounded);
#endif
}

static RMLUI_SZ_BENCH_NOINLINE void BenchFreeAlignedBytes(void* ptr) noexcept
{
#if defined(_MSC_VER)
	_aligned_free(ptr);
#else
	std::free(ptr);
#endif
}

RMLUI_SZ_BENCH_NOINLINE void* operator new(std::size_t size, std::align_val_t al)
{
	void* p = BenchAllocAlignedBytes(size, static_cast<std::size_t>(al));
	if (!p)
		throw std::bad_alloc();
	return p;
}

RMLUI_SZ_BENCH_NOINLINE void* operator new[](std::size_t size, std::align_val_t al)
{
	return ::operator new(size, al);
}

RMLUI_SZ_BENCH_NOINLINE void* operator new(std::size_t size, std::align_val_t al, const std::nothrow_t&) noexcept
{
	return BenchAllocAlignedBytes(size, static_cast<std::size_t>(al));
}

RMLUI_SZ_BENCH_NOINLINE void* operator new[](std::size_t size, std::align_val_t al, const std::nothrow_t&) noexcept
{
	return BenchAllocAlignedBytes(size, static_cast<std::size_t>(al));
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr, std::align_val_t) noexcept
{
	BenchFreeAlignedBytes(ptr);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr, std::align_val_t al) noexcept
{
	::operator delete(ptr, al);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr, std::size_t, std::align_val_t al) noexcept
{
	::operator delete(ptr, al);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr, std::size_t, std::align_val_t al) noexcept
{
	::operator delete(ptr, al);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete(void* ptr, std::align_val_t al, const std::nothrow_t&) noexcept
{
	::operator delete(ptr, al);
}

RMLUI_SZ_BENCH_NOINLINE void operator delete[](void* ptr, std::align_val_t al, const std::nothrow_t&) noexcept
{
	::operator delete(ptr, al);
}
#endif

#endif // !defined(RMLUI_SZ_BENCH_HAS_SANITIZER)

// Prevent dead-code elimination
static volatile uint64_t g_sink = 0;

// ---------------------------------------------------------------------------
// Deterministic Zero-Dependency Mock Interfaces
// ---------------------------------------------------------------------------
class BenchSystemInterface final : public Rml::SystemInterface {
public:
	double GetElapsedTime() override { return elapsed_time_; }
	void SetElapsedTime(double t) { elapsed_time_ = t; }
	void AdvanceTime(double dt) { elapsed_time_ += dt; }

	bool LogMessage(Rml::Log::Type type, const Rml::String& message) override
	{
		if (type == Rml::Log::LT_ERROR || type == Rml::Log::LT_ASSERT)
			std::fprintf(stderr, "[RmlUi-Bench Error] %s\n", message.c_str());
		return true;
	}

private:
	double elapsed_time_ = 0.0;
};

class BenchRenderInterface final : public Rml::RenderInterface {
public:
	Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex> vertices, Rml::Span<const int> indices) override
	{
		compile_calls_++;
		vertex_count_ += vertices.size();
		index_count_ += indices.size();
		return static_cast<Rml::CompiledGeometryHandle>(++next_geom_id_);
	}

	void RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation, Rml::TextureHandle texture) override
	{
		render_calls_++;
		hash_acc_ ^= static_cast<uint64_t>(geometry) + static_cast<uint64_t>(texture) + static_cast<uint64_t>(translation.x);
	}

	void ReleaseGeometry(Rml::CompiledGeometryHandle) override {}

	Rml::TextureHandle LoadTexture(Rml::Vector2i& texture_dimensions, const Rml::String&) override
	{
		texture_dimensions = Rml::Vector2i(256, 256);
		return static_cast<Rml::TextureHandle>(++next_tex_id_);
	}

	Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte>, Rml::Vector2i) override
	{
		return static_cast<Rml::TextureHandle>(++next_tex_id_);
	}

	void ReleaseTexture(Rml::TextureHandle) override {}
	void EnableScissorRegion(bool) override {}
	void SetScissorRegion(Rml::Rectanglei) override {}

	void EnableClipMask(bool) override {}
	void RenderToClipMask(Rml::ClipMaskOperation, Rml::CompiledGeometryHandle, Rml::Vector2f) override {}
	void SetTransform(const Rml::Matrix4f*) override {}

	Rml::CompiledFilterHandle CompileFilter(const Rml::String&, const Rml::Dictionary&) override
	{
		return static_cast<Rml::CompiledFilterHandle>(++next_filter_id_);
	}
	void ReleaseFilter(Rml::CompiledFilterHandle) override {}

	Rml::CompiledShaderHandle CompileShader(const Rml::String&, const Rml::Dictionary&) override
	{
		return static_cast<Rml::CompiledShaderHandle>(++next_shader_id_);
	}
	void RenderShader(Rml::CompiledShaderHandle shader, Rml::CompiledGeometryHandle geometry, Rml::Vector2f, Rml::TextureHandle) override
	{
		render_calls_++;
		hash_acc_ ^= static_cast<uint64_t>(shader) ^ static_cast<uint64_t>(geometry);
	}
	void ReleaseShader(Rml::CompiledShaderHandle) override {}

	uint64_t GetHashAcc() const { return hash_acc_ ^ compile_calls_ ^ render_calls_ ^ vertex_count_ ^ index_count_; }

private:
	uint64_t next_geom_id_ = 0;
	uint64_t next_tex_id_ = 0;
	uint64_t next_filter_id_ = 0;
	uint64_t next_shader_id_ = 0;
	uint64_t compile_calls_ = 0;
	uint64_t render_calls_ = 0;
	uint64_t vertex_count_ = 0;
	uint64_t index_count_ = 0;
	uint64_t hash_acc_ = 0;
};

class BenchFontEngineInterface final : public Rml::FontEngineInterface {
public:
	BenchFontEngineInterface()
	{
		for (int s = 0; s < kMaxSizes; ++s)
		{
			int sz = s < 6 ? 12 : s;
			metrics_[s].size = sz;
			metrics_[s].ascent = static_cast<float>(sz) * 0.8f;
			metrics_[s].descent = static_cast<float>(sz) * 0.2f;
			metrics_[s].line_spacing = static_cast<float>(sz) * 1.25f;
			metrics_[s].x_height = static_cast<float>(sz) * 0.55f;
			metrics_[s].underline_position = static_cast<float>(sz) * 0.15f;
			metrics_[s].underline_thickness = 1.0f;
			metrics_[s].has_ellipsis = true;
		}
	}

	bool LoadFontFace(const Rml::String&, int, bool, Rml::Style::FontWeight) override { return true; }
	bool LoadFontFace(const Rml::String&, int, const Rml::String&, Rml::Style::FontStyle, Rml::Style::FontWeight, bool) override { return true; }
	bool LoadFontFace(Rml::Span<const Rml::byte>, int, const Rml::String&, Rml::Style::FontStyle, Rml::Style::FontWeight, bool) override { return true; }

	Rml::FontFaceHandle GetFontFaceHandle(const Rml::String&, Rml::Style::FontStyle, Rml::Style::FontWeight, int size) override
	{
		int clamped = std::max(6, std::min(size, kMaxSizes - 1));
		return static_cast<Rml::FontFaceHandle>(clamped);
	}

	Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle, const Rml::FontEffectList&) override
	{
		return static_cast<Rml::FontEffectsHandle>(1);
	}

	const Rml::FontMetrics& GetFontMetrics(Rml::FontFaceHandle handle) override
	{
		int idx = static_cast<int>(handle);
		if (idx < 0 || idx >= kMaxSizes)
			idx = 16;
		return metrics_[idx];
	}

	int GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string, const Rml::TextShapingContext& ctx, Rml::Character) override
	{
		const int size = GetFontMetrics(handle).size;
		const float adv = static_cast<float>(size) * 0.55f + ctx.letter_spacing;
		int chars = 0;
		for (auto it = Rml::StringIteratorU8(string); it; ++it)
			++chars;
		return static_cast<int>(std::ceil(static_cast<float>(chars) * adv));
	}

	int GenerateString(Rml::RenderManager&, Rml::FontFaceHandle handle, Rml::FontEffectsHandle, Rml::StringView string, Rml::Vector2f position,
		Rml::ColourbPremultiplied colour, float, const Rml::TextShapingContext& ctx, Rml::TexturedMeshList& mesh_list) override
	{
		const Rml::FontMetrics& m = GetFontMetrics(handle);
		const float adv = static_cast<float>(m.size) * 0.55f + ctx.letter_spacing;
		const float h = m.ascent + m.descent;

		int chars = 0;
		for (auto it = Rml::StringIteratorU8(string); it; ++it)
			++chars;
		if (chars == 0)
			return 0;

		if (mesh_list.empty())
			mesh_list.resize(1);
		Rml::Mesh& mesh = mesh_list[0].mesh;
		const size_t base_v = mesh.vertices.size();
		const size_t base_i = mesh.indices.size();
		mesh.vertices.resize(base_v + static_cast<size_t>(chars) * 4);
		mesh.indices.resize(base_i + static_cast<size_t>(chars) * 6);

		float x = position.x;
		const float y0 = position.y - m.ascent;
		const float y1 = y0 + h;
		for (int c = 0; c < chars; ++c)
		{
			const float x0 = x;
			const float x1 = x + adv;
			const size_t vi = base_v + static_cast<size_t>(c) * 4;
			const size_t ii = base_i + static_cast<size_t>(c) * 6;

			mesh.vertices[vi + 0] = {{x0, y0}, colour, {0.f, 0.f}};
			mesh.vertices[vi + 1] = {{x1, y0}, colour, {1.f, 0.f}};
			mesh.vertices[vi + 2] = {{x1, y1}, colour, {1.f, 1.f}};
			mesh.vertices[vi + 3] = {{x0, y1}, colour, {0.f, 1.f}};

			const int v0 = static_cast<int>(vi);
			mesh.indices[ii + 0] = v0 + 0;
			mesh.indices[ii + 1] = v0 + 1;
			mesh.indices[ii + 2] = v0 + 2;
			mesh.indices[ii + 3] = v0 + 0;
			mesh.indices[ii + 4] = v0 + 2;
			mesh.indices[ii + 5] = v0 + 3;
			x = x1;
		}

		return static_cast<int>(std::ceil(static_cast<float>(chars) * adv));
	}

	int GetVersion(Rml::FontFaceHandle) override { return 1; }
	void ReleaseFontResources() override {}

private:
	static constexpr int kMaxSizes = 256;
	Rml::FontMetrics metrics_[kMaxSizes] = {};
};

// ---------------------------------------------------------------------------
// Harness Utilities & JSON Output
// ---------------------------------------------------------------------------
struct BenchResult {
	std::string name;
	std::string category;
	int iterations = 0;
	double min_ns = 0.0;
	double p50_ns = 0.0;
	double p95_ns = 0.0;
	double mean_ns = 0.0;
	double ops_per_sec = 0.0;
	uint64_t allocs = 0;
};

struct BenchConfig {
	bool json = false;
	bool quick = false;
	int warmup = 8;
	int iterations_override = 0;
	std::string filter;
};

static std::string EscapeJson(const std::string& s)
{
	std::string out;
	out.reserve(s.size() + 8);
	for (char c : s)
	{
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default: out += c; break;
		}
	}
	return out;
}

static BenchResult MeasureBench(const std::string& name, const std::string& category, int default_iters, const BenchConfig& cfg,
	const std::function<void()>& fn)
{
	int iters = cfg.iterations_override > 0 ? cfg.iterations_override : default_iters;
	if (cfg.quick)
		iters = std::max(5, iters / 5);
	int warmup = cfg.quick ? std::min(3, cfg.warmup) : cfg.warmup;

	for (int i = 0; i < warmup; ++i)
		fn();

	std::vector<double> samples;
	samples.reserve(static_cast<size_t>(iters));

	g_alloc_count.store(0, std::memory_order_relaxed);
	g_track_allocs.store(true, std::memory_order_release);

	for (int i = 0; i < iters; ++i)
	{
		auto t0 = std::chrono::steady_clock::now();
		fn();
		auto t1 = std::chrono::steady_clock::now();
		double ns = std::chrono::duration<double, std::nano>(t1 - t0).count();
		samples.push_back(ns);
	}

	g_track_allocs.store(false, std::memory_order_release);
	const uint64_t total_allocs = g_alloc_count.load(std::memory_order_relaxed);
	const uint64_t allocs_per_iter = iters > 0 ? (total_allocs / static_cast<uint64_t>(iters)) : 0;

	std::sort(samples.begin(), samples.end());
	double sum = 0.0;
	for (double v : samples)
		sum += v;

	BenchResult r;
	r.name = name;
	r.category = category;
	r.iterations = iters;
	r.min_ns = samples.front();
	r.p50_ns = samples[samples.size() / 2];
	r.p95_ns = samples[std::min(samples.size() - 1, (samples.size() * 95) / 100)];
	r.mean_ns = sum / static_cast<double>(samples.size());
	r.ops_per_sec = r.p50_ns > 0.0 ? (1e9 / r.p50_ns) : 0.0;
	r.allocs = allocs_per_iter;
	return r;
}

static bool MatchesFilter(const std::string& name, const std::string& filter)
{
	return filter.empty() || name.find(filter) != std::string::npos;
}

// ---------------------------------------------------------------------------
// Synthetic RML / RCSS Workload Generators
// ---------------------------------------------------------------------------
static Rml::String BuildHudDocumentRml(int rows)
{
	Rml::String s = R"(<rml><head><style>
		body { font-family: BenchFont; font-size: 14px; width: 1280px; height: 720px; display: block; color: #eee; background-color: #111; }
		.hud { display: flex; flex-direction: column; width: 100%; height: 100%; padding: 8px; }
		.row { display: flex; flex-direction: row; justify-content: space-between; align-items: center; padding: 4px 8px; border-bottom: 1px #333; }
		.row:hover { background-color: #223; }
		.cell { display: block; width: 180px; color: #ddd; }
		.badge { display: inline-block; padding: 2px 6px; border-radius: 4px; background-color: #268; color: #fff; }
		.btn { display: inline-block; padding: 3px 10px; border: 1px #555; border-radius: 3px; background-color: #2a2a2a; }
		.hidden { display: none; }
	</style></head><body><div id="root" class="hud">)";
	for (int i = 0; i < rows; ++i)
	{
		s += R"(<div class="row"><div class="cell">Item #)" + Rml::ToString(i) +
			R"(</div><div class="cell"><span class="badge">Tier )" + Rml::ToString(i % 5) +
			R"(</span></div><div class="cell">Ready</div><button class="btn">Equip</button></div>)";
	}
	s += "</div></body></rml>";
	return s;
}

static Rml::String BuildLargeStylesheetRml(int num_rules)
{
	Rml::String css = R"(
		body { --accent: #38bdf8; --pad: 6px; font-family: BenchFont; font-size: 14px; width: 1280px; height: 720px; }
		div { display: block; }
		.active .item:hover { background-color: #1e293b; color: var(--accent); }
	)";
	for (int i = 0; i < num_rules; ++i)
	{
		css += ".rule_" + Rml::ToString(i) + " > div.c" + Rml::ToString(i % 16) +
			":not(.disabled) { padding: var(--pad); border: 1px #334; border-radius: 4px; color: #cbd5e1; }\n";
	}
	return "<rml><head><style>" + css + "</style></head><body><div id=\"box\" class=\"item\">Hello RmlUi-SZ</div></body></rml>";
}

static Rml::String BuildSelectorBodyRml(int rows)
{
	Rml::String s;
	s.reserve(static_cast<size_t>(rows) * 240);
	for (int i = 0; i < rows; ++i)
	{
		s += "<div class=\"row r" + Rml::ToString(i % 16) + "\">"
			"<div class=\"cell c" + Rml::ToString(i % 16) + "\">Name " + Rml::ToString(i) + "</div>"
			"<div class=\"cell c" + Rml::ToString((i + 3) % 16) + "\"><span>Stat</span></div>"
			"<div class=\"cell" + ((i % 7 == 0) ? " hidden" : "") + "\">Value " + Rml::ToString(i * 10) + "</div>"
			"<button class=\"btn\">Action</button></div>";
	}
	return s;
}

// ---------------------------------------------------------------------------
// Main Benchmark Runner
// ---------------------------------------------------------------------------
int main(int argc, char** argv)
{
	BenchConfig cfg;
	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--json") == 0)
			cfg.json = true;
		else if (std::strcmp(argv[i], "--quick") == 0)
			cfg.quick = true;
		else if (std::strcmp(argv[i], "--warmup") == 0 && i + 1 < argc)
			cfg.warmup = std::max(0, std::atoi(argv[++i]));
		else if (std::strcmp(argv[i], "--iterations") == 0 && i + 1 < argc)
			cfg.iterations_override = std::max(1, std::atoi(argv[++i]));
		else if (std::strcmp(argv[i], "--filter") == 0 && i + 1 < argc)
			cfg.filter = argv[++i];
	}

	BenchSystemInterface sys_iface;
	BenchRenderInterface render_iface;
	BenchFontEngineInterface font_iface;

	Rml::SetSystemInterface(&sys_iface);
	Rml::SetRenderInterface(&render_iface);
	Rml::SetFontEngineInterface(&font_iface);

	if (!Rml::Initialise())
	{
		std::fprintf(stderr, "Failed to initialize RmlUi\n");
		return 1;
	}

	Rml::Context* ctx = Rml::CreateContext("bench", Rml::Vector2i(1280, 720));
	if (!ctx)
	{
		std::fprintf(stderr, "Failed to create RmlUi context\n");
		Rml::Shutdown();
		return 1;
	}

	std::vector<BenchResult> results;
	auto run = [&](const std::string& name, const std::string& cat, int iters, const std::function<void()>& fn) {
		if (MatchesFilter(name, cfg.filter))
			results.push_back(MeasureBench(name, cat, iters, cfg, fn));
	};

	// =========================================================================
	// 1. PARSE: RML & RCSS Parsing / Serialization
	// =========================================================================
	{
		const Rml::String doc_rml = BuildHudDocumentRml(40);
		run("rml_load_document_medium", "parse", 60, [&] {
			Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(doc_rml);
			g_sink += static_cast<uint64_t>(doc != nullptr);
			doc->Close();
			ctx->Update();
		});
	}
	{
		const Rml::String css_rml = BuildLargeStylesheetRml(256);
		run("rcss_parse_stylesheet_256", "parse", 60, [&] {
			Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(css_rml);
			g_sink += static_cast<uint64_t>(doc != nullptr);
			doc->Close();
			ctx->Update();
		});
	}
	{
		const Rml::String shell_rml = BuildHudDocumentRml(0);
		const Rml::String rows_rml = BuildSelectorBodyRml(100);
		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(shell_rml);
		doc->Show();
		Rml::Element* root = doc->GetElementById("root");
		run("rml_set_inner_rml_100", "parse", 50, [&] {
			root->SetInnerRML(rows_rml);
			g_sink += static_cast<uint64_t>(root->GetNumChildren());
		});
		root->SetInnerRML(rows_rml);
		ctx->Update();
		run("rml_get_inner_rml_serialize", "parse", 80, [&] {
			Rml::String out = root->GetInnerRML();
			g_sink += out.size();
		});
		doc->Close();
		ctx->Update();
	}

	// =========================================================================
	// 2. STYLE: Selector Matching, Class/Pseudo Toggle & Custom Properties
	// =========================================================================
	{
		Rml::String css = R"(
			body { font-family: BenchFont; font-size: 14px; width: 1280px; height: 720px; --accent: #38bdf8; --bg: #1e293b; }
			div { display: block; }
			.row { display: flex; flex-direction: row; padding: 2px; }
			.cell { width: 120px; color: var(--accent); background-color: var(--bg); }
			.hidden { display: none; }
		)";
		for (int i = 0; i < 200; ++i)
		{
			css += ".r" + Rml::ToString(i % 16) + " > .c" + Rml::ToString((i * 3) % 16) +
				":not(.disabled) { scrollbar-margin: " + Rml::ToString((i % 9) + 1) + "px; }\n";
		}
		css += "#container:hover .cell { color: #facc15; }\n";
		css += "#container.active .row > .cell { border-color: #22d3ee; }\n";

		Rml::String doc_rml = "<rml><head><style>" + css + "</style></head><body><div id=\"container\">" + BuildSelectorBodyRml(100) + "</div></body></rml>";
		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(doc_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();
		Rml::Element* container = doc->GetElementById("container");

		bool toggle_hover = false;
		run("selector_pseudo_toggle_500", "style", 80, [&] {
			toggle_hover = !toggle_hover;
			container->SetPseudoClass("hover", toggle_hover);
			ctx->Update();
		});

		bool toggle_cls = false;
		run("selector_class_toggle_500", "style", 80, [&] {
			toggle_cls = !toggle_cls;
			container->SetClass("active", toggle_cls);
			ctx->Update();
		});

		run("selector_query_all_500", "style", 120, [&] {
			Rml::ElementList matched;
			container->QuerySelectorAll(matched, "div.row > div.cell:not(.hidden)");
			g_sink += matched.size();
		});

		run("dom_lookup_class_500", "style", 120, [&] {
			Rml::ElementList matched;
			container->GetElementsByClassName(matched, "cell");
			g_sink += matched.size();
		});

		run("selector_attr_token_500", "style", 120, [&] {
			Rml::ElementList matched;
			container->QuerySelectorAll(matched, "[class~=cell]");
			g_sink += matched.size();
		});

		bool toggle_var = false;
		run("custom_prop_var_cascade", "style", 80, [&] {
			toggle_var = !toggle_var;
			doc->SetProperty("--accent", toggle_var ? "#f43f5e" : "#38bdf8");
			doc->SetProperty("--bg", toggle_var ? "#0f172a" : "#1e293b");
			ctx->Update();
		});

		doc->Close();
		ctx->Update();
	}

	// =========================================================================
	// 3. LAYOUT: Nested Flexbox, Wrapped Grid, Table, Block/Inline, Partial
	// =========================================================================
	{
		const Rml::String nested_flex_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			.stf { float: left; clear: both; border: 1px #444; padding: 6px; }
			.fx { display: flex; flex-direction: row; padding: 6px; border: 1px #666; }
			.col { display: flex; flex-direction: column; padding: 4px; flex: 1 1 auto; }
			.leaf { padding: 4px 8px; }
		</style></head><body><div id="host"></div></body></rml>)";

		const Rml::String nested_body = R"(
			<div class="stf"><div class="fx"><div class="col"><div class="fx"><div class="col"><div class="fx">
				<div class="leaf">Alpha item text</div><div class="leaf">Beta item text</div>
			</div></div><div class="col"><div class="fx">
				<div class="leaf">Gamma item text</div><div class="leaf">Delta item text</div>
			</div></div></div></div><div class="col"><div class="fx"><div class="col"><div class="fx">
				<div class="leaf">Epsilon item text</div><div class="leaf">Zeta item text</div>
			</div></div></div></div></div></div>)";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(nested_flex_rml);
		doc->Show();
		Rml::Element* host = doc->GetElementById("host");
		host->SetInnerRML(nested_body);
		ctx->Update();

		bool flip = false;
		run("layout_flexbox_nested_deep", "layout", 60, [&] {
			flip = !flip;
			host->SetProperty("width", flip ? "1180px" : "1160px");
			ctx->Update();
		});
		doc->Close();
		ctx->Update();
	}

	{
		Rml::String grid_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			#grid { display: flex; flex-wrap: wrap; justify-content: space-between; width: 1180px; }
			.card { display: flex; flex-direction: column; width: 140px; height: 64px; margin: 4px; padding: 6px; border: 1px #555; box-sizing: border-box; }
			.t { font-size: 15px; }
			.s { font-size: 12px; color: #999; }
		</style></head><body><div id="grid">)";
		for (int i = 0; i < 120; ++i)
			grid_rml += "<div class=\"card\"><div class=\"t\">Card " + Rml::ToString(i) + "</div><div class=\"s\">Subtext</div></div>";
		grid_rml += "</div></body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(grid_rml);
		doc->Show();
		ctx->Update();
		Rml::Element* grid = doc->GetElementById("grid");

		bool wflip = false;
		run("layout_flexbox_grid_120", "layout", 80, [&] {
			wflip = !wflip;
			grid->SetProperty("width", wflip ? "1140px" : "1180px");
			ctx->Update();
		});
		doc->Close();
		ctx->Update();
	}

	{
		Rml::String table_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			table { display: table; width: 100%; border-collapse: collapse; }
			tr { display: table-row; }
			td { display: table-cell; padding: 4px 6px; border: 1px #444; }
			.num { width: 12%; text-align: right; }
			.name { width: 32%; }
		</style></head><body><table id="tbl">)";
		for (int r = 0; r < 64; ++r)
		{
			table_rml += "<tr><td class=\"num\">" + Rml::ToString(r) + "</td><td class=\"name\">Player_" + Rml::ToString(r) +
				"</td><td>TeamA</td><td class=\"num\">" + Rml::ToString(r * 13) +
				"</td><td class=\"num\">" + Rml::ToString(r * 3) + "</td><td>Active</td></tr>";
		}
		table_rml += "</table></body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(table_rml);
		doc->Show();
		ctx->Update();
		Rml::Element* tbl = doc->GetElementById("tbl");

		bool tflip = false;
		run("layout_table_64x6", "layout", 50, [&] {
			tflip = !tflip;
			tbl->SetProperty("width", tflip ? "1160px" : "1200px");
			ctx->Update();
		});
		doc->Close();
		ctx->Update();
	}

	{
		Rml::String block_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1000px; height: 700px; }
			div, p { display: block; }
			.col { float: left; width: 31%; margin: 1%; padding: 8px; box-sizing: border-box; border: 1px #444; }
			.tag { display: inline-block; padding: 2px 5px; margin: 2px; background-color: #234; }
		</style></head><body><div id="wrap">)";
		for (int i = 0; i < 18; ++i)
		{
			block_rml += "<div class=\"col\"><p>Lorem ipsum dolor sit amet, consectetur adipiscing elit. "
				"<span class=\"tag\">fast</span> <span class=\"tag\">clean</span> "
				"Sed do eiusmod tempor incididunt ut labore et dolore magna aliqua.</p></div>";
		}
		block_rml += "</div></body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(block_rml);
		doc->Show();
		ctx->Update();
		Rml::Element* wrap = doc->GetElementById("wrap");

		bool bflip = false;
		run("layout_block_inline_doc", "layout", 60, [&] {
			bflip = !bflip;
			wrap->SetProperty("width", bflip ? "960px" : "1000px");
			ctx->Update();
		});
		doc->Close();
		ctx->Update();
	}

	{
		Rml::String partial_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			div { display: block; }
			.panel { float: left; width: 280px; height: 320px; margin: 6px; padding: 6px; border: 1px #333; overflow: hidden; }
			.row { height: 22px; padding: 2px; border-bottom: 1px #222; }
		</style></head><body>)";
		for (int p = 0; p < 4; ++p)
		{
			partial_rml += "<div class=\"panel\">";
			for (int r = 0; r < 100; ++r)
			{
				if (p == 3 && r == 99)
					partial_rml += "<div class=\"row\" id=\"leaf\">Leaf 0</div>";
				else
					partial_rml += "<div class=\"row\">Row " + Rml::ToString(p * 100 + r) + "</div>";
			}
			partial_rml += "</div>";
		}
		partial_rml += "</body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(partial_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();
		Rml::Element* leaf = doc->GetElementById("leaf");

		int tick = 0;
		run("layout_partial_dirty_leaf", "layout", 100, [&] {
			tick++;
			leaf->SetProperty("width", (tick & 1) ? "200px" : "220px");
			ctx->Update();
		});
		doc->Close();
		ctx->Update();
	}

	// =========================================================================
	// 4. TEXT: break-word, break-all, UTF-8 text-transform & geometry
	// =========================================================================
	{
		const Rml::String base_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 15px; width: 260px; height: 600px; overflow: auto; }
			#chat { display: flex; flex-direction: column; }
			#chat > div { word-break: break-word; padding: 2px; border: 1px #333; }
		</style></head><body><div id="chat"></div></body></rml>)";

		Rml::String long_msgs;
		for (int i = 0; i < 12; ++i)
			long_msgs += "<div>SuperLongUnbrokenIdentifierToken_" + Rml::ToString(i) +
				"_aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa</div>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(base_rml);
		doc->Show();
		Rml::Element* chat = doc->GetElementById("chat");
		chat->SetInnerRML(long_msgs);
		ctx->Update();
		ctx->Render();

		run("text_wrap_break_word", "text", 60, [&] {
			chat->SetInnerRML(long_msgs);
			ctx->Update();
			ctx->Render();
		});
		doc->Close();
		ctx->Update();
	}

	{
		const Rml::String base_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 15px; width: 260px; height: 600px; }
			#box > div { display: block; word-break: break-all; padding: 2px; }
		</style></head><body><div id="box"></div></body></rml>)";

		Rml::String msgs;
		for (int i = 0; i < 12; ++i)
			msgs += "<div>0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefghijklmnopqrstuvwxyz</div>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(base_rml);
		doc->Show();
		Rml::Element* box = doc->GetElementById("box");
		box->SetInnerRML(msgs);
		ctx->Update();
		ctx->Render();

		run("text_wrap_break_all", "text", 60, [&] {
			box->SetInnerRML(msgs);
			ctx->Update();
			ctx->Render();
		});
		doc->Close();
		ctx->Update();
	}

	{
		const Rml::String utf8_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 640px; height: 480px; }
			#t { display: block; text-transform: uppercase; }
		</style></head><body><div id="t"></div></body></rml>)";

		Rml::String utf8_body;
		for (int i = 0; i < 20; ++i)
			utf8_body += "The quick brown fox jumps over the lazy dog 0123456789. ";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(utf8_rml);
		doc->Show();
		Rml::Element* t = doc->GetElementById("t");
		t->SetInnerRML(utf8_body);
		ctx->Update();
		ctx->Render();

		run("text_utf8_transform_1k", "text", 100, [&] {
			t->SetInnerRML(utf8_body);
			ctx->Update();
			ctx->Render();
		});
		doc->Close();
		ctx->Update();
	}

	// =========================================================================
	// 5. DATABIND: DataModel, data-for List Diffing & Data Expressions
	// =========================================================================
	{
		struct RowItem {
			Rml::String name;
			int score = 0;
			bool active = true;
		};
		struct BenchModel {
			Rml::Vector<RowItem> items;
			int counter = 0;
			int threshold = 50;
		} model;

		model.items.resize(200);
		for (int i = 0; i < 200; ++i)
			model.items[static_cast<size_t>(i)] = {"Player_" + Rml::ToString(i), i * 10, (i % 2) == 0};

		Rml::DataModelConstructor ctor = ctx->CreateDataModel("bench_model");
		if (auto sh = ctor.RegisterStruct<RowItem>())
		{
			sh.RegisterMember("name", &RowItem::name);
			sh.RegisterMember("score", &RowItem::score);
			sh.RegisterMember("active", &RowItem::active);
		}
		ctor.RegisterArray<Rml::Vector<RowItem>>();
		ctor.Bind("items", &model.items);
		ctor.Bind("counter", &model.counter);
		ctor.Bind("threshold", &model.threshold);
		Rml::DataModelHandle handle = ctor.GetModelHandle();

		const Rml::String db_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1000px; height: 700px; }
			div { display: block; }
			.r { display: flex; flex-direction: row; height: 20px; }
			.c { width: 180px; }
		</style></head><body data-model="bench_model">
			<div data-for="it : items" class="r">
				<div class="c">{{it.name}}</div>
				<div class="c">{{it.score}}</div>
				<div class="c" data-if="it.active">ON</div>
			</div>
		</body></rml>)";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(db_rml);
		doc->Show();
		ctx->Update();

		run("databind_list_update_200", "databind", 50, [&] {
			model.counter++;
			for (size_t i = 0; i < model.items.size(); ++i)
				model.items[i].score = static_cast<int>(i) * 10 + model.counter;
			handle.DirtyVariable("items");
			ctx->Update();
		});

		bool shrink = false;
		run("databind_list_rebuild_200", "databind", 30, [&] {
			shrink = !shrink;
			const size_t n = shrink ? 180 : 200;
			model.items.resize(n);
			for (size_t i = 0; i < n; ++i)
				model.items[i] = {"Item_" + Rml::ToString(static_cast<int>(i)), static_cast<int>(i) + model.counter, (i & 1) == 0};
			handle.DirtyVariable("items");
			ctx->Update();
		});

		doc->Close();
		ctx->Update();

		Rml::String expr_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1000px; height: 700px; }
			div { display: block; height: 18px; }
		</style></head><body data-model="bench_model">)";
		for (int i = 0; i < 100; ++i)
		{
			expr_rml += "<div data-class-hi=\"(counter + " + Rml::ToString(i) + ") > threshold\">"
				"{{(counter * 2 + " + Rml::ToString(i) + ") > threshold ? 'HIGH' : 'LOW'}}: {{counter + " + Rml::ToString(i) + "}}</div>";
		}
		expr_rml += "</body></rml>";

		Rml::ElementDocument* expr_doc = ctx->LoadDocumentFromMemory(expr_rml);
		expr_doc->Show();
		ctx->Update();

		run("databind_expr_eval_100", "databind", 80, [&] {
			model.counter = (model.counter + 7) % 100;
			handle.DirtyVariable("counter");
			ctx->Update();
		});

		expr_doc->Close();
		ctx->Update();
		ctx->RemoveDataModel("bench_model");
	}

	// =========================================================================
	// 6. RENDER: Steady-State Frame, Rounded Borders + Shadows, Scroll Viewport
	// =========================================================================
	{
		const Rml::String steady_rml = BuildHudDocumentRml(100);
		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(steady_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();

		run("render_steady_frame_500", "render", 400, [&] {
			ctx->Update();
			ctx->Render();
		});

		doc->Close();
		ctx->Update();
	}

	{
		// Measure tessellation independently of layout, clipping and the box-shadow cache.
		const Rml::RenderBox box({96.f, 48.f}, {0.f, 0.f}, {3.f, 3.f, 3.f, 3.f}, {12.f, 6.f, 12.f, 6.f});
		const Rml::ColourbPremultiplied color(56, 189, 248, 255);
		const Rml::ColourbPremultiplied borders[4] = {color, color, color, color};
		run("mesh_rounded_box_100", "render", 150, [&] {
			for (int i = 0; i < 100; ++i)
			{
				Rml::Mesh mesh;
				Rml::MeshUtilities::GenerateBackgroundBorder(mesh, box, Rml::ColourbPremultiplied(255), borders);
				g_sink += mesh.vertices.size() + mesh.indices.size();
			}
		});
		run("mesh_rounded_append_100", "render", 100, [&] {
			Rml::Mesh mesh;
			for (int i = 0; i < 100; ++i)
				Rml::MeshUtilities::GenerateBackgroundBorder(mesh, box, Rml::ColourbPremultiplied(255), borders);
			g_sink += mesh.vertices.size() + mesh.indices.size();
		});
	}

	{
		Rml::String border_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			.b { float: left; width: 96px; height: 48px; margin: 6px; padding: 6px;
			     background-color: #1e293b; border: 3px #38bdf8; border-radius: 12px 6px 12px 6px;
			     box-shadow: 0px 4px 8px #000a; }
		</style></head><body><div id="host">)";
		for (int i = 0; i < 100; ++i)
			border_rml += "<div class=\"b\">B" + Rml::ToString(i) + "</div>";
		border_rml += "</div></body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(border_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();
		Rml::Element* host = doc->GetElementById("host");

		bool rflip = false;
		run("render_rounded_borders_100", "render", 60, [&] {
			rflip = !rflip;
			host->SetProperty("width", rflip ? "1180px" : "1200px");
			ctx->Update();
			ctx->Render();
		});

		doc->Close();
		ctx->Update();
	}

	{
		Rml::String scroll_rml = R"(<rml><head><style>
			body { font-family: BenchFont; font-size: 14px; width: 800px; height: 600px; }
			#sc { display: block; width: 760px; height: 400px; overflow-y: scroll; border: 1px #444; }
			.r { display: block; height: 24px; padding: 2px 6px; border-bottom: 1px #222; }
		</style></head><body><div id="sc">)";
		for (int i = 0; i < 300; ++i)
			scroll_rml += "<div class=\"r\">Scrollable Row Item #" + Rml::ToString(i) + "</div>";
		scroll_rml += "</div></body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(scroll_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();
		Rml::Element* sc = doc->GetElementById("sc");

		float pos = 0.0f;
		run("render_scroll_viewport_300", "render", 120, [&] {
			pos += 37.0f;
			if (pos > 4000.0f)
				pos = 0.0f;
			sc->SetScrollTop(pos);
			ctx->Update();
			ctx->Render();
		});

		doc->Close();
		ctx->Update();
	}

	// =========================================================================
	// 7. ANIM & CORE: Active Keyframe/Transform Animations & String Utilities
	// =========================================================================
	{
		Rml::String anim_rml = R"(<rml><head><style>
			@keyframes pulse {
				0% { transform: translateX(0px) scale(1.0); opacity: 0.6; }
				50% { transform: translateX(40px) scale(1.1); opacity: 1.0; }
				100% { transform: translateX(0px) scale(1.0); opacity: 0.6; }
			}
			body { font-family: BenchFont; font-size: 14px; width: 1200px; height: 700px; }
			.a { float: left; width: 80px; height: 40px; margin: 4px; background-color: #2563eb;
			     animation: 2.0s linear infinite pulse; }
		</style></head><body>)";
		for (int i = 0; i < 100; ++i)
			anim_rml += "<div class=\"a\">A" + Rml::ToString(i) + "</div>";
		anim_rml += "</body></rml>";

		Rml::ElementDocument* doc = ctx->LoadDocumentFromMemory(anim_rml);
		doc->Show();
		ctx->Update();
		ctx->Render();

		run("anim_transform_step_100", "anim", 150, [&] {
			sys_iface.AdvanceTime(0.016);
			ctx->Update();
			ctx->Render();
		});

		doc->Close();
		ctx->Update();
	}

	{
		const Rml::String sample_utf8 =
			"alpha, beta, gamma, delta, epsilon, zeta, eta, theta, iota, kappa, lambda, mu, nu, xi, omicron, pi";
		const Rml::String sample_rml_esc = "Hello <world> & \"friends\" > 100% <tag attr=\"val\"> &amp; more";

		run("core_string_utf8_ops", "anim", 300, [&] {
			Rml::StringList list;
			Rml::StringUtilities::ExpandString(list, sample_utf8, ',');
			Rml::String joined;
			Rml::StringUtilities::JoinString(joined, list, ';');
			Rml::String enc = Rml::StringUtilities::EncodeRml(sample_rml_esc);
			Rml::String dec = Rml::StringUtilities::DecodeRml(enc);
			g_sink += Rml::StringUtilities::LengthUTF8(joined) + dec.size();
		});
	}

	g_sink += render_iface.GetHashAcc();

	Rml::RemoveContext("bench");
	Rml::Shutdown();

	// Output
	if (cfg.json)
	{
		const unsigned cores = std::thread::hardware_concurrency();
#if defined(_WIN32)
		const char* plat = "Windows";
#elif defined(__APPLE__)
		const char* plat = "macOS";
#else
		const char* plat = "Linux";
#endif
		std::printf("{\n");
		std::printf("  \"meta\": {\n");
		std::printf("    \"platform\": \"%s\",\n", plat);
		std::printf("    \"cpu_cores\": %u\n", cores);
		std::printf("  },\n");
		std::printf("  \"benchmarks\": [\n");
		for (size_t i = 0; i < results.size(); ++i)
		{
			const auto& r = results[i];
			std::printf("    {\"name\": \"%s\", \"category\": \"%s\", \"iterations\": %d, "
						"\"min_ns\": %.2f, \"p50_ns\": %.2f, \"p95_ns\": %.2f, \"mean_ns\": %.2f, "
						"\"ops_per_sec\": %.2f, \"allocs\": %llu}%s\n",
				EscapeJson(r.name).c_str(), EscapeJson(r.category).c_str(), r.iterations, r.min_ns, r.p50_ns, r.p95_ns, r.mean_ns, r.ops_per_sec,
				static_cast<unsigned long long>(r.allocs), (i + 1 < results.size()) ? "," : "");
		}
		std::printf("  ]\n");
		std::printf("}\n");
	}
	else
	{
		std::printf("%-32s %-10s %12s %12s %10s\n", "Benchmark", "Category", "p50 (us)", "p95 (us)", "Allocs");
		std::printf("--------------------------------------------------------------------------------\n");
		for (const auto& r : results)
		{
			std::printf("%-32s %-10s %12.2f %12.2f %10llu\n", r.name.c_str(), r.category.c_str(), r.p50_ns / 1000.0, r.p95_ns / 1000.0,
				static_cast<unsigned long long>(r.allocs));
		}
	}

	return 0;
}
