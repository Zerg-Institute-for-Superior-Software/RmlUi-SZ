#include "RmlUi_Renderer_TGA.h"
#include <cassert>
#include <cstddef>
#include <cstdint>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	Rml::Vector2i dims(0, 0);
	Rml::Vector<Rml::byte> rgba;

	// Cap max decoded dimension to 4096x4096 (64 MiB) to keep fuzzing well within RSS limits.
	if (Rml::Backend::DecodeTGA(Rml::Span<const Rml::byte>(data, size), dims, rgba, 4096))
	{
		const size_t expected = static_cast<size_t>(dims.x) * static_cast<size_t>(dims.y) * 4u;
		if (dims.x <= 0 || dims.y <= 0 || rgba.size() != expected)
			std::abort();

		// Spot-check premultiplied alpha invariant (R, G, B <= A) across sampled pixels.
		const size_t step = rgba.size() > 4096 ? (rgba.size() / 1024) & ~size_t(3) : 4u;
		for (size_t i = 0; i + 3 < rgba.size(); i += (step ? step : 4u))
		{
			const Rml::byte a = rgba[i + 3];
			if (rgba[i + 0] > a || rgba[i + 1] > a || rgba[i + 2] > a)
				std::abort();
		}
	}

	return 0;
}
