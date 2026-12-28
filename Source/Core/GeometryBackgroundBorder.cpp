#include "GeometryBackgroundBorder.h"
#include "../../Include/RmlUi/Core/Box.h"
#include "../../Include/RmlUi/Core/Math.h"
#include <algorithm>
#include <cmath>

namespace Rml {

namespace {

	struct ArcSample {
		Vector2f direction;
		float t;
	};

	ArcSample SampleArc(int corner, int num_points, int i)
	{
		const float a0 = float(corner + 2) * 0.5f * Math::RMLUI_PI;
		const float a1 = float(corner + 3) * 0.5f * Math::RMLUI_PI;
		const float t = float(i) / float(num_points - 1);
		const float angle = Math::Lerp(t, a0, a1);
		return {{Math::Cos(angle), Math::Sin(angle)}, t};
	}

	// The direction and interpolation weight depend only on the quadrant and tessellation.
	// Share a small immutable table across backgrounds and borders, keeping the same math for larger radii.
	const ArcSample* GetArcSamples(int corner, int num_points)
	{
		constexpr int limit = 12;
		if (num_points > limit)
			return nullptr;

		struct Table {
			ArcSample samples[4][limit - 2][limit];
			Table()
			{
				for (int c = 0; c < 4; c++)
					for (int n = 3; n <= limit; n++)
						for (int i = 0; i < n; i++)
							samples[c][n - 3][i] = SampleArc(c, n, i);
			}
		};
		static const Table table;
		return table.samples[corner][num_points - 3];
	}

} // namespace

GeometryBackgroundBorder::GeometryBackgroundBorder(Vector<Vertex>& vertices, Vector<int>& indices) : vertices(vertices), indices(indices) {}

BorderMetrics GeometryBackgroundBorder::ComputeBorderMetrics(Vector2f outer_position, EdgeSizes edge_sizes, Vector2f inner_size,
	CornerSizes outer_radii_def)
{
	BorderMetrics metrics = {};

	// -- Find the corner positions --

	const Vector2f inner_position = outer_position + Vector2f(edge_sizes[LEFT], edge_sizes[TOP]);
	const Vector2f outer_size = inner_size + Vector2f(edge_sizes[LEFT] + edge_sizes[RIGHT], edge_sizes[TOP] + edge_sizes[BOTTOM]);

	metrics.positions_outer = {
		outer_position,
		outer_position + Vector2f(outer_size.x, 0),
		outer_position + outer_size,
		outer_position + Vector2f(0, outer_size.y),
	};

	metrics.positions_inner = {
		inner_position,
		inner_position + Vector2f(inner_size.x, 0),
		inner_position + inner_size,
		inner_position + Vector2f(0, inner_size.y),
	};

	// -- For curved borders, find the positions to draw ellipses around, and the scaled outer and inner radii --

	if (outer_radii_def != CornerSizes{})
	{
		auto& outer_radii = metrics.outer_radii;
		for (int i = 0; i < 4; i++)
		{
			const float radius = outer_radii_def[i];
			outer_radii[i] = (radius > 0.f && std::isfinite(radius) ? radius : 0.f);
		}

		// Scale the outer radii per CSS Backgrounds Level 3 §4.5 so adjacent outer curves never overlap.
		// Sum in double so even two maximum finite radii preserve their proportions.
		const Vector2f clamped_outer_size = Math::Max(outer_size, Vector2f(0.f));
		const double horizontal =
			std::max(double(outer_radii[TOP_LEFT]) + outer_radii[TOP_RIGHT], double(outer_radii[BOTTOM_LEFT]) + outer_radii[BOTTOM_RIGHT]);
		const double vertical =
			std::max(double(outer_radii[TOP_LEFT]) + outer_radii[BOTTOM_LEFT], double(outer_radii[TOP_RIGHT]) + outer_radii[BOTTOM_RIGHT]);
		if (horizontal > clamped_outer_size.x || vertical > clamped_outer_size.y)
		{
			const double scale =
				std::min(horizontal > 0 ? clamped_outer_size.x / horizontal : 1.0, vertical > 0 ? clamped_outer_size.y / vertical : 1.0);
			for (float& radius : outer_radii)
				radius = float(radius * scale);
		}

		for (int i = 0; i < 4; i++)
		{
			if (outer_radii[i] > 0.f)
				metrics.arc_points[i] = 3 + Math::RoundToInteger(Math::Min(outer_radii[i] / 6.f, 97.f));
		}

		// Place the outer circle centers.
		metrics.positions_outer_circle_center = {
			metrics.positions_outer[TOP_LEFT] + Vector2f(1, 1) * outer_radii[TOP_LEFT],
			metrics.positions_outer[TOP_RIGHT] + Vector2f(-1, 1) * outer_radii[TOP_RIGHT],
			metrics.positions_outer[BOTTOM_RIGHT] + Vector2f(-1, -1) * outer_radii[BOTTOM_RIGHT],
			metrics.positions_outer[BOTTOM_LEFT] + Vector2f(1, -1) * outer_radii[BOTTOM_LEFT],
		};

		// Compute inner elliptic radii: outer radius minus adjacent border thicknesses; non-positive radii produce sharp corners.
		metrics.inner_radii = {
			Vector2f(outer_radii[TOP_LEFT]) - Vector2f(edge_sizes[LEFT], edge_sizes[TOP]),
			Vector2f(outer_radii[TOP_RIGHT]) - Vector2f(edge_sizes[RIGHT], edge_sizes[TOP]),
			Vector2f(outer_radii[BOTTOM_RIGHT]) - Vector2f(edge_sizes[RIGHT], edge_sizes[BOTTOM]),
			Vector2f(outer_radii[BOTTOM_LEFT]) - Vector2f(edge_sizes[LEFT], edge_sizes[BOTTOM]),
		};

		bool any_sharp_inner_corner = false;
		for (Vector2f& inner_radius : metrics.inner_radii)
		{
			if (inner_radius.x <= 0.f || inner_radius.y <= 0.f)
			{
				inner_radius = Vector2f(0.f);
				any_sharp_inner_corner = true;
			}
		}

		// When all four inner corners remain rounded, inner_r_a + inner_r_b = r_a + r_b - (edge_a + edge_b) <= inner_size
		// holds automatically and inner centers coincide with outer centers. Only when at least one corner collapses to
		// sharp can an asymmetric thick border exceed inner_size and require independent inner-radii clamping.
		if (any_sharp_inner_corner)
		{
			const Vector2f clamped_inner_size = Math::Max(inner_size, Vector2f(0.f));
			float inner_scale = 1.0f;
			if (const float sum = metrics.inner_radii[TOP_LEFT].x + metrics.inner_radii[TOP_RIGHT].x; sum > 0.f)
				inner_scale = Math::Min(inner_scale, clamped_inner_size.x / sum); // Top
			if (const float sum = metrics.inner_radii[TOP_RIGHT].y + metrics.inner_radii[BOTTOM_RIGHT].y; sum > 0.f)
				inner_scale = Math::Min(inner_scale, clamped_inner_size.y / sum); // Right
			if (const float sum = metrics.inner_radii[BOTTOM_RIGHT].x + metrics.inner_radii[BOTTOM_LEFT].x; sum > 0.f)
				inner_scale = Math::Min(inner_scale, clamped_inner_size.x / sum); // Bottom
			if (const float sum = metrics.inner_radii[BOTTOM_LEFT].y + metrics.inner_radii[TOP_LEFT].y; sum > 0.f)
				inner_scale = Math::Min(inner_scale, clamped_inner_size.y / sum); // Left

			if (inner_scale < 1.0f)
			{
				for (Vector2f& inner_radius : metrics.inner_radii)
					inner_radius *= inner_scale;
			}

			metrics.positions_inner_circle_center = {
				metrics.positions_inner[TOP_LEFT] + Vector2f(1, 1) * metrics.inner_radii[TOP_LEFT],
				metrics.positions_inner[TOP_RIGHT] + Vector2f(-1, 1) * metrics.inner_radii[TOP_RIGHT],
				metrics.positions_inner[BOTTOM_RIGHT] + Vector2f(-1, -1) * metrics.inner_radii[BOTTOM_RIGHT],
				metrics.positions_inner[BOTTOM_LEFT] + Vector2f(1, -1) * metrics.inner_radii[BOTTOM_LEFT],
			};
		}
		else
		{
			metrics.positions_inner_circle_center = metrics.positions_outer_circle_center;
		}
	}

	return metrics;
}

void GeometryBackgroundBorder::DrawBackground(const BorderMetrics& metrics, ColourbPremultiplied color)
{
	const int offset_vertices = (int)vertices.size();

	for (int corner = 0; corner < 4; corner++)
		DrawBackgroundCorner(Corner(corner), metrics.positions_inner[corner], metrics.positions_inner_circle_center[corner],
			metrics.arc_points[corner], metrics.inner_radii[corner], color);

	FillBackground(offset_vertices);
}

void GeometryBackgroundBorder::DrawBorder(const BorderMetrics& metrics, const bool draw_edge[4], const ColourbPremultiplied border_colors[4])
{
	RMLUI_ASSERT(border_colors);

	const int offset_vertices = (int)vertices.size();

	const bool draw_corner[4] = {
		draw_edge[TOP] || draw_edge[LEFT],
		draw_edge[TOP] || draw_edge[RIGHT],
		draw_edge[BOTTOM] || draw_edge[RIGHT],
		draw_edge[BOTTOM] || draw_edge[LEFT],
	};

	for (int corner = 0; corner < 4; corner++)
	{
		const Edge edge0 = Edge((corner + 3) % 4);
		const Edge edge1 = Edge(corner);

		if (draw_corner[corner])
		{
			DrawBorderCorner(Corner(corner), metrics.positions_outer[corner], metrics.positions_inner[corner],
				metrics.positions_outer_circle_center[corner], metrics.positions_inner_circle_center[corner], metrics.outer_radii[corner],
				metrics.inner_radii[corner], metrics.arc_points[corner], border_colors[edge0], border_colors[edge1]);
		}

		if (draw_edge[edge1])
		{
			RMLUI_ASSERTMSG(draw_corner[corner] && draw_corner[(corner + 1) % 4],
				"Border edges can only be drawn if both of its connected corners are drawn.");

			FillEdge(edge1 == LEFT ? offset_vertices : (int)vertices.size());
		}
	}
}

void GeometryBackgroundBorder::DrawBackgroundCorner(Corner corner, Vector2f pos_inner, Vector2f pos_circle_center, int num_points, Vector2f r,
	ColourbPremultiplied color)
{
	if (num_points == 0 || r.x <= 0 || r.y <= 0)
	{
		DrawPoint(pos_inner, color);
	}
	else
	{
		DrawArc(pos_circle_center, r, corner, color, color, num_points);
	}
}

void GeometryBackgroundBorder::DrawPoint(Vector2f pos, ColourbPremultiplied color)
{
	const int offset_vertices = (int)vertices.size();

	vertices.resize(offset_vertices + 1);

	vertices[offset_vertices].position = pos;
	vertices[offset_vertices].colour = color;
}

void GeometryBackgroundBorder::DrawArc(Vector2f pos_center, Vector2f r, Corner corner, ColourbPremultiplied color0, ColourbPremultiplied color1,
	int num_points)
{
	RMLUI_ASSERT(num_points >= 3 && r.x > 0 && r.y > 0);

	const int offset_vertices = (int)vertices.size();

	vertices.resize(offset_vertices + num_points);

	const ArcSample* samples = GetArcSamples(corner, num_points);
	const bool uniform = (color0 == color1);
	for (int i = 0; i < num_points; i++)
	{
		const ArcSample sample = samples ? samples[i] : SampleArc(corner, num_points, i);
		const ColourbPremultiplied color = uniform ? color0 : Math::RoundedLerp(sample.t, color0, color1);
		const Vector2f unit_vector = sample.direction;

		vertices[offset_vertices + i].position = unit_vector * r + pos_center;
		vertices[offset_vertices + i].colour = color;
	}
}

void GeometryBackgroundBorder::FillBackground(int index_start)
{
	const int num_added_vertices = (int)vertices.size() - index_start;
	const int offset_indices = (int)indices.size();

	const int num_triangles = (num_added_vertices - 2);

	indices.resize(offset_indices + 3 * num_triangles);

	for (int i = 0; i < num_triangles; i++)
	{
		indices[offset_indices + 3 * i] = index_start;
		indices[offset_indices + 3 * i + 1] = index_start + i + 2;
		indices[offset_indices + 3 * i + 2] = index_start + i + 1;
	}
}

void GeometryBackgroundBorder::DrawBorderCorner(Corner corner, Vector2f pos_outer, Vector2f pos_inner, Vector2f pos_outer_circle_center,
	Vector2f pos_inner_circle_center, float R, Vector2f r, int num_points, ColourbPremultiplied color0, ColourbPremultiplied color1)
{
	if (R == 0)
	{
		DrawPointPoint(pos_outer, pos_inner, color0, color1);
	}
	else if (r.x > 0 && r.y > 0)
	{
		DrawArcArc(pos_outer_circle_center, pos_inner_circle_center, R, r, corner, color0, color1, num_points);
	}
	else
	{
		DrawArcPoint(pos_outer_circle_center, pos_inner, R, corner, color0, color1, num_points);
	}
}

void GeometryBackgroundBorder::DrawPointPoint(Vector2f pos_outer, Vector2f pos_inner, ColourbPremultiplied color0, ColourbPremultiplied color1)
{
	const bool different_color = (color0 != color1);

	DrawPoint(pos_inner, color0);
	DrawPoint(pos_outer, color0);

	if (different_color)
	{
		DrawPoint(pos_inner, color1);
		DrawPoint(pos_outer, color1);
	}
}

void GeometryBackgroundBorder::DrawArcArc(Vector2f pos_outer_center, Vector2f pos_inner_center, float R, Vector2f r, Corner corner,
	ColourbPremultiplied color0, ColourbPremultiplied color1, int num_points)
{
	RMLUI_ASSERT(num_points >= 3 && R > 0 && r.x > 0 && r.y > 0);

	const int num_triangles = 2 * (num_points - 1);

	const int offset_vertices = (int)vertices.size();
	const int offset_indices = (int)indices.size();

	vertices.resize(offset_vertices + 2 * num_points);
	indices.resize(offset_indices + 3 * num_triangles);

	const ArcSample* samples = GetArcSamples(corner, num_points);
	const bool uniform = (color0 == color1);
	for (int i = 0; i < num_points; i++)
	{
		const ArcSample sample = samples ? samples[i] : SampleArc(corner, num_points, i);
		const ColourbPremultiplied color = uniform ? color0 : Math::RoundedLerp(sample.t, color0, color1);
		const Vector2f unit_vector = sample.direction;

		vertices[offset_vertices + 2 * i].position = unit_vector * r + pos_inner_center;
		vertices[offset_vertices + 2 * i].colour = color;
		vertices[offset_vertices + 2 * i + 1].position = unit_vector * R + pos_outer_center;
		vertices[offset_vertices + 2 * i + 1].colour = color;
	}

	for (int i = 0; i < num_triangles; i += 2)
	{
		indices[offset_indices + 3 * i + 0] = offset_vertices + i + 0;
		indices[offset_indices + 3 * i + 1] = offset_vertices + i + 2;
		indices[offset_indices + 3 * i + 2] = offset_vertices + i + 1;

		indices[offset_indices + 3 * i + 3] = offset_vertices + i + 1;
		indices[offset_indices + 3 * i + 4] = offset_vertices + i + 2;
		indices[offset_indices + 3 * i + 5] = offset_vertices + i + 3;
	}
}

void GeometryBackgroundBorder::DrawArcPoint(Vector2f pos_center, Vector2f pos_inner, float R, Corner corner, ColourbPremultiplied color0,
	ColourbPremultiplied color1, int num_points)
{
	RMLUI_ASSERT(R > 0 && num_points >= 3);

	const int offset_vertices = (int)vertices.size();
	// Generate the vertices. We could also split the arc mid-way to create a sharp color transition.
	DrawPoint(pos_inner, color0);
	DrawArc(pos_center, Vector2f(R), corner, color0, color1, num_points);
	DrawPoint(pos_inner, color1);

	RMLUI_ASSERT((int)vertices.size() - offset_vertices == num_points + 2);

	// Swap the last two vertices such that the outer edge vertex is last, see the comment for the border drawing functions. Their colors should
	// already be the same.
	const int last_vertex = (int)vertices.size() - 1;
	std::swap(vertices[last_vertex - 1].position, vertices[last_vertex].position);

	// Generate the indices
	const int num_triangles = (num_points - 1);

	const int i_vertex_inner0 = offset_vertices;
	const int i_vertex_inner1 = last_vertex - 1;

	const int offset_indices = (int)indices.size();
	indices.resize(offset_indices + 3 * num_triangles);

	for (int i = 0; i < num_triangles; i++)
	{
		indices[offset_indices + 3 * i + 0] = (i > num_triangles / 2 ? i_vertex_inner1 : i_vertex_inner0);
		indices[offset_indices + 3 * i + 1] = offset_vertices + i + 2;
		indices[offset_indices + 3 * i + 2] = offset_vertices + i + 1;
	}

	// Since we swapped the last two vertices we also need to change the last triangle.
	indices[offset_indices + 3 * (num_triangles - 1) + 1] = last_vertex;
}

void GeometryBackgroundBorder::FillEdge(int index_next_corner)
{
	const int offset_indices = (int)indices.size();
	const int num_vertices = (int)vertices.size();
	RMLUI_ASSERT(num_vertices >= 2);

	indices.resize(offset_indices + 6);

	indices[offset_indices + 0] = num_vertices - 2;
	indices[offset_indices + 1] = index_next_corner;
	indices[offset_indices + 2] = num_vertices - 1;

	indices[offset_indices + 3] = num_vertices - 1;
	indices[offset_indices + 4] = index_next_corner;
	indices[offset_indices + 5] = index_next_corner + 1;
}

} // namespace Rml
