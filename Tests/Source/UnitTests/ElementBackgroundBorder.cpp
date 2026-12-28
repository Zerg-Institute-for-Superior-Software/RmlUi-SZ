#include "../Common/TestsInterface.h"
#include "../Common/TestsShell.h"
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderBox.h>
#include <RmlUi/Core/Types.h>
#include <cmath>
#include <doctest.h>
#include <float.h>
#include <limits>
#include <utility>

using namespace Rml;

static String GenerateRowsRml(int num_rows, String row_rml)
{
	String rml;
	rml.reserve(num_rows * row_rml.size());
	for (int i = 0; i < num_rows; i++)
		rml += row_rml;
	return rml;
}

static const String document_basic_rml = R"(
<rml>
<head>
<title>Demo</title>
<link type="text/rcss" href="/assets/rml.rcss" />
<link type="text/rcss" href="/../Tests/Data/style.rcss" />
<style>
	body {
		width: 800px;
		height: 800px;
	}
	#wrapper {
		height: 300.3px;
		overflow-y: scroll;
		background-color: #333;
	}
	#wrapper > div {
		height: 100.25px;
		background-color: #c33;
		margin: 5.333px 0;
		position: relative;
	}
</style>
</head>
<body>
	<div id="wrapper">
	</div>
</body>
</rml>
)";

TEST_CASE("ElementBackgroundBorder.render_stats")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_basic_rml);
	REQUIRE(document);
	document->Show();

	constexpr int num_rows = 10;
	const String row_rml = "<div/>";
	const String inner_rml = GenerateRowsRml(num_rows, row_rml);

	Element* wrapper = document->GetElementById("wrapper");
	REQUIRE(wrapper);
	wrapper->SetInnerRML(inner_rml);

	context->Update();
	context->Render();

	TestsShell::RenderLoop();

	TestsRenderInterface* render_interface = TestsShell::GetTestsRenderInterface();
	if (!render_interface)
		return;

	MESSAGE(TestsShell::GetRenderStats());
	render_interface->Reset();

	for (int i = 1; i < 50; i++)
	{
		wrapper->SetScrollTop(1.3333f * float(i));
		context->Update();
		context->Render();
	}

	wrapper->SetScrollTop(FLT_MAX);
	context->Update();
	context->Render();

	// Offscreen rows are lazily culled on the first frame, so scrolling down reveals and compiles newly visible
	// rows at most once; verify a subsequent full scroll sweep incurs zero geometry recompilations.
	CHECK(render_interface->GetCounters().compile_geometry <= size_t(num_rows));
	render_interface->Reset();

	for (int i = 1; i < 50; i++)
	{
		wrapper->SetScrollTop(1.3333f * float(i));
		context->Update();
		context->Render();
	}

	wrapper->SetScrollTop(FLT_MAX);
	context->Update();
	context->Render();

	// Ensure that we have no unnecessary compile geometry commands. The geometry for the background-border should not
	// change in size as long as scrolling occurs in integer increments.
	CHECK(render_interface->GetCounters().compile_geometry == 0);

	document->Close();
	TestsShell::ShutdownShell();
}

static const String document_relative_offset_rml = R"(
<rml>
<head>
<title>Demo</title>
<link type="text/rcss" href="/assets/rml.rcss" />
<link type="text/rcss" href="/../Tests/Data/style.rcss" />
<style>
	body {
		width: 800px;
		height: 800px;
	}
	#wrapper {
		height: 600px;
		background-color: #333;
	}
	#wrapper > div {
		height: 10.333px;
		background-color: #c33;
		position: relative;
	}
</style>
</head>
<body>
	<div id="wrapper">
	</div>
</body>
</rml>
)";

TEST_CASE("ElementBackgroundBorder.background_edges_line_up_with_relative_offset")
{
	Context* context = TestsShell::GetContext();
	REQUIRE(context);

	ElementDocument* document = context->LoadDocumentFromMemory(document_relative_offset_rml);
	REQUIRE(document);
	document->Show();

	constexpr int num_children = 10;
	const String row_rml = "<div/>";
	const String inner_rml = GenerateRowsRml(num_children, row_rml);

	Element* wrapper = document->GetElementById("wrapper");
	REQUIRE(wrapper);
	wrapper->SetInnerRML(inner_rml);

	context->Update();
	context->Render();

	TestsShell::RenderLoop();

	TestsRenderInterface* render_interface = TestsShell::GetTestsRenderInterface();
	if (!render_interface)
		return;

	MESSAGE(TestsShell::GetRenderStats());
	render_interface->Reset();

	for (int i = 1; i < 100; i++)
	{
		for (int child_index = 0; child_index < num_children; child_index++)
		{
			Element* child = wrapper->GetChild(child_index);
			child->SetProperty(PropertyId::Top, Property(1.3333f * float(i), Unit::PX));
		}

		context->Update();
		context->Render();

		for (int child_index = 0; child_index < num_children - 1; child_index++)
		{
			Element* current_child = wrapper->GetChild(child_index);
			Element* next_child = wrapper->GetChild(child_index + 1);
			Vector2f current_bottom_right = current_child->GetAbsoluteOffset(BoxArea::Border).Round() + current_child->GetRenderBox().GetFillSize();
			Vector2f next_top_left = next_child->GetAbsoluteOffset(BoxArea::Border).Round();
			CHECK(current_bottom_right.y == next_top_left.y);
		}
	}

	// When changing the position using fractional increments we expect the size of the backgrounds to change, resulting
	// in new geometry. This is done to ensure that the top and bottom of each background lines up with the one for the
	// next element, thereby avoiding any gaps.
	CHECK(render_interface->GetCounters().compile_geometry > 0);
	MESSAGE("Compile geometry after movement: ", render_interface->GetCounters().compile_geometry);

	document->Close();
	TestsShell::ShutdownShell();
}

