// trackstart: a movie in which Mario starts the BitFS track platform.
//
//   trackstart <libsm64> <movie.m64> <out.m64> [--at <frame>]...
//
// <movie.m64> crosses the track platform on its way to the pyramids without starting it
// (movies/bitfs-pyramid-jp.m64). The tool finds the frame the movie enters BitFS (the
// LevelTransitions script) and runs the BitFsStartTrackPlatform script from it: Mario
// walks one circle on the platform, which starts under him, and then takes the movie's
// route again, the movie's own inputs a fixed number of frames later from its slide kick
// toward the pyramids on. Prints what each part of the script did, and writes <out.m64>.
//
// Then it plays <out.m64> from power-on and compares it with the movie (the MarioTrace
// script on both): Mario's place, speed, action and facing at every frame from the slide
// kick on, the output's frame against the movie's frame that many frames earlier. It
// prints the largest distance and, for each --at <frame> of the movie (a stage's
// startFrame, say), both Marios at that frame.
//
// Exit 0 when the output was written and its platform is moving, 1 when the script found
// no way, 2 on usage or load errors.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

#include <BitFsStartTrackPlatform.hpp>
#include <LevelTransitions.hpp>
#include <LibSm64.hpp>
#include <MarioTrace.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/M64.hpp>

namespace fs = std::filesystem;

namespace
{
	constexpr int16_t LevelBitfs = 19; // the decomp's LEVEL_BITFS

	int64_t LastFrame(const M64& movie)
	{
		return movie.frames.empty() ? 0 : int64_t(movie.frames.rbegin()->first) + 1;
	}

	float Distance(const MarioTrace::Sample& a, const MarioTrace::Sample& b)
	{
		const float dx = a.pos[0] - b.pos[0];
		const float dy = a.pos[1] - b.pos[1];
		const float dz = a.pos[2] - b.pos[2];
		return std::sqrt(dx * dx + dy * dy + dz * dz);
	}

	void PrintSample(const char* which, const MarioTrace::Sample& s)
	{
		std::printf("  %s frame %lld: pos (%.3f, %.3f, %.3f) speed %.3f action 0x%08X facing %d, the pyramid's normal (%.4f, %.4f, %.4f)\n", which, (long long)s.frame,
			s.pos[0], s.pos[1], s.pos[2], s.forwardVel, unsigned(s.action), int(s.faceYaw), s.pyramidNormal[0], s.pyramidNormal[1], s.pyramidNormal[2]);
	}
}

int main(int argc, char** argv)
{
	if (argc < 4)
	{
		std::fprintf(stderr, "usage: trackstart <libsm64> <movie.m64> <out.m64> [--at <frame>]...\n");
		return 2;
	}
	fs::path dll = argv[1];
	fs::path moviePath = argv[2];
	fs::path outPath = argv[3];
	std::vector<int64_t> at;
	for (int i = 4; i < argc; i++)
	{
		std::string arg = argv[i];
		if (arg == "--at" && i + 1 < argc)
			at.push_back(std::stoll(argv[++i]));
		else
		{
			std::fprintf(stderr, "unknown option %s\n", argv[i]);
			return 2;
		}
	}

	try
	{
		LibSm64Config config;
		config.dllPath = dll;
		if (!LibSm64::VersionFromPath(dll, config.countryCode))
		{
			config.countryCode = CountryCode::SUPER_MARIO_64_J;
			std::printf("note: %s does not say which game it is; taking it for the jp game\n", dll.string().c_str());
		}
		config.saveMode = LibSm64SaveMode::Dirty;
		LibSm64 game(config);

		M64 movie(moviePath);
		if (!movie.load() || movie.frames.empty())
		{
			std::fprintf(stderr, "error: could not load movie %s\n", moviePath.string().c_str());
			return 2;
		}
		const int64_t lastFrame = LastFrame(movie);

		int64_t levelFrame = -1;
		auto transitions = TopLevelScriptBuilder<LevelTransitions>::Build(movie).ImportResource(&game).Run(lastFrame);
		for (const LevelTransitions::Transition& t : transitions.transitions)
			if (t.level == LevelBitfs && levelFrame < 0)
				levelFrame = t.frame;
		if (levelFrame < 0)
		{
			std::fprintf(stderr, "error: %s never enters BitFS\n", moviePath.string().c_str());
			return 1;
		}
		std::printf("%s: %lld inputs, in BitFS from frame %lld\n", moviePath.string().c_str(), (long long)lastFrame, (long long)levelFrame);

		auto status = TopLevelScriptBuilder<BitFsStartTrackPlatform>::Build(movie).ImportResource(&game).Run(levelFrame, lastFrame, outPath);
		for (const std::string& line : status.log)
			std::printf("  %s\n", line.c_str());
		if (!status.asserted)
		{
			std::fprintf(stderr, "error: no movie written\n");
			return 1;
		}
		std::printf("wrote %s: %lld inputs; the platform is moving from frame %lld\n", outPath.string().c_str(), (long long)status.frames, (long long)status.startedFrame);

		// The output against the movie, from the slide kick on.
		M64 out(outPath);
		if (!out.load())
		{
			std::fprintf(stderr, "error: could not read back %s\n", outPath.string().c_str());
			return 2;
		}
		const int64_t first = status.sourceSlideKickFrame;
		auto source = TopLevelScriptBuilder<MarioTrace>::Build(movie).ImportResource(&game).Run(first, lastFrame);
		auto result = TopLevelScriptBuilder<MarioTrace>::Build(out).ImportResource(&game).Run(first, LastFrame(out));
		// The script waits a frame where Mario falls behind, so the frames between the two
		// grow from the slide kick's to the end's; each frame of the movie is matched with
		// the output's frame nearest it among those.
		const int64_t firstShift = status.slideKickFrame - status.sourceSlideKickFrame;
		float worst = 0;
		int64_t worstFrame = first;
		std::vector<int64_t> shiftAt(source.samples.size(), firstShift);
		int64_t shift = firstShift;
		for (size_t k = 0; k < source.samples.size(); k++)
		{
			float best = -1;
			for (int64_t candidate = shift; candidate <= status.shift; candidate++)
			{
				const size_t index = k + size_t(candidate);
				if (index >= result.samples.size())
					break;
				const float distance = Distance(source.samples[k], result.samples[index]);
				if (best < 0 || distance < best)
				{
					best = distance;
					shift = candidate;
				}
				else
					break;
			}
			shiftAt[k] = shift;
			if (best > worst)
			{
				worst = best;
				worstFrame = first + int64_t(k);
			}
		}
		std::printf("from the slide kick on (the movie's frame %lld), the output is %lld to %lld frames behind the movie; the furthest its Mario is from the movie's is %.3f units, at the movie's frame %lld\n",
			(long long)first, (long long)firstShift, (long long)status.shift, worst, (long long)worstFrame);
		for (int64_t frame : at)
		{
			if (frame < first || frame > lastFrame)
			{
				std::printf("--at %lld is outside the frames compared (%lld to %lld)\n", (long long)frame, (long long)first, (long long)lastFrame);
				continue;
			}
			const size_t k = size_t(frame - first);
			std::printf("the movie's frame %lld is the output's frame %lld:\n", (long long)frame, (long long)(frame + shiftAt[k]));
			PrintSample("movie ", source.samples[k]);
			PrintSample("output", result.samples[k + size_t(shiftAt[k])]);
		}
		return 0;
	}
	catch (const std::exception& e)
	{
		std::fprintf(stderr, "error: %s\n", e.what());
		return 2;
	}
}
