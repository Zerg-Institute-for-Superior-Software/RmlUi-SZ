#pragma once

#include <RmlUi/Core/Log.h>
#include <RmlUi/Core/Span.h>
#include <RmlUi/Core/Types.h>
#include <cstdint>

namespace Rml {
namespace Backend {

/// Decodes an uncompressed 24-bit or 32-bit true-color TGA image into premultiplied RGBA8 pixels.
/// Performs strict header, dimension, integer-overflow, and buffer-bounds validation.
inline bool DecodeTGA(Span<const byte> buffer, Vector2i& out_dimensions, Vector<byte>& out_rgba, int max_dimension = 16384)
{
	constexpr size_t kTgaHeaderSize = 18;
	if (buffer.size() < kTgaHeaderSize)
		return false;

	const byte* raw = buffer.data();
	const uint8_t id_length = raw[0];
	const uint8_t colour_map_type = raw[1];
	const uint8_t data_type = raw[2];
	const uint16_t width = uint16_t(raw[12]) | (uint16_t(raw[13]) << 8);
	const uint16_t height = uint16_t(raw[14]) | (uint16_t(raw[15]) << 8);
	const uint8_t bits_per_pixel = raw[16];
	const uint8_t image_descriptor = raw[17];

	if (colour_map_type != 0 || data_type != 2)
		return false;

	if (bits_per_pixel != 24 && bits_per_pixel != 32)
		return false;

	if (width == 0 || height == 0 || int(width) > max_dimension || int(height) > max_dimension)
		return false;

	const size_t color_mode = size_t(bits_per_pixel / 8);
	const size_t pixel_offset = kTgaHeaderSize + size_t(id_length);
	if (pixel_offset > buffer.size())
		return false;

	const uint64_t pixel_count = uint64_t(width) * uint64_t(height);
	const uint64_t required_src_bytes = pixel_count * uint64_t(color_mode);
	const uint64_t required_dst_bytes = pixel_count * 4u;
	if (required_src_bytes > uint64_t(buffer.size() - pixel_offset))
		return false;

	constexpr uint64_t kMaxOutputBytes = 256ull * 1024ull * 1024ull;
	if (required_dst_bytes == 0 || required_dst_bytes > kMaxOutputBytes)
		return false;

	out_rgba.resize(size_t(required_dst_bytes));
	const byte* image_src = raw + pixel_offset;
	byte* image_dest = out_rgba.data();
	const bool top_to_bottom_order = ((image_descriptor & 32u) != 0);

	// Targa is BGR(A); convert to premultiplied RGBA with nearest-byte rounding and optional vertical flip.
	for (size_t y = 0; y < size_t(height); ++y)
	{
		size_t read_index = y * size_t(width) * color_mode;
		size_t write_index = (top_to_bottom_order ? y : (size_t(height) - y - 1)) * size_t(width) * 4u;

		for (size_t x = 0; x < size_t(width); ++x)
		{
			const byte b = image_src[read_index + 0];
			const byte g = image_src[read_index + 1];
			const byte r = image_src[read_index + 2];

			if (color_mode == 4)
			{
				const byte alpha = image_src[read_index + 3];
				image_dest[write_index + 0] = byte((unsigned(r) * unsigned(alpha) + 127u) / 255u);
				image_dest[write_index + 1] = byte((unsigned(g) * unsigned(alpha) + 127u) / 255u);
				image_dest[write_index + 2] = byte((unsigned(b) * unsigned(alpha) + 127u) / 255u);
				image_dest[write_index + 3] = alpha;
			}
			else
			{
				image_dest[write_index + 0] = r;
				image_dest[write_index + 1] = g;
				image_dest[write_index + 2] = b;
				image_dest[write_index + 3] = 255;
			}

			write_index += 4;
			read_index += color_mode;
		}
	}

	out_dimensions.x = int(width);
	out_dimensions.y = int(height);
	return true;
}

} // namespace Backend
} // namespace Rml
