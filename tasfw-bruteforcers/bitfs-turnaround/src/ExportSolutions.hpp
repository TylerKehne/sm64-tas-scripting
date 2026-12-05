#pragma once
#include <bit>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <BitfsScEndingPushes.hpp>
#include <Sm64Resource.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/Script.hpp>
#include <sm64/ObjectFields.hpp>
#include <sm64/Types.hpp>

#include "SolutionSet.hpp"

// Replays each diff from `startFrame` in a sandbox and writes the resulting movie, named by
// index, the pyramid normal and Mario's speed at the end of the diff.
class ExportSolutions : public TopLevelScript<Sm64Resource>
{
public:
	ExportSolutions(int64_t startFrame, const std::vector<M64Diff>& diffs, std::filesystem::path directory)
		: _startFrame(startFrame), _diffs(diffs), _directory(std::move(directory)) {}

	bool validation() override { return true; }

	bool execution() override
	{
		MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
		Object* objectPool = (Object*)(ReadState("gObjectPool"));
		Object* pyramid = &objectPool[84]; // level-specific index; AGENTS.md, known problems

		LongLoad(_startFrame);

		int index = 0;
		for (const M64Diff& diff : _diffs)
		{
			ExecuteAdhoc([&]()
				{
					Apply(diff);

					char name[192];
					std::snprintf(name, sizeof name, "%04d_%f_%f_%f_%f_%f.m64", index,
						pyramid->oTiltingPyramidNormalX, pyramid->oTiltingPyramidNormalY, pyramid->oTiltingPyramidNormalZ,
						marioState->forwardVel, marioState->vel[1]);
					ExportM64(_directory / name);
					return true;
				});
			index++;
		}
		return true;
	}

	bool assertion() override { return true; }

private:
	int64_t _startFrame;
	const std::vector<M64Diff>& _diffs;
	std::filesystem::path _directory;
};

// A squish cancel's row back to its movie (docs/solutions-database.md, "Getting a row's
// movie"). Replays the row's inputs from `startFrame` and compares the state at their end
// with the one the row records, bit for bit: the frame (`squishFrame`, the frame before the
// squish), Mario's position, speed, vertical speed and facing, and the normal of the
// pyramid in slot `pyramid`. Writes the movie only when every one is the same.
class ExportRow : public TopLevelScript<Sm64Resource>
{
public:
	class CustomScriptStatus
	{
	public:
		// What kept the movie from being written, a line each: a value that differs, one the
		// row does not have, or a failed write. Empty when the movie was written.
		std::vector<std::string> problems;
	};
	CustomScriptStatus CustomStatus = CustomScriptStatus();

	ExportRow(int64_t startFrame, const SolutionRecord& row, int pyramid, std::filesystem::path out)
		: _startFrame(startFrame), _row(row), _pyramid(pyramid), _out(std::move(out)) {}

	bool validation() override { return true; }

	bool execution() override
	{
		MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
		Object* pyramid = &((Object*)(ReadState("gObjectPool")))[_pyramid];

		LongLoad(_startFrame);
		Apply(_row.m64Diff);

		CompareWhole("squishFrame", int64_t(GetCurrentFrame()));
		CompareFloat("marioX", marioState->pos[0]);
		CompareFloat("marioY", marioState->pos[1]);
		CompareFloat("marioZ", marioState->pos[2]);
		CompareFloat("fSpd", marioState->forwardVel);
		CompareFloat("ySpeed", marioState->vel[1]);
		CompareWhole("faceYaw", marioState->faceAngle[1]);
		CompareFloat("pyraNormX", pyramid->oTiltingPyramidNormalX);
		CompareFloat("pyraNormY", pyramid->oTiltingPyramidNormalY);
		CompareFloat("pyraNormZ", pyramid->oTiltingPyramidNormalZ);

		if (CustomStatus.problems.empty() && !ExportM64(_out))
			CustomStatus.problems.push_back("the movie could not be written to " + _out.string());
		return true;
	}

	bool assertion() override { return true; }

private:
	int64_t _startFrame;
	const SolutionRecord& _row;
	int _pyramid;
	std::filesystem::path _out;

	// The comparisons: the row's value of `name` against the game's, a line in `problems`
	// when they differ or the row has none. A float is the same when the row's number is
	// exactly a float and that float has the game's bits.
	const double* Recorded(const char* name)
	{
		auto found = _row.metrics.find(name);
		if (found != _row.metrics.end())
			return &found->second;
		CustomStatus.problems.push_back(std::string(name) + ": the row has none");
		return nullptr;
	}

	void CompareFloat(const char* name, float game)
	{
		const double* row = Recorded(name);
		if (!row)
			return;
		const float recorded = float(*row);
		if (double(recorded) == *row && std::bit_cast<uint32_t>(recorded) == std::bit_cast<uint32_t>(game))
			return;
		char line[192];
		std::snprintf(line, sizeof(line), "%s: the row has %.9g, the game %.9g", name, *row, double(game));
		CustomStatus.problems.push_back(line);
	}

	void CompareWhole(const char* name, int64_t game)
	{
		const double* row = Recorded(name);
		if (!row || *row == double(game))
			return;
		char line[192];
		std::snprintf(line, sizeof(line), "%s: the row has %.17g, the game %lld", name, *row, (long long)game);
		CustomStatus.problems.push_back(line);
	}
};

// The bully pushes that cancel each solution's squish (ROADMAP 4.31; docs/solutions-
// database.md, "The bully pushes are stored"). Replays each diff from `startFrame` in a
// sandbox and reads the export's probe (BitfsScEndingPushes) on the frame it ends on, the
// frame before the squish, where the probe plays every placement of the bully. Keeps how
// many placements were played, which was the first whose push cancels the squish, and
// every push that does.
class ExportPushes : public TopLevelScript<Sm64Resource, BitfsScEndingPushes>
{
public:
	struct Solution
	{
		int64_t frame = -1;      // the frame the diff ends on
		bool onPlatform = false; // the pyramid was Mario's platform there, so nothing was played
		int placementsPlayed = 0;
		int firstCancel = -1;    // the first placement, in CatchPlacements' order, whose push cancels the squish; -1 for none
		std::vector<BitfsScEndingPushes::Push> cancels; // every push that cancels it, in that order
	};
	class CustomScriptStatus
	{
	public:
		std::vector<Solution> solutions; // one for each diff, in their order
	};
	CustomScriptStatus CustomStatus = CustomScriptStatus();

	ExportPushes(int64_t startFrame, const std::vector<const M64Diff*>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

	bool validation() override { return true; }

	bool execution() override
	{
		LongLoad(_startFrame);
		Save(); // every replay below returns here by a load, not by playing the movie again
		CustomStatus.solutions.reserve(_diffs.size());
		for (const M64Diff* diff : _diffs)
		{
			ExecuteAdhoc([&]()
				{
					Apply(*diff);
					Solution solution;
					solution.frame = int64_t(GetCurrentFrame());
					const auto& probe = GetMetrics(solution.frame);
					solution.onPlatform = probe.onPlatform;
					solution.placementsPlayed = int(probe.played.size());
					for (size_t index = 0; index < probe.played.size(); index++)
					{
						if (!probe.played[index].cancels)
							continue;
						if (solution.firstCancel < 0)
							solution.firstCancel = int(index);
						solution.cancels.push_back(probe.played[index]);
					}
					CustomStatus.solutions.push_back(std::move(solution));
					return true;
				});
		}
		return true;
	}

	bool assertion() override { return CustomStatus.solutions.size() == _diffs.size(); }

private:
	int64_t _startFrame;
	const std::vector<const M64Diff*>& _diffs;
};
