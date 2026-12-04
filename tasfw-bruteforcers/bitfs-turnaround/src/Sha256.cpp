#include "Sha256.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace
{
	constexpr std::array<uint32_t, 64> RoundConstants = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
		0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
		0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
		0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
	};

	constexpr uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

	class Sha256
	{
	public:
		void Update(const unsigned char* data, size_t size)
		{
			_length += size;
			if (_buffered > 0)
			{
				size_t take = std::min(size, sizeof(_buffer) - _buffered);
				std::memcpy(_buffer + _buffered, data, take);
				_buffered += take;
				data += take;
				size -= take;
				if (_buffered < sizeof(_buffer))
					return;
				Block(_buffer);
				_buffered = 0;
			}
			for (; size >= sizeof(_buffer); data += sizeof(_buffer), size -= sizeof(_buffer))
				Block(data);
			std::memcpy(_buffer, data, size);
			_buffered = size;
		}

		std::string HexDigest()
		{
			// The message, a 1 bit, zeros up to 8 bytes short of a block's end, and the
			// message's length in bits, big-endian.
			const uint64_t bits = _length * 8;
			const unsigned char pad[64] = { 0x80 };
			Update(pad, (_buffered < 56 ? 56 : 120) - _buffered);
			unsigned char length[8];
			for (int i = 0; i < 8; i++)
				length[i] = static_cast<unsigned char>(bits >> (56 - 8 * i));
			Update(length, sizeof(length));

			char hex[65];
			for (int i = 0; i < 8; i++)
				std::snprintf(hex + 8 * i, 9, "%08x", unsigned(_state[size_t(i)]));
			return std::string(hex, 64);
		}

	private:
		void Block(const unsigned char* p)
		{
			uint32_t w[64];
			for (int i = 0; i < 16; i++)
				w[i] = uint32_t(p[4 * i]) << 24 | uint32_t(p[4 * i + 1]) << 16 | uint32_t(p[4 * i + 2]) << 8 | uint32_t(p[4 * i + 3]);
			for (int i = 16; i < 64; i++)
			{
				const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
				const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
				w[i] = w[i - 16] + s0 + w[i - 7] + s1;
			}

			uint32_t a = _state[0], b = _state[1], c = _state[2], d = _state[3];
			uint32_t e = _state[4], f = _state[5], g = _state[6], h = _state[7];
			for (int i = 0; i < 64; i++)
			{
				const uint32_t t1 = h + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + RoundConstants[size_t(i)] + w[i];
				const uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
				h = g;
				g = f;
				f = e;
				e = d + t1;
				d = c;
				c = b;
				b = a;
				a = t1 + t2;
			}
			_state[0] += a;
			_state[1] += b;
			_state[2] += c;
			_state[3] += d;
			_state[4] += e;
			_state[5] += f;
			_state[6] += g;
			_state[7] += h;
		}

		std::array<uint32_t, 8> _state = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
		unsigned char _buffer[64] = {};
		size_t _buffered = 0;
		uint64_t _length = 0; // bytes
	};
}

std::string Sha256Hex(std::string_view bytes)
{
	Sha256 hash;
	hash.Update(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size());
	return hash.HexDigest();
}

std::string Sha256File(const std::filesystem::path& file)
{
	std::ifstream stream(file, std::ios::binary);
	if (!stream)
		throw std::runtime_error("cannot read " + file.string());
	Sha256 hash;
	std::vector<char> chunk(size_t(1) << 20);
	while (stream)
	{
		stream.read(chunk.data(), std::streamsize(chunk.size()));
		const std::streamsize got = stream.gcount();
		if (got > 0)
			hash.Update(reinterpret_cast<const unsigned char*>(chunk.data()), size_t(got));
	}
	if (stream.bad())
		throw std::runtime_error("cannot read " + file.string());
	return hash.HexDigest();
}