TEST_CASE("ElementBackgroundBorder.border_radius_outer_scaling_and_thick_borders")
{
	auto verify_mesh_validity = [](const Mesh& mesh, Vector2f outer_size) {
		REQUIRE(!mesh.vertices.empty());
		REQUIRE(!mesh.indices.empty());
		REQUIRE(mesh.indices.size() % 3 == 0);

		for (const Vertex& v : mesh.vertices)
		{
			CHECK(std::isfinite(v.position.x));
			CHECK(std::isfinite(v.position.y));
			CHECK(v.position.x >= -0.01f);
			CHECK(v.position.y >= -0.01f);
			CHECK(v.position.x <= outer_size.x + 0.01f);
			CHECK(v.position.y <= outer_size.y + 0.01f);
		}

		// Check no inverted (clockwise / positive-area) triangles under RmlUi's counter-clockwise-in-Y-down winding.
		for (size_t i = 0; i < mesh.indices.size(); i += 3)
		{
			const Vector2f p0 = mesh.vertices[mesh.indices[i + 0]].position;
			const Vector2f p1 = mesh.vertices[mesh.indices[i + 1]].position;
			const Vector2f p2 = mesh.vertices[mesh.indices[i + 2]].position;
			const float cross = (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x);
			CHECK(cross <= 1e-2f);
		}
	};

	const ColourbPremultiplied bg(255, 255, 255, 255);
	const ColourbPremultiplied borders[4] = {
		ColourbPremultiplied(255, 0, 0, 255),
		ColourbPremultiplied(0, 255, 0, 255),
		ColourbPremultiplied(0, 0, 255, 255),
		ColourbPremultiplied(255, 255, 0, 255),
	};

	SUBCASE("Bordered 16x16 circle scales outer radius against outer box (8px) rather than inner box (6px)")
	{
		// Outer = 16x16, border = 2px all around => inner/fill = 12x12, border-radius = 100px => true circle R = 8px, r = 6px.
		RenderBox box(Vector2f(12.f, 12.f), Vector2f(0.f), Array<float, 4>{2.f, 2.f, 2.f, 2.f}, Array<float, 4>{100.f, 100.f, 100.f, 100.f});
		Mesh mesh;
		MeshUtilities::GenerateBackgroundBorder(mesh, box, bg, borders);
		verify_mesh_validity(mesh, Vector2f(16.f, 16.f));

		// For a true 16x16 circle centered at (8,8), every outer border vertex sits at distance 8.0 from (8,8).
		float max_dist = 0.f;
		float min_outer_dist = 1000.f;
		for (const Vertex& v : mesh.vertices)
		{
			const float d = (v.position - Vector2f(8.f, 8.f)).Magnitude();
			max_dist = Math::Max(max_dist, d);
			if (d > 7.0f)
				min_outer_dist = Math::Min(min_outer_dist, d);
		}
		CHECK(max_dist == doctest::Approx(8.f).epsilon(0.05f));
		CHECK(min_outer_dist == doctest::Approx(8.f).epsilon(0.05f));
	}

	SUBCASE("Odd-pixel bordered pill (21x21) produces exact outer radius 10.5 without upward rounding overlap")
	{
		RenderBox box(Vector2f(17.f, 17.f), Vector2f(0.f), Array<float, 4>{2.f, 2.f, 2.f, 2.f}, Array<float, 4>{50.f, 50.f, 50.f, 50.f});
		Mesh mesh;
		MeshUtilities::GenerateBackgroundBorder(mesh, box, bg, borders);
		verify_mesh_validity(mesh, Vector2f(21.f, 21.f));
	}

	SUBCASE("Asymmetric thick border (.arc: 80x80 inner + 40px border + 0 150 radius) never self-intersects inner curves")
	{
		RenderBox box(Vector2f(80.f, 80.f), Vector2f(0.f), Array<float, 4>{40.f, 40.f, 40.f, 40.f}, Array<float, 4>{0.f, 150.f, 0.f, 150.f});
		Mesh bg_mesh;
		MeshUtilities::GenerateBackground(bg_mesh, box, bg);
		// Every background vertex must stay strictly inside the inner box [40, 120] x [40, 120].
		for (const Vertex& v : bg_mesh.vertices)
		{
			CHECK(v.position.x >= 40.f - 0.01f);
			CHECK(v.position.y >= 40.f - 0.01f);
			CHECK(v.position.x <= 120.f + 0.01f);
			CHECK(v.position.y <= 120.f + 0.01f);
		}

		Mesh full_mesh;
		MeshUtilities::GenerateBackgroundBorder(full_mesh, box, bg, borders);
		verify_mesh_validity(full_mesh, Vector2f(160.f, 160.f));
	}

	SUBCASE("Single oversized corner with thick border (40x40 inner + 20px border + 100 0 0 0)")
	{
		RenderBox box(Vector2f(40.f, 40.f), Vector2f(0.f), Array<float, 4>{20.f, 20.f, 20.f, 20.f}, Array<float, 4>{100.f, 0.f, 0.f, 0.f});
		Mesh full_mesh;
		MeshUtilities::GenerateBackgroundBorder(full_mesh, box, bg, borders);
		verify_mesh_validity(full_mesh, Vector2f(80.f, 80.f));
	}

	SUBCASE("An invalid corner becomes square without changing its rounded neighbor")
	{
		auto generate = [&](float radius) {
			const RenderBox box(Vector2f(44.f), Vector2f(0.f), {2, 2, 2, 2}, {radius, 12, 0, 0});
			Mesh mesh;
			MeshUtilities::GenerateBackgroundBorder(mesh, box, bg, borders);
			return mesh;
		};
		const Mesh expected = generate(0.f);
		for (float radius : {-24.f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
		{
			CAPTURE(radius);
			CHECK(generate(radius) == expected);
		}
	}

	SUBCASE("A collapsed outer box still has a four-point fill")
	{
		const RenderBox box(Vector2f(20.f), {}, {-10, -10, -10, -10}, {1, 1, 1, 1});
		Mesh mesh;
		MeshUtilities::GenerateBackground(mesh, box, bg);
		CHECK(mesh.vertices.size() == 4);
		CHECK(mesh.indices.size() == 6);
	}

	SUBCASE("Adjacent maximum radii scale to a circle without overflowing their sum")
	{
		const RenderBox box(Vector2f(44.f), Vector2f(0.f), {2, 2, 2, 2}, {FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX});
		Mesh mesh;
		MeshUtilities::GenerateBackground(mesh, box, bg);
		REQUIRE(mesh.vertices.size() > 4);
		for (const Vertex& v : mesh.vertices)
			CHECK((v.position - Vector2f(24.f)).Magnitude() == doctest::Approx(22.f));
	}

	SUBCASE("Appending a rounded border preserves the fill and interpolates colors along both arcs")
	{
		for (const auto& [radius, points] : {std::pair{12.f, 5}, std::pair{72.f, 15}})
		{
			const RenderBox box(Vector2f(156.f), {3, 5}, {2, 2, 2, 2}, {radius, radius, radius, radius});
			const int samples = 4 * points;
			CAPTURE(samples);
			Mesh mesh;
			MeshUtilities::GenerateBackground(mesh, box, bg);
			REQUIRE(mesh.vertices.size() == size_t(samples));
			const size_t fill_indices = mesh.indices.size();
			REQUIRE(fill_indices == size_t(3 * (samples - 2)));
			MeshUtilities::GenerateBackgroundBorder(mesh, box, ColourbPremultiplied(0, 0), borders);
			REQUIRE(mesh.vertices.size() == size_t(3 * samples));
			REQUIRE(mesh.indices.size() == fill_indices + 6 * samples);
			for (size_t i = 0; i < mesh.indices.size(); ++i)
			{
				CHECK(mesh.indices[i] >= (i < fill_indices ? 0 : samples));
				CHECK(mesh.indices[i] < (i < fill_indices ? samples : 3 * samples));
			}

			for (int i = 0; i < samples; ++i)
			{
				const int corner = i / points;
				const float t = float(i % points) / float(points - 1);
				const float angle = (float(corner + 2) + t) * (Math::RMLUI_PI / 2);
				const Vector2f direction(std::cos(angle), std::sin(angle));
				const Vector2f center =
					box.GetBorderOffset() + Vector2f(corner == 0 || corner == 3 ? radius : 160 - radius, corner < 2 ? radius : 160 - radius);
				const Vector2f inner = center + direction * (radius - 2);
				const Vector2f outer = center + direction * radius;
				const auto color = Math::RoundedLerp(t, borders[(corner + 3) % 4], borders[corner]);
				const Vertex& inner_vertex = mesh.vertices[samples + 2 * i];
				const Vertex& outer_vertex = mesh.vertices[samples + 2 * i + 1];
				CHECK((mesh.vertices[i].position - inner).Magnitude() < 0.001f);
				CHECK(mesh.vertices[i].colour == bg);
				CHECK((inner_vertex.position - inner).Magnitude() < 0.001f);
				CHECK((outer_vertex.position - outer).Magnitude() < 0.001f);
				CHECK(inner_vertex.colour == color);
				CHECK(outer_vertex.colour == color);
			}
		}
	}
}
