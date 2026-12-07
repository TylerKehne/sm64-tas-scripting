#pragma once
#include <LibSm64.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/M64.hpp>
#include <tasfw/testing/Env.hpp>

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <string>

// Shared by the libsm64 tests (test_libsm64_*.cpp). They run against the real game DLL, and
// only when the environment names a DLL and a movie (scripts/test.ps1 sets these from res/
// when present):
//   TASFW_LIBSM64 = path to sm64_jp_N.dll or sm64_us_N.dll     TASFW_M64 = path to the source movie
//   TASFW_FRAME   = frame inside a level (default 3330)
// A test that needs a second copy of the game (the parity harness, test_libsm64_parity.cpp)
// derives it from the DLL's name, sm64_jp_0.dll -> sm64_jp_1.dll, as the perf suite's thread
// scaling does, and skips when the copy is not there.
namespace tasfw::tests
{
	using tasfw::testing::Env;

	inline bool HaveDll()
	{
		return !Env("TASFW_LIBSM64").empty() && !Env("TASFW_M64").empty();
	}

	// The DLL copy with the given trailing index, beside the one TASFW_LIBSM64 names.
	inline std::filesystem::path DllCopyPath(int index)
	{
		const std::filesystem::path base = Env("TASFW_LIBSM64");
		std::string stem = base.stem().string();
		while (!stem.empty() && std::isdigit(static_cast<unsigned char>(stem.back())))
			stem.pop_back();
		return base.parent_path() / (stem + std::to_string(index) + base.extension().string());
	}

	inline bool HaveDllCopy(int index)
	{
		return HaveDll() && std::filesystem::exists(DllCopyPath(index));
	}

	// The DLL the environment names, in the given save mode, declared to be the game its file
	// name says (res/sm64_jp_0.dll, res/sm64_us_0.dll; JP when the name says nothing). The
	// smoke test checks the movie against it (LibSm64::CheckMovie).
	inline LibSm64Config DllConfig(LibSm64SaveMode mode)
	{
		LibSm64Config config;
		config.dllPath = Env("TASFW_LIBSM64");
		if (!LibSm64::VersionFromPath(config.dllPath, config.countryCode))
			config.countryCode = CountryCode::SUPER_MARIO_64_J;
		config.saveMode = mode;
		return config;
	}

	// The track movie beside the tests' own movie: movies/bitfs-pyramid-track-jp.m64, the
	// pyramid movie with the track platform started (ROADMAP 4.28). Empty when the tests run
	// on another movie, or the file is not there.
	inline std::filesystem::path TrackMovie()
	{
		const std::filesystem::path own = Env("TASFW_M64");
		const std::filesystem::path track = own.parent_path() / "bitfs-pyramid-track-jp.m64";
		return own.filename() == "bitfs-pyramid-jp.m64" && std::filesystem::exists(track) ? track : std::filesystem::path();
	}

	// The frame the tests play the movie to: TASFW_FRAME, or 3330, which is inside the level in
	// the committed movie.
	inline int64_t TestFrame()
	{
		std::string frame = Env("TASFW_FRAME");
		return frame.empty() ? 3330 : std::stoll(frame);
	}

	// A test's own loop to a frame, for the tests whose subject is the resource's savestates:
	// they drive the resource directly instead of through a script (AGENTS.md, hard rule 9).
	inline void PlayFrames(LibSm64& resource, const M64& m64, int64_t frames)
	{
		for (int64_t f = 0; f < frames; f++)
		{
			auto inputs = m64.frames.find(uint64_t(resource.getCurrentFrame()));
			resource.setInputs(inputs != m64.frames.end() ? inputs->second : Inputs());
			resource.FrameAdvance();
		}
	}
}
