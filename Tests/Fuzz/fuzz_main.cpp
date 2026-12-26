/*
 * Standalone deterministic corpus + structure-aware mutation driver for
 * libFuzzer-compatible harnesses (LLVMFuzzerTestOneInput).
 *
 * Used when RMLUI_FUZZERS_LIBFUZZER=OFF (MSVC, GCC, AppleClang, and PR CI smoke).
 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

namespace {

struct FuzzSeed {
	std::string path;
	std::vector<uint8_t> data;
};

uint64_t RngNext(uint64_t& state)
{
	uint64_t x = state;
	x ^= x >> 12;
	x ^= x << 25;
	x ^= x >> 27;
	state = x;
	return x * UINT64_C(2685821657736338717);
}

bool LoadSeedFile(const std::filesystem::path& p, std::vector<FuzzSeed>& corpus)
{
	std::ifstream file(p, std::ios::binary | std::ios::ate);
	if (!file)
	{
		std::fprintf(stderr, "fuzz_main: failed to open '%s'\n", p.string().c_str());
		return false;
	}
	const std::streamsize sz = file.tellg();
	if (sz < 0)
		return false;
	file.seekg(0, std::ios::beg);

	FuzzSeed seed;
	seed.path = p.string();
	seed.data.resize(static_cast<size_t>(sz));
	if (sz > 0 && !file.read(reinterpret_cast<char*>(seed.data.data()), sz))
		return false;

	corpus.push_back(std::move(seed));
	return true;
}

void LoadPath(const std::filesystem::path& p, std::vector<FuzzSeed>& corpus)
{
	std::error_code ec;
	if (std::filesystem::is_directory(p, ec))
	{
		std::vector<std::filesystem::path> entries;
		for (const auto& entry : std::filesystem::directory_iterator(p, ec))
		{
			if (entry.is_regular_file(ec))
			{
				const std::string fname = entry.path().filename().string();
				if (!fname.empty() && fname[0] != '.')
					entries.push_back(entry.path());
			}
		}
		std::sort(entries.begin(), entries.end());
		for (const auto& file_path : entries)
			LoadSeedFile(file_path, corpus);
	}
	else if (std::filesystem::is_regular_file(p, ec))
	{
		LoadSeedFile(p, corpus);
	}
}

void MutateBuffer(std::vector<uint8_t>& buf, size_t max_len, const std::vector<FuzzSeed>& corpus, uint64_t& rng)
{
	static constexpr const char* kTokens[] = {
		"<div ", "</div>", "style=\"", "var(--a)", "@keyframes ", "data-if=\"", "calc(", "<!--", "-->", "&amp;", "rgba(", ":nth-child(2n+1)",
		"\xC3\xA9", "\xF0\x9F\x98\x80", "\xFF\xFE", "../", "http://",
	};

	const uint64_t op = RngNext(rng) % 8;
	if (buf.empty())
	{
		const size_t n = static_cast<size_t>(RngNext(rng) % std::min<size_t>(max_len, 32)) + 1;
		buf.resize(n);
		for (size_t i = 0; i < n; ++i)
			buf[i] = static_cast<uint8_t>(RngNext(rng));
		return;
	}

	switch (op)
	{
	case 0: // Flip random bit
	{
		const size_t idx = static_cast<size_t>(RngNext(rng) % buf.size());
		buf[idx] ^= static_cast<uint8_t>(1u << (RngNext(rng) & 7u));
		break;
	}
	case 1: // Overwrite random byte
	{
		const size_t idx = static_cast<size_t>(RngNext(rng) % buf.size());
		buf[idx] = static_cast<uint8_t>(RngNext(rng));
		break;
	}
	case 2: // Erase slice
	{
		const size_t pos = static_cast<size_t>(RngNext(rng) % buf.size());
		const size_t count = static_cast<size_t>(RngNext(rng) % std::min<size_t>(buf.size() - pos, 16)) + 1;
		buf.erase(buf.begin() + static_cast<std::ptrdiff_t>(pos), buf.begin() + static_cast<std::ptrdiff_t>(pos + count));
		break;
	}
	case 3: // Insert random bytes
	{
		if (buf.size() < max_len)
		{
			const size_t pos = static_cast<size_t>(RngNext(rng) % (buf.size() + 1));
			const size_t room = max_len - buf.size();
			const size_t count = static_cast<size_t>(RngNext(rng) % std::min<size_t>(room, 16)) + 1;
			std::vector<uint8_t> ins(count);
			for (size_t i = 0; i < count; ++i)
				ins[i] = static_cast<uint8_t>(RngNext(rng));
			buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(pos), ins.begin(), ins.end());
		}
		break;
	}
	case 4: // Duplicate chunk
	{
		if (buf.size() < max_len)
		{
			const size_t src = static_cast<size_t>(RngNext(rng) % buf.size());
			const size_t max_chunk = std::min<size_t>({buf.size() - src, max_len - buf.size(), 32});
			if (max_chunk > 0)
			{
				const size_t len = static_cast<size_t>(RngNext(rng) % max_chunk) + 1;
				const size_t dst = static_cast<size_t>(RngNext(rng) % (buf.size() + 1));
				std::vector<uint8_t> chunk(buf.begin() + static_cast<std::ptrdiff_t>(src), buf.begin() + static_cast<std::ptrdiff_t>(src + len));
				buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(dst), chunk.begin(), chunk.end());
			}
		}
		break;
	}
	case 5: // Inject dictionary token
	{
		const char* tok = kTokens[RngNext(rng) % (sizeof(kTokens) / sizeof(kTokens[0]))];
		const size_t tok_len = std::strlen(tok);
		if (buf.size() + tok_len <= max_len)
		{
			const size_t pos = static_cast<size_t>(RngNext(rng) % (buf.size() + 1));
			buf.insert(buf.begin() + static_cast<std::ptrdiff_t>(pos), reinterpret_cast<const uint8_t*>(tok),
				reinterpret_cast<const uint8_t*>(tok) + tok_len);
		}
		break;
	}
	case 6: // Cross-over splice from another seed
	{
		if (!corpus.empty())
		{
			const FuzzSeed& other = corpus[static_cast<size_t>(RngNext(rng) % corpus.size())];
			if (!other.data.empty())
			{
				const size_t split_a = static_cast<size_t>(RngNext(rng) % (buf.size() + 1));
				const size_t split_b = static_cast<size_t>(RngNext(rng) % other.data.size());
				buf.resize(split_a);
				const size_t append_len = std::min<size_t>(other.data.size() - split_b, max_len - buf.size());
				buf.insert(buf.end(), other.data.begin() + static_cast<std::ptrdiff_t>(split_b),
					other.data.begin() + static_cast<std::ptrdiff_t>(split_b + append_len));
			}
		}
		break;
	}
	default: // Truncate at random point
	{
		buf.resize(static_cast<size_t>(RngNext(rng) % buf.size()));
		break;
	}
	}
}

} // namespace

int main(int argc, char** argv)
{
	uint64_t seed_val = UINT64_C(0x524D4C5549535A01);
	size_t mutations = 0;
	std::vector<std::string> inputs;

	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--mutations") == 0 && i + 1 < argc)
		{
			mutations = static_cast<size_t>(std::strtoull(argv[++i], nullptr, 10));
		}
		else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc)
		{
			seed_val = static_cast<uint64_t>(std::strtoull(argv[++i], nullptr, 10));
			if (seed_val == 0)
				seed_val = 1;
		}
		else
		{
			inputs.emplace_back(argv[i]);
		}
	}

	std::vector<FuzzSeed> corpus;
	for (const std::string& path : inputs)
		LoadPath(path, corpus);

	// Always exercise empty and single-byte edge inputs.
	const uint8_t empty_byte = 0;
	LLVMFuzzerTestOneInput(&empty_byte, 0);
	LLVMFuzzerTestOneInput(&empty_byte, 1);

	for (const FuzzSeed& seed : corpus)
	{
		const uint8_t* ptr = seed.data.empty() ? &empty_byte : seed.data.data();
		LLVMFuzzerTestOneInput(ptr, seed.data.size());
	}

	constexpr size_t kMaxMutatedLen = 4096;
	std::vector<uint8_t> work;
	for (size_t iter = 0; iter < mutations; ++iter)
	{
		if (!corpus.empty())
			work = corpus[static_cast<size_t>(RngNext(seed_val) % corpus.size())].data;
		else
			work.clear();

		const size_t steps = static_cast<size_t>(RngNext(seed_val) % 4) + 1;
		for (size_t s = 0; s < steps; ++s)
			MutateBuffer(work, kMaxMutatedLen, corpus, seed_val);

		const uint8_t* ptr = work.empty() ? &empty_byte : work.data();
		LLVMFuzzerTestOneInput(ptr, work.size());
	}

	std::printf("fuzz_main: executed %zu seeds + %zu mutations cleanly\n", corpus.size(), mutations);
	return 0;
}
