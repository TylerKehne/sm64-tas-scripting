// bitfs-turn --test: the executable's own checks, on the game the config names (Tests.hpp).
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include "Tests.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <LibSm64.hpp>
#include <tasfw/Inputs.hpp>

#include "ExportSolutions.hpp"
#include "PipelineConfig.hpp"
#include "SolutionSet.hpp"
#include "StageArgs.hpp"
#include "Stages.hpp"

#include <BitFsAreFixer.hpp>
#include <BitFsObjects.hpp>
#include <BitfsScEndingPushes.hpp>
#include <MarioDeath.hpp>
#include <Sm64ActionNames.hpp>
#include <Scattershot_BitfsDr.hpp>
#include <Scattershot_BitfsScEnding.hpp>

namespace fs = std::filesystem;

namespace
{
	fs::path g_config;

	// Copies of the game on the config's DLLs, `count` of them from the copy numbered
	// `first`, built in place like the pipeline's (a LibSm64 is never moved), cost model off
	// so every count is exact. Each copy needs a DLL of its own: a process loads a path once.
	void GameCopies(PipelineConfig pipeline, size_t first, size_t count, std::vector<LibSm64>& resources)
	{
		pipeline.threads = int(first + count);
		const std::vector<fs::path> paths = pipeline.DllPaths();
		resources.reserve(resources.size() + count);
		for (size_t i = first; i < first + count; i++)
		{
			LibSm64Config config;
			config.dllPath = paths.at(i);
			config.saveMode = pipeline.saveMode;
			if (!LibSm64::VersionFromPath(config.dllPath, config.countryCode))
				config.countryCode = pipeline.countryCode;
			resources.emplace_back(config);
			resources.back().useCostModel = false;
		}
	}

	// One resource on the config's first DLL.
	void OneResource(const PipelineConfig& pipeline, std::vector<LibSm64>& resources)
	{
		GameCopies(pipeline, 0, 1, resources);
	}

	// What a stage runs on, built as the pipeline builds it (main.cpp): the game itself, or
	// for a stage on the corner one corner, loaded with the state a script exported from the
	// game at the stage's start frame. The corner's level is read from the game once; the
	// caller keeps it and passes it back in for the next stage.
	struct StageResource
	{
		std::vector<BitfsCorner> corners; // one or none; built in place, like the pipeline's
		std::vector<Sm64Resource*> pointers;

		StageResource(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, std::shared_ptr<const BitfsCornerLevel>& level)
		{
			if (!stage.OnCorner())
			{
				pointers.push_back(&game);
				return;
			}
			ImportedCorner imported = ImportCorner(game, pipeline, stage, level);
			level = imported.level;
			corners.reserve(1);
			corners.emplace_back(level);
			corners.back().load(imported.state.state);
			corners.back().useCostModel = false;
			corners.back().ReportRefusals(true);
			pointers.push_back(&corners.back());
		}
	};

	// Where a test's stages write their files (the oscillation stage's pass caches, and in
	// runs/ the CSV of a test that asks for one), away from the config's output directory,
	// which a real run's files live in.
	fs::path TestOutputDirectory()
	{
		fs::path directory = fs::temp_directory_path() / "tasfw-bitfs-turn-tests";
		fs::create_directories(directory / "runs"); // PipelineConfig::RunsDirectory, where Scattershot opens its CSV
		return directory;
	}

	// `type` by value as a string_view: a `const std::string&` bound to a literal makes GCC's
	// -Wdangling-reference take the returned reference for one into that temporary
	// (docs/compilers.md).
	const StageConfig& StageOfType(const PipelineConfig& pipeline, std::string_view type)
	{
		for (const StageConfig& stage : pipeline.stages)
		{
			if (stage.type == type)
				return stage;
		}
		throw std::runtime_error("config has no stage of type \"" + std::string(type) + "\"");
	}

	double Metric(const SolutionRecord& record, const char* name)
	{
		auto it = record.metrics.find(name);
		REQUIRE_MESSAGE(it != record.metrics.end(), "metric ", name);
		return it->second;
	}

	// How the oscillation stage names the first crossing from a hand-over, "far" or "near":
	// far is the crossing that runs toward the squish edge's corner (FarCrossingAngle).
	std::string FirstCrossingWord(const PipelineConfig& pipeline, const SolutionSet& rest, int quadrant)
	{
		const int16_t first = Scattershot_BitfsDr::FirstCrossingAngle(float(Metric(rest.solutions[0], "pyraNormX")), float(Metric(rest.solutions[0], "pyraNormZ")), quadrant);
		return first == FarCrossingAngle(pipeline, quadrant) ? "far" : "near";
	}

	// The uscz setup the fixer's regime and the first oscillation were measured on (ROADMAP
	// 4.6 and 4.8; config.json at git 065470c): the target normal in corner 4, exact, and the
	// oscillation stage's values that a config for another corner sets differently. The
	// cases that hold those measurements put these over the config's, so that they hold
	// whichever setup the config carries (corner 3's since 2026-11-21, whose target holds
	// only within 2 ULPs). The config's own first oscillation has a case of its own, from
	// five hand-overs (ROADMAP 4.28).
	constexpr double MeasuredTargetNx = -0.1792;
	constexpr double MeasuredTargetNz = 0.3929998875;
	constexpr int MeasuredQuadrant = 4;

	void MeasuredFixerSetup(StageConfig& stage)
	{
		stage.args["targetNx"] = MeasuredTargetNx;
		stage.args["targetNz"] = MeasuredTargetNz;
		stage.args["quadrant"] = MeasuredQuadrant;
		stage.args["tolerance"] = 0;
	}

	void MeasuredOscillationSetup(StageConfig& stage)
	{
		stage.args["targetNx"] = MeasuredTargetNx;
		stage.args["targetNz"] = MeasuredTargetNz;
		stage.args["quadrant"] = MeasuredQuadrant;
		stage.args["firstCrossingDirection"] = "far";
		stage.args["moves"] = { { "leadRun", 9 }, { "probeRun", 4 }, { "turnUphill", 1 }, { "turnAround", 1 } };
		stage.args["normalSpecs"]["startXzSum"] = 0.57;
		stage.args["normalSpecs"]["minXzSum"] = 0.59;
		stage.args["normalSpecs"]["maxExitXzSum"] = 2;
		stage.args["normalSpecs"]["legExitSpeed"] = 17.5;
		stage.args["normalSpecs"]["speedGates"] = "run";
	}

	// A fixer solution's invariants: both errors within the tolerance with the step parities
	// equal, both set values stepping reversibly over the range the oscillations tilt through,
	// the hand-over in the corner asked for at the tilt floor or above, the rest before it and
	// after the start, the rest's normal what the fixer's model computes from the rest position
	// (its arithmetic is the game's, which LeastError and the turn's prediction rest on), the x
	// error the rest's, and no A pressed (the setup is for an A-button-challenge run).
	void CheckHandover(const SolutionRecord& solution, const StageConfig& stage, const PipelineConfig& pipeline)
	{
		BitFsAreFixer::Args defaults;
		const double tolerance = stage.args.contains("tolerance") ? stage.args["tolerance"].get<double>() : double(defaults.tolerance);
		const float minNormal = stage.args.contains("minNormal") ? stage.args["minNormal"].get<float>() : defaults.minNormal;
		const float maxNormal = stage.args.contains("maxNormal") ? stage.args["maxNormal"].get<float>() : defaults.maxNormal;
		const float farNormal = stage.args.contains("farNormal") ? stage.args["farNormal"].get<float>() : defaults.farNormal;
		const float minXzSum = stage.args.contains("minXzSum") ? stage.args["minXzSum"].get<float>() : defaults.minXzSum;
		BitFsAreFixer::Args corner;
		// The target as the stage reads it: its own, or the config's top-level one.
		corner.targetNx = float(ArgNumberOrTopLevel(stage.args, "targetNx", nullptr, pipeline.targetNx, "the fixer stage's args"));
		corner.targetNz = float(ArgNumberOrTopLevel(stage.args, "targetNz", nullptr, pipeline.targetNz, "the fixer stage's args"));
		corner.quadrant = stage.args.contains("quadrant") ? stage.args["quadrant"].get<int>() : 0;

		CHECK(std::fabs(Metric(solution, "adjustedRemainderError0")) <= tolerance);
		CHECK(std::fabs(Metric(solution, "adjustedRemainderError2")) <= tolerance);
		CHECK(std::fmod(std::fabs(Metric(solution, "incrementFrames0")), 2.0) == std::fmod(std::fabs(Metric(solution, "incrementFrames2")), 2.0));
		CHECK(BitFsAreFixer::StepsReversibly(float(Metric(solution, "pyraNormX")), corner.targetNx, minNormal, maxNormal, farNormal));
		CHECK(BitFsAreFixer::StepsReversibly(float(Metric(solution, "pyraNormZ")), corner.targetNz, minNormal, maxNormal, farNormal));
		CHECK(Metric(solution, "pyraNormX") * BitFsAreFixer::CornerSignX(corner) > 0);
		CHECK(Metric(solution, "pyraNormZ") * BitFsAreFixer::CornerSignZ(corner) > 0);
		CHECK(std::fabs(Metric(solution, "pyraNormX")) + std::fabs(Metric(solution, "pyraNormZ")) >= minXzSum);
		CHECK(Metric(solution, "restFrame") > double(stage.startFrame));
		CHECK(Metric(solution, "handoverFrame") > Metric(solution, "restFrame"));
		CHECK(!solution.m64Diff.frames.empty());
		const ExpectedObject& pyramid = BitFsExpectedObjects.front(); // slot 84, the setup's pyramid
		float modelNx, modelNz;
		BitFsAreFixer::RestingNormal(float(Metric(solution, "restX")) - pyramid.homeX, float(Metric(solution, "restZ")) - pyramid.homeZ, modelNx, modelNz);
		CHECK(modelNx == float(Metric(solution, "restNormX")));
		CHECK(modelNz == float(Metric(solution, "restNormZ")));
		CHECK(Metric(solution, "restErrorX") == Metric(solution, "adjustedRemainderError0"));
		// The pair is named, not destructured: the message's lambda cannot capture a structured
		// binding under Clang 18 with OpenMP (docs/compilers.md).
		for (const auto& entry : solution.m64Diff.frames)
		{
			CHECK_MESSAGE((entry.second.buttons & Buttons::A) == 0, "A pressed at frame ", entry.first);
		}
	}

	// The fixer run on its own, so that a refusal's reason and the least errors can be read.
	class FixerRoot : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			ScriptStatus<BitFsAreFixer> fixer;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		FixerRoot(int64_t startFrame, const BitFsAreFixer::Args& args) : _startFrame(startFrame), _args(args) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			CustomStatus.fixer = Modify<BitFsAreFixer>(_args);
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		BitFsAreFixer::Args _args;
	};

	// A pass's solution replayed to its last frame (Apply), for the crossing check: Mario's
	// facing there, and the pyramid's normal there and on the two frames before it. Also his
	// velocity along x and z there, for the check of a squish cancel's velocity over the ground.
	class SolutionEnd : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			int64_t frame = -1;
			int16_t faceYaw = 0;
			float velX = 0;
			float velZ = 0;
			float normalX[3] = {}; // at the last frame, the frame before, the one before that
			float normalZ[3] = {};
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		SolutionEnd(int64_t startFrame, const M64Diff& diff, int platform) : _startFrame(startFrame), _diff(diff), _platform(platform) {}

		bool validation() override { return true; }
		bool execution() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Object* pyramid = &objectPool[_platform];
			LongLoad(_startFrame);
			Apply(_diff);
			CustomStatus.frame = int64_t(GetCurrentFrame());
			CustomStatus.faceYaw = marioState->faceAngle[1];
			CustomStatus.velX = marioState->vel[0];
			CustomStatus.velZ = marioState->vel[2];
			for (int k = 0; k < 3; k++)
			{
				if (k > 0)
					Load(CustomStatus.frame - k);
				CustomStatus.normalX[k] = pyramid->oTiltingPyramidNormalX;
				CustomStatus.normalZ[k] = pyramid->oTiltingPyramidNormalZ;
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const M64Diff& _diff;
		int _platform;
	};
}

int RunTests(const fs::path& config, int argc, char** argv)
{
	g_config = config;
	doctest::Context context(argc, argv);
	return context.run();
}

// ROADMAP 4.8: the are-fixer stage of the config sets both errors inside its tolerance with
// the step parity the oscillations need and hands over running, from its start frame, and
// presses no A (the setup is for an A-button-challenge run: none after the level entry); and
// it is deterministic, the same run from the same state handing over on the same frame with
// the same normal (cost model off, so the counts are exact too).
TEST_CASE("are-fixer: the config's stage solves within its tolerance without an A press")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const StageConfig& stage = StageOfType(pipeline, "are-fixer");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };

	StageContext context { pipeline, stage, pointers, resources[0], nullptr };
	SolutionSet output = RunStage(context);
	const ResourceWork& work = resources[0].work;
	char line[256];
	std::snprintf(line, sizeof(line), "stage %s: %zu solution(s); %llu frame advances, %llu saves, %llu loads on the first resource",
		stage.name.c_str(), output.solutions.size(), (unsigned long long)work.frameAdvances, (unsigned long long)work.saves,
		(unsigned long long)work.loads);
	MESSAGE(line);
	REQUIRE(output.solutions.size() == 1);
	const SolutionRecord& solution = output.solutions[0];
	CheckHandover(solution, stage, pipeline);

	StageContext again { pipeline, stage, pointers, resources[0], nullptr };
	SolutionSet second = RunStage(again);
	REQUIRE(second.solutions.size() == 1);
	for (const char* name : { "handoverFrame", "restFrame", "pyraNormX", "pyraNormZ", "adjustedRemainderError0", "adjustedRemainderError2", "restX", "restZ" })
		CHECK_MESSAGE(Metric(second.solutions[0], name) == Metric(solution, name), "the second run's ", name);
}

// The target's floats decide what the fixer can hold (2026-10-04): a normal's 0.01 steps round
// back across the 0.25 and 0.5 binades for a quarter of the floats of x's range from the
// setup's target and half of z's, so from -0.17944f no x error under 1 ULP steps reversibly
// and an exact match is impossible, where z holds 0. Validation refuses what cannot be held
// before any frame, in the game's own arithmetic, quickly; the stage reports the least errors.
TEST_CASE("are-fixer: the least error the target admits")
{
	BitFsAreFixer::Args args;
	args.targetNx = -0.17944f;
	args.targetNz = 0.3936f;
	args.quadrant = 4;
	args.minXzSum = 0.5f;
	const auto started = std::chrono::steady_clock::now();
	CHECK(BitFsAreFixer::LeastError(args.targetNx, BitFsAreFixer::CornerSignX(args), args.minNormal, args.maxNormal, args.farNormal) == 1);
	CHECK(BitFsAreFixer::LeastError(args.targetNz, BitFsAreFixer::CornerSignZ(args), args.minNormal, args.maxNormal, args.farNormal) == 0);
	// One ULP more negative, the x target's own chain survives the crossings and 0 is held.
	args.targetNx = std::nextafter(-0.17944f, -1.0f);
	CHECK(BitFsAreFixer::LeastError(args.targetNx, BitFsAreFixer::CornerSignX(args), args.minNormal, args.maxNormal, args.farNormal) == 0);
	const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
	char line[200];
	std::snprintf(line, sizeof(line), "the three checks took %.0f ms", ms);
	MESSAGE(line);
}

// ROADMAP 4.6: the dr-oscillations stage's first pass runs the swing's first leg from the
// fixer's hand-over within a few shots (a run with both axes stepping, 4.8; it was a rest).
// The pyramid conserves the adjusted remainder
// error only through frames whose goal leads its normal by a full step on both axes, which a
// random stick does about one frame in three, so the pass is a scripted run toward the
// chord's end (Scattershot_BitfsDr::FirstLeg_1f) until Mario can turn around; before it,
// 50,000 shots found nothing. One thread, deterministic, cost model off, so the counts are exact.
TEST_CASE("dr-oscillations: the first pass runs the swing's first leg from the config's hand-over")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	const StageConfig& fixerStage = StageOfType(pipeline, "are-fixer");
	StageConfig stage = StageOfType(pipeline, "dr-oscillations");
	stage.args["maxOscillations"] = 1; // the lineup alone
	stage.args["normalSpecs"]["startXzSum"] = 0.0; // the leg from the rest, whatever handover the config asks (a handover above the rest's tilt is the old lineup, a lottery measured in ROADMAP 4.6)
	stage.args["firstShots"] = 200;    // 16 shots on 16 threads; a cap for one
	stage.scattershot["deterministic"] = true;
	stage.scattershot["csvSamplePeriod"] = -1;
	stage.scattershot["maxSolutions"] = 20; // enough to see the lineups differ; the pass stops there
	stage.visualize.reset();
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };

	StageContext fixerContext { pipeline, fixerStage, pointers, resources[0], nullptr };
	SolutionSet rest = RunStage(fixerContext);
	REQUIRE(rest.solutions.size() == 1);
	const ResourceWork before = resources[0].work;

	// The leg is the last pass only when it counts as the way lastCrossingDirection asks, the
	// opposite of the first crossing's, which the hand-over's normal fixes. Asked the other
	// way, the stage adds the first oscillation with its whole budget of shots (2026-10-17:
	// over an hour on one thread).
	const std::string firstCrossing = FirstCrossingWord(pipeline, rest, stage.args.contains("quadrant") ? stage.args["quadrant"].get<int>() : 4);
	stage.args.erase("firstCrossingDirection");
	stage.args["lastCrossingDirection"] = firstCrossing == "far" ? "near" : "far";

	StageContext context { pipeline, stage, pointers, resources[0], &rest };
	SolutionSet output = RunStage(context);
	const ResourceWork& work = resources[0].work;
	char line[256];
	std::snprintf(line, sizeof(line), "stage %s, first pass: %zu solution(s); %llu frame advances, %llu saves, %llu loads",
		stage.name.c_str(), output.solutions.size(), (unsigned long long)(work.frameAdvances - before.frameAdvances),
		(unsigned long long)(work.saves - before.saves), (unsigned long long)(work.loads - before.loads));
	MESSAGE(line);
	REQUIRE(!output.solutions.empty());

	// The leg keeps the rest's tilt (one axis steps away from the corner, the other toward it).
	double restTilt = std::fabs(Metric(rest.solutions[0], "pyraNormX")) + std::fabs(Metric(rest.solutions[0], "pyraNormZ")) - 0.01;
	int quadrant = stage.args.contains("quadrant") ? stage.args["quadrant"].get<int>() : 4;
	for (const SolutionRecord& solution : output.solutions)
	{
		CHECK(Metric(solution, "xzSum") >= restTilt);
		CHECK(Metric(solution, "pyraNormX") * BitfsDrMetrics::CornerSignX(quadrant) > 0);
		CHECK(Metric(solution, "pyraNormZ") * BitfsDrMetrics::CornerSignZ(quadrant) > 0);
		CHECK(Metric(solution, "currentOscillation") == 0);
		for (const auto& entry : solution.m64Diff.frames)
		{
			CHECK_MESSAGE((entry.second.buttons & Buttons::A) == 0, "A pressed at frame ", entry.first);
		}
	}

	// The pass's cache (ROADMAP 4.2): the leg's roots, written as the pass ended, with the
	// leg's yield and the hand-over frame; and a run started at oscillation 1 reads them back
	// and carries the leg's yield in front of its own.
	fs::path passFile = pipeline.PassFile(stage.name, 0);
	REQUIRE(fs::exists(passFile));
	SolutionSet cached = SolutionSet::Load(passFile);
	CHECK(cached.solutions.size() == output.solutions.size());
	REQUIRE(cached.passSolutions.size() == 1);
	CHECK(cached.passSolutions[0] == int64_t(cached.solutions.size()));
	CHECK(cached.Metric("equilibriumFrame") == rest.Metric("handoverFrame"));
	// And the pass's whole pool beside it (ROADMAP 4.21), for the rewind: the leg's is its
	// carried set, since the leg hands on all it found.
	fs::path poolFile = passFile;
	poolFile.replace_extension(".pool.json");
	REQUIRE(fs::exists(poolFile));
	SolutionSet pool = SolutionSet::Load(poolFile);
	CHECK(pool.solutions.size() == cached.solutions.size());
	CHECK(pool.passSolutions == cached.passSolutions);

	PipelineConfig resumed = pipeline;
	resumed.SetStart(stage.name + ":1");
	StageConfig second = stage;
	second.args["maxOscillations"] = 2;
	// The way the one oscillation from this rest crosses, the first crossing's: asked the
	// other way, the stage would add an oscillation at its start (2026-10-17) and run two
	// passes.
	second.args["lastCrossingDirection"] = firstCrossing;
	second.args["lastShots"] = 50; // the first oscillation's pass, as short as it goes: the start is what is checked, not a find
	StageContext resumedContext { resumed, second, pointers, resources[0], &rest };
	SolutionSet again = RunStage(resumedContext);
	REQUIRE(again.passSolutions.size() == 2);
	CHECK(again.passSolutions[0] == cached.passSolutions[0]);

	// The rewind (the maintainer, 2026-10-06, kept 2026-10-10, ROADMAP 4.12; from the whole
	// pools since 2026-10-12, ROADMAP 4.21): a pass that yields nothing hands on the solutions
	// of the earlier passes whose crossing heads toward the squish-cancel quadrant that meet the
	// last pass's rules, read from the pool files under this run's rules. The first
	// oscillation's pass is made to refuse every solution (an end clearance no root can have)
	// under three oscillations, so that pass is the leg (pass 0, the final pass's parity), and
	// the leg's pool, held to the last pass's rules under a tilt floor it meets (this run's,
	// not the rules of the run that wrote the file), is what the stage returns, the failed
	// pass's yield recorded as none.
	PipelineConfig fallbackRun = pipeline;
	fallbackRun.SetStart(stage.name + ":1");
	StageConfig third = stage;
	third.args["maxOscillations"] = 3;
	third.args["shots"] = 20;
	third.args["requireIncrementParity"] = false;
	third.args["normalSpecs"]["minXzSum"] = 0.1;
	third.args["normalSpecs"]["maxExitXzSum"] = 2; // and no ceiling: a config whose fixer rests above its dr stage's exit ceiling (0.675 over 0.62, 2026-12-01) would hand on nothing
	third.args["normalSpecs"]["minEndClearance"] = 1000.0;
	StageContext fallbackContext { fallbackRun, third, pointers, resources[0], &rest };
	SolutionSet fallen = RunStage(fallbackContext);
	REQUIRE(fallen.passSolutions.size() == 2);
	CHECK(fallen.passSolutions[1] == 0);
	REQUIRE(!fallen.solutions.empty());
	CHECK(fallen.solutions.size() == cached.solutions.size());
	for (const SolutionRecord& solution : fallen.solutions)
		CHECK(Metric(solution, "currentOscillation") == 0);
}

// ROADMAP 4.6: the first oscillation comes from the fixer's hand-over in every corner, full
// within the pass's budget (the hand-over is a run with both axes stepping, 4.8; from a rest
// the leg handed over from an equilibrium, where the normal had no lag and the chord ahead
// was downhill), so the first swing may begin its turnaround
// from any frame where the later swings turn only from one the slope took speed on; with
// that it crosses like them (2026-10-04: 16 plain runs of 16 full against 6 before). Each
// corner's setup is the measured uscz setup with its target normal mirrored into the corner,
// whatever setup the config carries. One thread, deterministic, so a failure replays.
TEST_CASE("dr-oscillations: the first oscillation comes from the fixer's hand-over in every corner")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	// The measured setup names its crossings' directions as a config without a target edge
	// does, far at the angle A of each corner, so the config's own edge is set aside: the
	// passes each corner runs are then the ones the yields below were measured with.
	pipeline.targetEdge.reset();
	StageConfig fixerTemplate = StageOfType(pipeline, "are-fixer");
	StageConfig drTemplate = StageOfType(pipeline, "dr-oscillations");
	MeasuredFixerSetup(fixerTemplate);
	MeasuredOscillationSetup(drTemplate);
	const float targetNx = std::fabs(float(MeasuredTargetNx)); // the measured setup's normal, mirrored into each corner below
	const float targetNz = std::fabs(float(MeasuredTargetNz));
	const int budget = 2000; // shots of the first oscillation's pass
	// The least first-oscillation solutions the pass must find within the budget, a fixed
	// number rather than the pass's own cap (the maintainer, 2026-10-12: at the config's cap of
	// 1,000 the corners found 768, 530, 1,000 and 772, and 530 is plenty for the ten the next
	// pass carries; a cap raised for the pool's variety is not a bar for the search).
	const int full = 200;
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };

	for (int quadrant = 1; quadrant <= 4; quadrant++)
	{
		CAPTURE(quadrant);
		const float nx = targetNx * float(BitfsDrMetrics::CornerSignX(quadrant));
		const float nz = targetNz * float(BitfsDrMetrics::CornerSignZ(quadrant));

		StageConfig fixerStage = fixerTemplate;
		fixerStage.args["quadrant"] = quadrant;
		fixerStage.args["targetNx"] = nx;
		fixerStage.args["targetNz"] = nz;
		StageContext fixerContext { pipeline, fixerStage, pointers, resources[0], nullptr };
		SolutionSet rest = RunStage(fixerContext);
		REQUIRE_MESSAGE(rest.solutions.size() == 1, "the fixer hands over in corner ", quadrant);
		CHECK(Metric(rest.solutions[0], "pyraNormX") * BitfsDrMetrics::CornerSignX(quadrant) > 0);
		CHECK(Metric(rest.solutions[0], "pyraNormZ") * BitfsDrMetrics::CornerSignZ(quadrant) > 0);

		StageConfig stage = drTemplate;
		stage.args["quadrant"] = quadrant;
		stage.args["targetNx"] = nx;
		stage.args["targetNz"] = nz;
		stage.args.erase("firstCrossingDirection"); // the setup's states corner 4's; each corner's leg decides its own (corners 1 and 3 cross near first)
		stage.args["maxOscillations"] = 3; // the leg, the first oscillation, then a last pass of one shot
		stage.args["shots"] = budget;
		stage.args["lastShots"] = 1;
		stage.args["passRetries"] = 0;
		stage.scattershot["deterministic"] = true;
		stage.scattershot["csvSamplePeriod"] = -1;
		stage.visualize.reset();
		StageContext context { pipeline, stage, pointers, resources[0], &rest };
		SolutionSet output = RunStage(context);

		REQUIRE_MESSAGE(output.passSolutions.size() >= 2, "the leg and the first oscillation ran in corner ", quadrant);
		char line[160];
		std::snprintf(line, sizeof(line), "corner %d: the leg found %lld, the first oscillation %lld of %d within %d shots",
			quadrant, (long long)output.passSolutions[0], (long long)output.passSolutions[1], full, budget);
		MESSAGE(line);
		CHECK(output.passSolutions[0] > 0);
		CHECK(output.passSolutions[1] >= full);
		for (const SolutionRecord& solution : output.solutions)
		{
			for (const auto& entry : solution.m64Diff.frames)
			{
				CHECK_MESSAGE((entry.second.buttons & Buttons::A) == 0, "A pressed at frame ", entry.first);
			}
		}

		// A pass's solution is the crossing that reached its oscillation (the maintainer,
		// 2026-10-17, and his original design, 2026-10-19; ROADMAP 4.12): every solution of
		// the first oscillation's pool, replayed, ends on the frame the pyramid's normal first
		// steps a full 0.01 on both axes toward the chord end Mario runs to (the frame before
		// it did not on both), and he faces that end, the opposite of the solution's
		// roughTargetAngle, within a quarter turn: the direction the stage's pass parity and
		// the ending read from a solution is his heading at it. Before that day any later
		// block of the lineage was a solution too, and a final pass whose tilt window opened
		// after the next turnaround handed over states running the other way.
		fs::path poolFile = pipeline.PassFile(stage.name, 1);
		poolFile.replace_extension(".pool.json");
		REQUIRE(fs::exists(poolFile));
		SolutionSet pool = SolutionSet::Load(poolFile);
		CHECK(pool.solutions.size() == size_t(output.passSolutions[1]));
		Configuration config = pipeline.ScattershotConfiguration(stage);
		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		const int platform = stage.args.contains("platform") ? stage.args["platform"].get<int>() : 84;
		// And every solution of the pass crosses the one way the leg fixed (the maintainer,
		// 2026-10-17: one direction per oscillation, no pass exploring the other).
		const int16_t expectedAngle = Scattershot_BitfsDr::CrossingAngle(
			Scattershot_BitfsDr::FirstCrossingAngle(float(Metric(rest.solutions[0], "pyraNormX")), float(Metric(rest.solutions[0], "pyraNormZ")), quadrant), 1, quadrant);
		int index = 0;
		for (const SolutionRecord& solution : pool.solutions)
		{
			CAPTURE(index);
			CHECK(Metric(solution, "currentOscillation") == 1);
			CHECK(int16_t(Metric(solution, "roughTargetAngle")) == expectedAngle);
			auto end = TopLevelScriptBuilder<SolutionEnd>::Build(m64).ImportResource(&resources[0]).Run(int64_t(stage.startFrame), solution.m64Diff, platform);
			const int16_t heading = int16_t(int16_t(Metric(solution, "roughTargetAngle")) + 0x8000);
			const float towardX = gSineTable[uint16_t(heading) >> 4];
			const float towardZ = gCosineTable[uint16_t(heading) >> 4];
			auto stepsToward = [&](int k) // from frame - k - 1 to frame - k, a full step on both axes toward the heading
			{
				const float dx = end.normalX[k] - end.normalX[k + 1];
				const float dz = end.normalZ[k] - end.normalZ[k + 1];
				return dx * towardX > 0.0f && dz * towardZ > 0.0f && std::fabs(dx) >= 0.0099999f && std::fabs(dz) >= 0.0099999f;
			};
			CHECK_MESSAGE(stepsToward(0), "the normal does not step toward Mario's heading ", heading, " on both axes at frame ", end.frame);
			CHECK_MESSAGE(!stepsToward(1), "the normal already stepped toward Mario's heading ", heading, " on both axes the frame before ", end.frame);
			CHECK_MESSAGE(std::abs(int(int16_t(end.faceYaw - heading))) < 0x4000, "Mario faces ", end.faceYaw, " at frame ", end.frame, " where the solution's direction says ", heading);
			index++;
		}
	}
}

// ROADMAP 4.28: the first oscillation comes from the fixer's hand-over whichever hand-over
// that is, on the config's own oscillation settings. The fixer's search is exact to the
// float, so a start a fraction of a unit off gives another rest: a hand-over a frame sooner
// after the rest, an axis of the normal a step flatter. The first oscillation has a deadline
// that the hand-over sets (Scattershot_BitfsDr::FirstOscillationFramesLeft): the axis its
// leg runs against steps toward flat on every frame, and under minAxis the lineage ends, so
// the leg, the turnaround and the way back have to fit in the frames that axis has. With
// the leg ending at 27.5 of speed they took 27 to 30 frames where the hand-overs leave 25
// to 30, and eight hand-overs of eleven gave the first oscillation nothing (2026-11-24).
// With the leg ending as soon as Mario can turn around the search chooses the turnaround's
// frame itself, and every one of them gives a first oscillation.
// Here the fixer's tilt floor is varied for five hand-overs, taken 5 frames after the
// rest at tilts of 0.518 to 0.598, and the config's own oscillation stage runs its leg and
// its first oscillation from each, on the resource the config names (the corner: each
// hand-over and each first oscillation's pool is then replayed on the game). One thread,
// deterministic, so a failure replays. The every-corner case above puts the measured setup
// over the config's; this one is on the config's own values, so a setting that takes the
// first oscillation away from some hand-over fails here.
TEST_CASE("dr-oscillations: the first oscillation comes from each of five hand-overs, on the config's own settings")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	const StageConfig fixerTemplate = StageOfType(pipeline, "are-fixer");
	const StageConfig drTemplate = StageOfType(pipeline, "dr-oscillations");
	const int quadrant = drTemplate.args.contains("quadrant") ? drTemplate.args["quadrant"].get<int>() : 4;
	const float minAxis = drTemplate.args.contains("normalSpecs") && drTemplate.args["normalSpecs"].contains("minAxis")
		? drTemplate.args["normalSpecs"]["minAxis"].get<float>() : NormalSpecsDto().minAxis;
	const int budget = 4000; // shots of the first oscillation's pass
	// The least the pass must find within the budget. The config's pass has more shots than
	// the budget, and it has to find the roots the next pass carries (keepTop). So the budget
	// has to find its share of them: keepTop times the budget over the config's shots, 20 on
	// the committed config (100 roots, 20,000 shots).
	// Until 2026-12-07 the bar was the whole keepTop, 100, which the leg's exit speed of that
	// day met: at 17.5 the five hand-overs gave 1,000 (the pass's cap), 570, 356, 247 and 209
	// (2026-11-24). The config has had 22.5 since 2026-12-03, and a higher exit speed takes
	// the earlier turnarounds away. Measured 2026-12-07, in five to six minutes: 175, 151,
	// 139, 166 and 88 at 22.5; 956, 793, 469, 304 and 133 at 20; 1,000, 892, 598, 326 and
	// 188 at 17.5. At 22.5 the config's own pass still fills keepTop four times over from the
	// worst of them, which is what this case is there to show (ROADMAP 4.43). With the first
	// oscillation's moves of later that day, the run up the axis on its run out and the
	// planned crossing, the five give 603, 672, 548, 228 and 308 at 22.5 (ROADMAP 4.45).
	// These five hand-overs are at tilts of 0.518 to 0.598. The committed config's own is
	// higher, 0.678: in the config's 20,000 shots its first oscillation found 0 to 10 before
	// those moves and finds 21 to 66 with them. From a hand-over above that one it still finds
	// next to nothing (ROADMAP 4.47).
	// A hand-over the first oscillation cannot use gives none: at 27.5 three of these five
	// gave none in 20,000 shots on any seed, and the other two 0 to 23.
	const int keepTop = drTemplate.args.contains("keepTop") ? drTemplate.args["keepTop"].get<int>() : 10;       // the stage's defaults
	const int configShots = drTemplate.args.contains("shots") ? drTemplate.args["shots"].get<int>() : 30000;
	const int full = std::max(1, int(int64_t(keepTop) * budget / std::max(configShots, budget)));
	std::vector<LibSm64> games;
	OneResource(pipeline, games);
	std::shared_ptr<const BitfsCornerLevel> level;

	for (double floor : { 0.48, 0.5, 0.52, 0.54, 0.56 })
	{
		CAPTURE(floor);
		StageConfig fixerStage = fixerTemplate;
		fixerStage.args["minXzSum"] = floor;
		StageResource fixerOn(games[0], pipeline, fixerStage, level);
		StageContext fixerContext { pipeline, fixerStage, fixerOn.pointers, games[0], nullptr };
		SolutionSet rest = RunStage(fixerContext);
		if (fixerStage.OnCorner())
			CHECK(VerifyOnGame(fixerContext, rest) == 0);
		REQUIRE_MESSAGE(rest.solutions.size() == 1, "the fixer hands over at the tilt floor ", floor);
		const float restNx = float(Metric(rest.solutions[0], "pyraNormX"));
		const float restNz = float(Metric(rest.solutions[0], "pyraNormZ"));

		StageConfig stage = drTemplate;
		// The leg, the first oscillation, then a last pass of one shot: the last pass is the
		// one after the first oscillation when it is asked to cross the other way than the
		// first crossing, which the leg from this hand-over's normal fixes.
		stage.args.erase("firstCrossingDirection");
		stage.args["lastCrossingDirection"] = FirstCrossingWord(pipeline, rest, quadrant) == "far" ? "near" : "far";
		stage.args["maxOscillations"] = 3;
		stage.args["shots"] = budget;
		stage.args["lastShots"] = 1;
		stage.args["passRetries"] = 0;
		stage.scattershot["deterministic"] = true;
		stage.scattershot["csvSamplePeriod"] = -1;
		stage.visualize.reset();
		StageResource stageOn(games[0], pipeline, stage, level);
		StageContext context { pipeline, stage, stageOn.pointers, games[0], &rest };
		SolutionSet output = RunStage(context);

		REQUIRE_MESSAGE(output.passSolutions.size() >= 2, "the leg and the first oscillation ran from the tilt floor ", floor);
		char line[320];
		std::snprintf(line, sizeof(line), "tilt floor %.2f: the hand-over %d frame(s) after the rest, normal (%.4f, %.4f), %d frames left for the first oscillation; the leg found %lld, the first oscillation %lld within %d shots",
			floor, int(Metric(rest.solutions[0], "framesAfterRest")), restNx, restNz,
			Scattershot_BitfsDr::FirstOscillationFramesLeft(restNx, restNz, restNx, restNz, minAxis),
			(long long)output.passSolutions[0], (long long)output.passSolutions[1], budget);
		MESSAGE(line);
		CHECK(output.passSolutions[0] > 0);
		CHECK(output.passSolutions[1] >= full);

		// The first oscillation's whole pool, replayed on the game where the stage ran on the
		// corner, as the pipeline replays a corner stage's solutions before they count.
		fs::path poolFile = pipeline.PassFile(stage.name, 1);
		poolFile.replace_extension(".pool.json");
		REQUIRE(fs::exists(poolFile));
		SolutionSet pool = SolutionSet::Load(poolFile);
		CHECK(pool.solutions.size() == size_t(output.passSolutions[1]));
		for (const SolutionRecord& solution : pool.solutions)
		{
			CHECK(Metric(solution, "currentOscillation") == 1);
			for (const auto& entry : solution.m64Diff.frames)
			{
				CHECK_MESSAGE((entry.second.buttons & Buttons::A) == 0, "A pressed at frame ", entry.first);
			}
		}
		if (stage.OnCorner())
			CHECK(VerifyOnGame(context, pool) == 0);
	}
}

// ROADMAP 4.8: the regime the fixer works in, locked down (README, the are-fixer bullet,
// states it): every corner (the measured uscz target normal mirrored into each, whatever
// target the config carries) at the tilt floors 0.4, 0.5 and 0.6, exact and within 100 ULPs;
// the start on the run before the dive (every corner, the fixer choosing the dive's yaw), in
// the dive (the dive's own corner, 3, with its yaw given) and on the dive slide (corner 4,
// where the movie's dive lands); a hand-over point named; two fine frames within 100 (exact
// needs three: with two the landing sets x, but the turn's two frames leave z a few ULPs off
// in corners 1 and 2); and the setup's former normal, -0.17944 and 0.3936, at tolerance 1
// (its x holds no error under 1). Each case is the stage run on one resource with the cost
// model off, its hand-over checked for every invariant; the line per case is what to compare
// when the regime moves. About nine minutes; -tce="*regime*" skips it.
// The regime was first measured on 2026-10-06, on the pyramid movie, and was narrower: exact
// at the floors 0.4 and 0.6 held in corners 3 and 4, and at 0.6 in corner 1. On the track
// movie four of its cases then failed. The cause was the landing search, not the movie: it
// asked for one point of the x curve, up to 30 units from the rest, which the fine frames
// seldom reach, so each try was decided by where the aim happened to rest. Since 2026-12-07
// the search treats the x curve as a line and places the rest along it for the turn, and the
// regime is every corner at every floor, on both movies and from start frames two before the
// stage's to three after it (ROADMAP 4.43).
TEST_CASE("are-fixer: the regime: every corner, the tolerances, the tilt floors and the start frames")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	StageConfig fixerTemplate = StageOfType(pipeline, "are-fixer");
	MeasuredFixerSetup(fixerTemplate);
	const float targetNx = std::fabs(float(MeasuredTargetNx));
	const float targetNz = std::fabs(float(MeasuredTargetNz));
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };

	struct Case
	{
		int quadrant;
		int tolerance;
		double minXzSum;
		int64_t startFrame;
		const char* note;
		double restX = 0, restZ = 0;
		int fineFrames = 3;
		float nx = 0, nz = 0; // the targets' magnitudes when not the config's
	};
	std::vector<Case> cases;
	for (int quadrant = 1; quadrant <= 4; quadrant++)
		for (double floor : { 0.4, 0.5, 0.6 })
			for (int tolerance : { 0, 100 })
				cases.push_back({ quadrant, tolerance, floor, fixerTemplate.startFrame, "" });
	// From the movie's own dive and dive slide, 12 and 19 frames after the stage's start
	// (3262 and 3269 of the pyramid movie, 29 later in the track movie).
	cases.push_back({ 3, 0, 0.5, fixerTemplate.startFrame + 12, ", from the dive" });
	cases.push_back({ 4, 0, 0.5, fixerTemplate.startFrame + 19, ", from the dive slide" });
	cases.push_back({ 4, 0, 0.5, fixerTemplate.startFrame, ", the hand-over named", -2110.0, -556.0 });
	cases.push_back({ 4, 100, 0.5, fixerTemplate.startFrame, ", two fine frames", 0, 0, 2 });
	cases.push_back({ 4, 1, 0.5, fixerTemplate.startFrame, ", the former normal at tolerance 1", 0, 0, 3, 0.17944f, 0.3936f });

	for (const Case& c : cases)
	{
		CAPTURE(c.quadrant);
		CAPTURE(c.tolerance);
		CAPTURE(c.minXzSum);
		CAPTURE(c.startFrame);
		CAPTURE(c.note);
		StageConfig stage = fixerTemplate;
		stage.startFrame = c.startFrame;
		stage.args["quadrant"] = c.quadrant;
		BitFsAreFixer::Args corner;
		corner.quadrant = c.quadrant;
		stage.args["targetNx"] = (c.nx != 0 ? c.nx : targetNx) * float(BitFsAreFixer::CornerSignX(corner));
		stage.args["targetNz"] = (c.nz != 0 ? c.nz : targetNz) * float(BitFsAreFixer::CornerSignZ(corner));
		stage.args["tolerance"] = c.tolerance;
		stage.args["minXzSum"] = c.minXzSum;
		stage.args["fineFrames"] = c.fineFrames;
		if (c.restX != 0)
		{
			stage.args["restX"] = c.restX;
			stage.args["restZ"] = c.restZ;
		}
		const ResourceWork before = resources[0].work;
		const auto started = std::chrono::steady_clock::now();
		StageContext context { pipeline, stage, pointers, resources[0], nullptr };
		SolutionSet output = RunStage(context);
		const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
		const unsigned long long advances = (unsigned long long)(resources[0].work.frameAdvances - before.frameAdvances);
		char line[320];
		if (output.solutions.size() == 1)
		{
			const SolutionRecord& solution = output.solutions[0];
			std::snprintf(line, sizeof(line), "corner %d, tolerance %d, floor %.2f, from %lld%s: hand-over at %lld, %d frames after the rest, tilt %.3f, ARE (%.0f, %.0f); %llu frame advances, %.1f s",
				c.quadrant, c.tolerance, c.minXzSum, (long long)c.startFrame, c.note, (long long)Metric(solution, "handoverFrame"), int(Metric(solution, "framesAfterRest")),
				std::fabs(Metric(solution, "pyraNormX")) + std::fabs(Metric(solution, "pyraNormZ")), Metric(solution, "adjustedRemainderError0"), Metric(solution, "adjustedRemainderError2"),
				advances, seconds);
			MESSAGE(line);
			CheckHandover(solution, stage, pipeline);
			if (c.restX != 0)
				CHECK(std::hypot(Metric(solution, "handoverX") - c.restX, Metric(solution, "handoverZ") - c.restZ) <= 20.0);
		}
		else
		{
			std::snprintf(line, sizeof(line), "corner %d, tolerance %d, floor %.2f, from %lld%s: NOT SOLVED; %llu frame advances, %.1f s",
				c.quadrant, c.tolerance, c.minXzSum, (long long)c.startFrame, c.note, advances, seconds);
			MESSAGE(line);
			CHECK_MESSAGE(output.solutions.size() == 1, "the fixer hands over");
		}
	}
}

// ROADMAP 4.8: what the fixer refuses before any frame, with the reason the stage prints: a
// target the arithmetic cannot hold within the tolerance (the setup's former x target at an
// exact match; the least errors say which axis), a start frame that is neither the run before
// the dive, the dive nor its slide (the rollout, here), and an argument out of range.
TEST_CASE("are-fixer: the refusals, before any frame")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const StageConfig& stage = StageOfType(pipeline, "are-fixer");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };
	Configuration config = pipeline.ScattershotConfiguration(stage);
	M64 m64(config.M64Path);
	REQUIRE(m64.load());

	// The measured uscz target in its own corner, exact: a config's target may hold only within
	// a tolerance (corner 3's does), and then that refusal comes before the two looked for below.
	BitFsAreFixer::Args args;
	args.targetNx = float(MeasuredTargetNx);
	args.targetNz = float(MeasuredTargetNz);
	args.tolerance = 0;
	args.quadrant = MeasuredQuadrant;
	args.minXzSum = stage.args.contains("minXzSum") ? stage.args["minXzSum"].get<float>() : 0.0f;

	BitFsAreFixer::Args former = args;
	former.targetNx = -0.17944f;
	former.targetNz = 0.3936f;
	auto refused = TopLevelScriptBuilder<FixerRoot>::Build(m64).ImportResource(&resources[0]).Run(int64_t(stage.startFrame), former);
	CHECK(!refused.fixer.validated);
	REQUIRE(refused.fixer.refusal != nullptr);
	CHECK(std::string(refused.fixer.refusal) == "no normal within the tolerance of the target steps reversibly over the range");
	CHECK(refused.fixer.leastError[0] == 1);
	CHECK(refused.fixer.leastError[2] == 0);

	// The rollout is 25 frames after the stage's start on either movie (3275 of the pyramid
	// movie, 3304 of the track movie). The frame was the number 3275 until 2026-12-07, which
	// in the track movie is still the run before the dive, a start the fixer accepts
	// (ROADMAP 4.43).
	auto rollout = TopLevelScriptBuilder<FixerRoot>::Build(m64).ImportResource(&resources[0]).Run(int64_t(stage.startFrame + 25), args);
	CHECK(!rollout.fixer.validated);
	REQUIRE(rollout.fixer.refusal != nullptr);
	CHECK(std::string(rollout.fixer.refusal) == "the start frame is not the run before the dive, the dive or its slide");

	BitFsAreFixer::Args narrow = args;
	narrow.fineFrames = 1;
	auto range = TopLevelScriptBuilder<FixerRoot>::Build(m64).ImportResource(&resources[0]).Run(int64_t(stage.startFrame), narrow);
	CHECK(!range.fixer.validated);
	REQUIRE(range.fixer.refusal != nullptr);
	CHECK(std::string(range.fixer.refusal) == "an argument is out of range");
}

namespace
{
	// What the ending's squish probe could leave behind, read at a frame: Mario, the pyramid's
	// normal and the bully the probe moves.
	struct ProbeTraceFrame
	{
		int64_t frame = -1;
		float marioX = 0;
		float marioY = 0;
		float marioZ = 0;
		float marioVelY = 0;
		float fSpd = 0;
		int16_t faceYaw = 0;
		uint32_t action = 0;
		float nX = 0;
		float nY = 0;
		float nZ = 0;
		float bullyX = 0;
		float bullyY = 0;
		float bullyZ = 0;
		float bullyFwd = 0;
		int32_t bullyAction = 0;
		bool operator==(const ProbeTraceFrame&) const = default;
	};

	// Plays the movie from `startFrame` to Mario's departure from the pyramid and records
	// `frames` frames from it on, advanced to and then loaded back to. With the ending's
	// metric script it asks for every recorded frame's metrics, which the engine computes on
	// the advance anyway, and that runs the squish probe on the frames the next frame's face
	// squishes him on; with the export's (BitfsScEndingPushes) the same, and that plays every
	// placement there; with the default metric script it is the plain replay the others are
	// compared with.
	template <class TMetricScript>
	class ProbeTrace : public TopLevelScript<Sm64Resource, TMetricScript>
	{
	public:
		class CustomScriptStatus
		{
		public:
			int64_t departureFrame = -1;
			std::vector<ProbeTraceFrame> forward;  // the frames from the departure on, advanced to
			std::vector<ProbeTraceFrame> reloaded; // the same frames, loaded back to
			int probedFrames = 0;
			int squishCancels = 0;
			std::vector<float> probeSpeeds; // Mario's speed after the probe's recorded placement, per probed frame
			std::vector<uint32_t> probeActions; // and his action
			std::vector<float> probeHeights;    // and his height
			std::vector<int> probeCollisions;   // and the objects the game found overlapping him
			std::vector<int> probeBullyHits;    // whether the bully was among them
			std::vector<int> probeInvinc;       // and his invincibility timer after
			std::vector<int64_t> probeFrames;   // and the frame
			std::vector<int> probeIndices;      // and the placement, in CatchPlacements' order
			std::vector<int> catches;           // the catch read on each counted frame
			std::vector<float> targetNx;        // the normal the metric measures the error against, per counted frame
			std::vector<BitfsScEndingPushes::Push> played; // the export's probe: every placement played on the first frame it played any
			float bullyHitbox = 0;              // the bully's hitbox radius and Mario's, which the knockback reads
			float marioHitbox = 0;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		ProbeTrace(int64_t startFrame, int frames) : _startFrame(startFrame), _frames(frames) {}

		bool validation() override { return true; }
		bool execution() override
		{
			this->LongLoad(_startFrame);

			// Read after the load: gCamera points nowhere before the level is up.
			MarioState* marioState = *(MarioState**)(this->ReadState("gMarioState"));
			Object* objectPool = (Object*)(this->ReadState("gObjectPool"));
			Object* pyramid = &objectPool[84];
			Object* bully = &objectPool[27];
			CustomStatus.bullyHitbox = bully->hitboxRadius;
			CustomStatus.marioHitbox = marioState->marioObj->hitboxRadius;
			for (int i = 0; i < 300 && CustomStatus.departureFrame < 0; i++)
			{
				this->AdvanceFrameRead();
				if (marioState->marioObj->platform != pyramid)
					CustomStatus.departureFrame = int64_t(this->GetCurrentFrame());
			}
			if (CustomStatus.departureFrame < 0)
				return false;

			for (int k = 0; k < _frames; k++)
			{
				Record(CustomStatus.forward, true, marioState, pyramid, bully);
				this->AdvanceFrameRead();
			}
			for (int k = 0; k < _frames; k++)
			{
				this->Load(CustomStatus.departureFrame + k);
				Record(CustomStatus.reloaded, false, marioState, pyramid, bully);
			}
			return true;
		}
		bool assertion() override { return CustomStatus.departureFrame >= 0; }

	private:
		int64_t _startFrame;
		int _frames;

		void Record(std::vector<ProbeTraceFrame>& into, bool count, MarioState* marioState, Object* pyramid, Object* bully)
		{
			if constexpr (std::is_same_v<TMetricScript, BitfsScEndingPushes>)
			{
				const auto& metrics = this->GetMetrics(int64_t(this->GetCurrentFrame()));
				if (count && !metrics.played.empty())
				{
					CustomStatus.probedFrames++;
					CustomStatus.probeFrames.push_back(int64_t(this->GetCurrentFrame()));
					if (CustomStatus.played.empty())
						CustomStatus.played = metrics.played;
				}
			}
			else if constexpr (!std::is_same_v<TMetricScript, DefaultMetricScript<Sm64Resource>>)
			{
				const auto& metrics = this->GetMetrics(int64_t(this->GetCurrentFrame()));
				if (count && metrics.probed)
				{
					CustomStatus.probedFrames++;
					CustomStatus.probeSpeeds.push_back(metrics.probeSpeed);
					CustomStatus.probeActions.push_back(metrics.probeAction);
					CustomStatus.probeHeights.push_back(metrics.probeHeight);
					CustomStatus.probeCollisions.push_back(metrics.probeCollisions);
					CustomStatus.probeBullyHits.push_back(metrics.probeBullyHit ? 1 : 0);
					CustomStatus.probeInvinc.push_back(metrics.probeInvincTimer);
					CustomStatus.probeFrames.push_back(int64_t(this->GetCurrentFrame()));
					CustomStatus.probeIndices.push_back(metrics.probeIndex);
				}
				if (count)
				{
					CustomStatus.catches.push_back(metrics.catchPlacements);
					CustomStatus.targetNx.push_back(metrics.targetNx);
				}
				if (count && metrics.squishCancel)
					CustomStatus.squishCancels++;
			}

			ProbeTraceFrame f;
			f.frame = int64_t(this->GetCurrentFrame());
			f.marioX = marioState->pos[0];
			f.marioY = marioState->pos[1];
			f.marioZ = marioState->pos[2];
			f.marioVelY = marioState->vel[1];
			f.fSpd = marioState->forwardVel;
			f.faceYaw = marioState->faceAngle[1];
			f.action = marioState->action;
			f.nX = pyramid->oTiltingPyramidNormalX;
			f.nY = pyramid->oTiltingPyramidNormalY;
			f.nZ = pyramid->oTiltingPyramidNormalZ;
			f.bullyX = bully->oPosX;
			f.bullyY = bully->oPosY;
			f.bullyZ = bully->oPosZ;
			f.bullyFwd = bully->oForwardVel;
			f.bullyAction = bully->oAction;
			into.push_back(f);
		}
	};

	// The maintainer's uscx example movie (pyramid_-1945_northeast.m64, beside the config's
	// movie): the oscillations' last crossing at 4418, the departure over the -z edge at 4443,
	// the squish at 4450, which his bully hack cancels from the frame before (ROADMAP 4.11,
	// 2026-10-10; the frames here are the framework's, one more than the replay tool's).
	std::string ExampleMovie(const Configuration& config)
	{
		return (std::filesystem::path(config.M64Path).parent_path() / "pyramid_-1945_northeast.m64").string();
	}
	constexpr int64_t ExampleCrossing = 4418;

	BitfsScEndingArgs ExampleArgs()
	{
		BitfsScEndingArgs args;
		args.initialFrame = ExampleCrossing;
		args.oscQuadrant = 1;
		args.targetQuadrant = 2;
		args.platform = 84;
		args.targetGiven = false;
		args.squishEdgeX = 0;
		args.squishEdgeZ = -1;
		args.bully = 27;
		args.probeWindow = 10;
		return args;
	}
}

// The ending's squish probe (Scattershot_BitfsScEnding.hpp) writes the bully into game memory
// inside the metric script's sandbox, the one write hard rule 1 allows, on the frames after a
// departure the next frame's face squishes Mario on. On the maintainer's example movie it
// must find his cancel: the frame before the squish, and no other, probed, and Mario idle at
// the knockback's speed well above the lava from it. And it must leave no trace: the frames
// after it, advanced to and loaded back to, are byte for byte the plain replay's, the bully
// included; and it is deterministic, two runs reading the same from it (cost model off: the
// probe's own save is the only one).
TEST_CASE("sc-ending: the squish probe finds the maintainer's cancel and leaves the game as it found it")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");

	const int frames = 10;

	auto plain = TopLevelScriptBuilder<ProbeTrace<DefaultMetricScript<Sm64Resource>>>::Build(m64).ImportResource(&resources[0]).Run(ExampleCrossing, frames);
	REQUIRE_MESSAGE(plain.asserted, "the movie never leaves the platform");
	REQUIRE(plain.forward.size() == size_t(frames));
	CHECK(plain.forward == plain.reloaded);
	CHECK(plain.departureFrame == 4443);

	BitfsScEndingArgs args = ExampleArgs();
	auto probed = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(probed.asserted);
	CHECK(probed.departureFrame == plain.departureFrame);
	REQUIRE(probed.probedFrames == 1); // the frame before the squish, and no other
	CHECK(probed.probeFrames[0] == 4449);
	CHECK(probed.squishCancels == 1);
	CHECK(probed.probeActions[0] == ACT_IDLE);
	CHECK(std::fabs(probed.probeSpeeds[0]) >= args.squishMinSpeed);
	CHECK(probed.probeHeights[0] - BitfsScEndingMetrics::LavaHeight >= args.squishMinClearance);
	CHECK(probed.probeBullyHits[0] == 1); // the bully reached Mario
	CHECK(probed.probeInvinc[0] > 0);     // and its knockback took (the game sets the invincibility timer with it)
	CHECK(probed.forward == plain.forward);
	CHECK(probed.reloaded == plain.forward);

	auto again = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(again.asserted);
	CHECK(again.probeSpeeds == probed.probeSpeeds);
	CHECK(again.squishCancels == probed.squishCancels);
	CHECK(again.forward == plain.forward);

	char line[320];
	std::snprintf(line, sizeof(line), "departure at frame %lld (Mario in 0x%08X %s); the catch read as %d %d %d %d %d %d %d %d %d %d; probed at frame %lld: Mario in 0x%08X %s at speed %.1f, %.1f above the lava, %d object(s) on him, the bully %d, invincibility %d",
		(long long)probed.departureFrame, unsigned(plain.forward[0].action), Sm64ActionName(plain.forward[0].action),
		probed.catches[0], probed.catches[1], probed.catches[2], probed.catches[3], probed.catches[4], probed.catches[5], probed.catches[6], probed.catches[7], probed.catches[8], probed.catches[9],
		(long long)probed.probeFrames[0], unsigned(probed.probeActions[0]), Sm64ActionName(probed.probeActions[0]), double(probed.probeSpeeds[0]),
		double(probed.probeHeights[0] - BitfsScEndingMetrics::LavaHeight), probed.probeCollisions[0], probed.probeBullyHits[0], probed.probeInvinc[0]);
	MESSAGE(line);
}

// Without a target (the maintainer, 2026-10-06), the ending conserves the hand-over's own
// lattice: the metric measures the error against the normal of the frame after
// initialFrame and carries that reference, so it reads the same on every later frame while
// the normal itself moves a step a frame, and the probe runs on the frames the face catches
// him on, whatever the normal. With a target, the normal the probe reads on the cancel's
// frame, the probe runs only where the target is within a step on both axes, and finds the
// cancel there.
TEST_CASE("sc-ending: without a target the error is measured against the hand-over; with one the probe runs where the target is")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	std::vector<Sm64Resource*> pointers { &resources[0] };
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");

	const int frames = 10;

	auto plain = TopLevelScriptBuilder<ProbeTrace<DefaultMetricScript<Sm64Resource>>>::Build(m64).ImportResource(&resources[0]).Run(ExampleCrossing, frames);
	REQUIRE(plain.asserted);

	BitfsScEndingArgs args = ExampleArgs();
	auto probed = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(probed.asserted);
	REQUIRE(probed.probedFrames == 1);
	CHECK(probed.forward == plain.forward);
	CHECK(probed.reloaded == plain.forward);
	REQUIRE(probed.targetNx.size() == size_t(frames));
	for (float reference : probed.targetNx)
		CHECK(reference == probed.targetNx[0]); // one reference, carried
	CHECK(probed.targetNx[0] != plain.forward[1].nX); // and not the frame's own normal, which has stepped on

	// The target: the normal the probe read on the cancel's frame, the frame after the one it
	// ran on. The probe runs there and finds the cancel; a target a step further, which the
	// fall never reaches with the squish, finds none.
	const size_t cancelIndex = size_t(probed.probeFrames[0] + 1 - probed.departureFrame);
	REQUIRE(cancelIndex < plain.forward.size());
	args.targetGiven = true;
	args.targetNx = plain.forward[cancelIndex].nX;
	args.targetNz = plain.forward[cancelIndex].nZ;
	auto pinned = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(pinned.asserted);
	REQUIRE(pinned.probedFrames == 1);
	CHECK(pinned.probeFrames[0] == probed.probeFrames[0]);
	CHECK(pinned.squishCancels == 1);
	CHECK(pinned.forward == plain.forward);

	args.targetNx = plain.forward[cancelIndex + 2].nX;
	args.targetNz = plain.forward[cancelIndex + 2].nZ;
	auto missed = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(missed.asserted);
	CHECK(missed.probedFrames == 0);
	CHECK(missed.squishCancels == 0);
	CHECK(missed.forward == plain.forward);
}

namespace
{
	// Mario at the squish edge, a frame at a time: what the ending's leave and the moves after
	// it rest on (NutStop, NutLand, StrainBack).
	struct EdgeFrame
	{
		int64_t frame = 0;
		uint32_t action = 0;
		float y = 0;
		float fSpd = 0;
		bool onPlatform = false; // the pyramid is his platform at the frame's end
		float outside = 0;       // past the squish edge by the frame's own face (negative: inside)
		float nX = 0;
	};

	// From the frame of a stop at the squish edge: one frame of a stick straight off the edge at
	// `magnitude` (none when 0), then neutral frames, each recorded.
	class EdgeTrace : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<EdgeFrame> frames;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		EdgeTrace(int64_t stopFrame, int frames, float magnitude, int outX, int outZ)
			: _stopFrame(stopFrame), _frames(frames), _magnitude(magnitude), _outX(outX), _outZ(outZ) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_stopFrame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Object* pyramid = &objectPool[84];
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			Record(marioState, pyramid);
			for (int k = 0; k < _frames; k++)
			{
				Inputs inputs(0, 0, 0);
				if (k == 0 && _magnitude > 0.0f)
				{
					auto stick = Inputs::GetClosestInputByYawHau(atan2s(float(_outZ), float(_outX)), _magnitude, camera->yaw);
					inputs = Inputs(0, stick.first, stick.second);
				}
				AdvanceFrameWrite(inputs);
				Record(marioState, pyramid);
				if (MarioDeath::IsDying(*marioState))
					break;
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _stopFrame;
		int _frames;
		float _magnitude;
		int _outX;
		int _outZ;

		void Record(MarioState* marioState, Object* pyramid)
		{
			const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
			EdgeFrame f;
			f.frame = int64_t(GetCurrentFrame());
			f.action = marioState->action;
			f.y = marioState->pos[1];
			f.fSpd = marioState->forwardVel;
			f.onPlatform = marioState->marioObj->platform == pyramid;
			f.outside = face.Out(_outX, _outZ, marioState->pos[0], marioState->pos[2]) - face.EdgeOut(_outX, _outZ, marioState->pos[0], marioState->pos[2]);
			f.nX = pyramid->oTiltingPyramidNormalX;
			CustomStatus.frames.push_back(f);
		}
	};

	const EdgeFrame& FrameAt(const std::vector<EdgeFrame>& frames, int64_t frame)
	{
		for (const EdgeFrame& f : frames)
		{
			if (f.frame == frame)
				return f;
		}
		throw std::runtime_error("no frame " + std::to_string(frame) + " in the trace");
	}
}

// What the game does at the squish edge (ROADMAP 4.11, 2026-10-17), on the maintainer's
// northeast example from its landing stop at 4442, 4 units inside the -z edge with no speed.
// Standing still, the platform's carry moves Mario with it but the edge sweeps outward
// faster, so he drifts inward every frame and never leaves: a wait for the displacement is
// no leave here. A one-frame stick off the edge at 4 steps him off, the sweep covers him on
// the next frame while he is just under the top and he lands, his forward speed steps him
// off again on the third landing frame, he lands once more, and the landing stop then zeroes
// his speed with him inside: two touches, no leave. At 8 he lands on his first two air
// frames and steps off again at once each time, escapes the sweep on the third, falls seven
// frames and reaches the lava 11 units outside the edge, not squished. Each frame on the
// platform steps the normal's x toward him, each frame off it toward flat.
TEST_CASE("sc-ending: at the squish edge a stopped Mario is carried inward, a slow leave touches down and a fast one escapes")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");
	const int64_t stop = 4442;

	auto still = TopLevelScriptBuilder<EdgeTrace>::Build(m64).ImportResource(&resources[0]).Run(stop, 28, 0.0f, 0, -1);
	REQUIRE(still.frames.size() == 29u);
	CHECK(still.frames.front().action == ACT_FREEFALL_LAND_STOP);
	CHECK(still.frames.front().fSpd == 0.0f);
	CHECK(still.frames.front().outside < -3.0f);
	CHECK(still.frames.front().outside > -5.0f);
	for (size_t i = 1; i < still.frames.size(); i++)
	{
		CHECK(still.frames[i].onPlatform);
		CHECK(still.frames[i].outside < still.frames[i - 1].outside - 0.5f); // the carry: inward, over half a unit a frame
		CHECK(still.frames[i].outside > still.frames[i - 1].outside - 1.2f);
	}
	CHECK(still.frames.back().action == ACT_IDLE);

	auto slow = TopLevelScriptBuilder<EdgeTrace>::Build(m64).ImportResource(&resources[0]).Run(stop, 28, 4.0f, 0, -1);
	REQUIRE(slow.frames.size() == 29u);
	CHECK(FrameAt(slow.frames, 4443).action == ACT_WALKING);
	CHECK(FrameAt(slow.frames, 4444).action == ACT_FREEFALL);
	CHECK(FrameAt(slow.frames, 4445).action == ACT_FREEFALL_LAND);
	CHECK(FrameAt(slow.frames, 4447).action == ACT_FREEFALL_LAND);
	CHECK(FrameAt(slow.frames, 4448).action == ACT_FREEFALL);
	CHECK(FrameAt(slow.frames, 4449).action == ACT_FREEFALL_LAND);
	CHECK(FrameAt(slow.frames, 4453).action == ACT_FREEFALL_LAND_STOP);
	CHECK(FrameAt(slow.frames, 4453).fSpd == 0.0f);
	for (int64_t frame = 4453; frame <= 4470; frame++)
		CHECK(FrameAt(slow.frames, frame).onPlatform);

	auto fast = TopLevelScriptBuilder<EdgeTrace>::Build(m64).ImportResource(&resources[0]).Run(stop, 28, 8.0f, 0, -1);
	REQUIRE(FrameAt(fast.frames, 4457).frame == 4457);
	CHECK(FrameAt(fast.frames, 4443).action == ACT_FREEFALL);
	CHECK(FrameAt(fast.frames, 4444).action == ACT_FREEFALL_LAND);
	CHECK(FrameAt(fast.frames, 4445).action == ACT_FREEFALL);
	CHECK(FrameAt(fast.frames, 4446).action == ACT_FREEFALL_LAND);
	for (int64_t frame = 4447; frame <= 4455; frame++)
	{
		CHECK(FrameAt(fast.frames, frame).action == ACT_FREEFALL);
		CHECK(!FrameAt(fast.frames, frame).onPlatform);
	}
	CHECK(FrameAt(fast.frames, 4456).y == BitfsScEndingMetrics::LavaHeight);
	CHECK(FrameAt(fast.frames, 4456).action != ACT_SQUISHED);
	CHECK(FrameAt(fast.frames, 4456).outside > 10.0f);
	// The normal's x steps toward Mario after a frame on the platform and toward flat after one off it.
	for (int64_t frame = 4443; frame <= 4449; frame++)
	{
		const float step = FrameAt(fast.frames, frame).nX - FrameAt(fast.frames, frame - 1).nX;
		CHECK(std::fabs(step - (FrameAt(fast.frames, frame - 1).onPlatform ? 0.01f : -0.01f)) < 0.0005f);
	}
}

namespace
{
	// A stick played at a frame of a movie: the game's result against the model's.
	struct AirCheck
	{
		int8_t sx = 0, sy = 0;
		bool modelPlays = false; // the model plays the frame (a walk's dive needs B and a stick over 48 raw)
		bool same = true;
		uint32_t gameAction = 0, modelAction = 0;
		float gameX = 0, modelX = 0, gameY = 0, modelY = 0, gameZ = 0, modelZ = 0;
		float gameSpeed = 0, modelSpeed = 0, gameVy = 0, modelVy = 0;
		bool gamePlatform = false, modelPlatform = false;
		bool gameUnderFace = false; // the game's frame left Mario inside the top's square with the top not his floor: under the face, whose sides are ceilings there
	};

	// From a frame of a movie: a grid of sticks (64 yaws at 5 magnitudes, and neutral), each
	// played in the game for one frame with the buttons asked for, against the model's frame
	// from the same state (BitfsScEndingMetrics::AirStep).
	class AirGrid : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<AirCheck> checks;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		AirGrid(int64_t frame, uint16_t buttons) : _frame(frame), _buttons(buttons) {}

		bool validation() override { return true; }
		bool execution() override
		{
			using AirStep = BitfsScEndingMetrics::AirStep;
			LongLoad(_frame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Object* pyramid = &objectPool[84];
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			const auto mario = AirStep::Mario::Of(marioState, pyramid);
			const auto model = AirStep::Pyramid::Of(pyramid);
			std::vector<std::pair<int8_t, int8_t>> sticks { { 0, 0 } };
			for (int yaw = 0; yaw < 65536; yaw += 1024)
			{
				for (float magnitude : { 4.0f, 8.0f, 16.0f, 24.0f, 32.0f })
					sticks.push_back(Inputs::GetClosestInputByYawHau(int16_t(yaw), magnitude, camera->yaw));
			}
			for (auto stick : sticks)
			{
				AirCheck check;
				check.sx = stick.first;
				check.sy = stick.second;
				auto predicted = mario;
				auto predictedPyramid = model;
				const auto intended = stick == std::pair<int8_t, int8_t>(0, 0)
					? std::pair<int16_t, float>(marioState->faceAngle[1], 0.0f)
					: Inputs::GetIntendedYawMagFromInput(stick.first, stick.second, camera->yaw);
				check.modelPlays = AirStep::Frame(predicted, predictedPyramid, intended.first, intended.second, (_buttons & Buttons::B) != 0);
				ExecuteAdhoc([&]()
					{
						AdvanceFrameWrite(Inputs(_buttons, stick.first, stick.second));
						check.gameAction = marioState->action;
						check.gameX = marioState->pos[0];
						check.gameY = marioState->pos[1];
						check.gameZ = marioState->pos[2];
						check.gameSpeed = marioState->forwardVel;
						check.gameVy = marioState->vel[1];
						check.gamePlatform = marioState->marioObj->platform == pyramid;
						const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
						bool inside = marioState->floor == nullptr || marioState->floor->object != pyramid;
						for (const auto& side : { std::pair<int, int>(1, 0), std::pair<int, int>(-1, 0), std::pair<int, int>(0, 1), std::pair<int, int>(0, -1) })
							inside = inside && face.EdgeOut(side.first, side.second, marioState->pos[0], marioState->pos[2]) - face.Out(side.first, side.second, marioState->pos[0], marioState->pos[2]) > -1.0f;
						check.gameUnderFace = inside;
						return true;
					});
				if (check.modelPlays)
				{
					check.modelAction = predicted.action;
					check.modelX = predicted.x;
					check.modelY = predicted.y;
					check.modelZ = predicted.z;
					check.modelSpeed = predicted.forwardVel;
					check.modelVy = predicted.vy;
					check.modelPlatform = predicted.onPlatform;
					check.same = check.gameAction == check.modelAction && check.gameX == check.modelX && check.gameY == check.modelY && check.gameZ == check.modelZ
						&& check.gameSpeed == check.modelSpeed && check.gameVy == check.modelVy && check.gamePlatform == check.modelPlatform;
				}
				else
					check.same = check.gameAction == ACT_MOVE_PUNCHING; // the game punched: a stick too small for the dive
				CustomStatus.checks.push_back(check);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _frame;
		uint16_t _buttons;
	};
}

// The air model is the game, bit for bit (ROADMAP 4.11, 2026-10-21): at every frame of both
// example movies' dive recovers, the dive's frame (B on the walk), the rollout's press on the
// slide after the pause, the rollout's air frames and the landing, each of 321 sticks played
// in the game gives the model's position, speed, vertical speed, action and platform exactly,
// and the sticks too small for a dive punch, which the model refuses.
TEST_CASE("sc-ending: the air model is the game's at every dive recover frame of the example movies")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	const fs::path movies = fs::path(config.M64Path).parent_path();
	const std::string uscz = (movies / "uscz_pyramid_-1945_southeast_-p15259_p82917_p41379.m64.m64").string();
	const std::string northeast = ExampleMovie(config);
	struct Case
	{
		std::string movie;
		int64_t frame;
		uint16_t buttons;
	};
	const Case cases[] = {
		{ uscz, 3465, Buttons::B }, { uscz, 3469, Buttons::B }, { uscz, 3470, 0 }, { uscz, 3471, 0 }, { uscz, 3472, 0 },
		{ northeast, 4433, Buttons::B }, { northeast, 4437, Buttons::B }, { northeast, 4438, 0 }, { northeast, 4439, 0 }, { northeast, 4440, 0 },
	};
	for (const Case& c : cases)
	{
		M64 m64(c.movie);
		REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie: ", c.movie);
		auto status = TopLevelScriptBuilder<AirGrid>::Build(m64).ImportResource(&resources[0]).Run(c.frame, c.buttons);
		REQUIRE(status.checks.size() == 321u);
		int played = 0;
		int mismatches = 0;
		const AirCheck* first = nullptr;
		for (const AirCheck& check : status.checks)
		{
			played += check.modelPlays ? 1 : 0;
			if (!check.same)
			{
				mismatches++;
				if (first == nullptr)
					first = &check;
			}
		}
		CHECK_MESSAGE(mismatches == 0, "frame ", c.frame, " of ", c.movie, ": ", mismatches, " sticks differ from the model; the first, (", int(first->sx), ", ", int(first->sy), "): game action ",
			first->gameAction, " at (", first->gameX, ", ", first->gameY, ", ", first->gameZ, ") speed ", first->gameSpeed, " vy ", first->gameVy, " platform ", first->gamePlatform,
			"; model action ", first->modelAction, " at (", first->modelX, ", ", first->modelY, ", ", first->modelZ, ") speed ", first->modelSpeed, " vy ", first->modelVy, " platform ", first->modelPlatform);
		// The dive's frame: about half the grid's sticks are too small for a dive and punch.
		if (c.buttons == Buttons::B && (c.frame == 3465 || c.frame == 4433))
			CHECK(played == 164);
		else
			CHECK(played == 321);
	}
}

namespace
{
	// From a frame of a movie: the inputs given, one a frame, each frame's action and speed
	// recorded.
	class StopTrace : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<std::pair<uint32_t, float>> frames; // action, forward speed after each input
			std::vector<std::array<float, 4>> positions;     // x, y, z and whether the pyramid is his platform, after each input
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		StopTrace(int64_t frame, std::vector<Inputs> inputs) : _frame(frame), _inputs(std::move(inputs)) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_frame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			for (const Inputs& inputs : _inputs)
			{
				AdvanceFrameWrite(inputs);
				CustomStatus.frames.emplace_back(marioState->action, marioState->forwardVel);
				Object* objectPool = (Object*)(ReadState("gObjectPool"));
				CustomStatus.positions.push_back({ marioState->pos[0] + 1945.0f, marioState->pos[1] + 3071.0f, marioState->pos[2] + 715.0f, marioState->marioObj->platform == &objectPool[84] ? 1.0f : 0.0f });
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _frame;
		std::vector<Inputs> _inputs;
	};
}

// A landing stop's first frame still carries the landing's speed (ROADMAP 4.11, 2026-10-21):
// the game reads the stick before the stop zeroes the speed, so a stick on that frame cancels
// the stop into a walk at the landing's speed, and the quickturn, the smallest stick into a
// walk under a unit of speed and then idle, is from the stop's second frame. The northeast
// movie's landing at 4441, 46 of speed, 4 units inside the -z edge: the walk at 46 runs off
// it in the same frame.
TEST_CASE("sc-ending: a stick on a landing stop's first frame keeps the landing's speed; the quickturn is from its second")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");
	const int16_t cameraYaw = -24576; // the movie's camera at the landing
	auto least = Inputs::GetClosestInputByYawHau(cameraYaw, std::nextafter(0.0f, 1.0f), cameraYaw);
	const Inputs stick(0, least.first, least.second);
	const Inputs neutral(0, 0, 0);

	auto first = TopLevelScriptBuilder<StopTrace>::Build(m64).ImportResource(&resources[0]).Run(4441, std::vector<Inputs> { stick, neutral });
	REQUIRE(first.frames.size() == 2u);
	CHECK(first.frames[0].first != ACT_FREEFALL_LAND_STOP); // the walk at the landing's speed, which runs off the -z edge in the same frame
	CHECK(first.frames[0].second > 40.0f);
	CHECK(first.frames[1].first != ACT_IDLE);

	auto second = TopLevelScriptBuilder<StopTrace>::Build(m64).ImportResource(&resources[0]).Run(4441, std::vector<Inputs> { neutral, stick, neutral });
	REQUIRE(second.frames.size() == 3u);
	CHECK(second.frames[0].first == ACT_FREEFALL_LAND_STOP);
	CHECK(second.frames[0].second == 0.0f);
	CHECK(second.frames[1].first == ACT_WALKING);
	CHECK(second.frames[1].second < 1.0f); // the walk's first frame at the smallest stick: under a unit of speed
	CHECK(second.frames[2].first == ACT_IDLE);
}

// The punch from a landing stop (ROADMAP 4.11, 2026-10-21): B on the stop's first frame, the
// landing's speed still there, cancels the stop into the standing punch, whose frames step
// the punch's own 10, 7, 5 and 3 in the facing. The northeast movie's landing at 4441 faces
// -z about 7 units inside the -z edge. The punch alone never falls: a ground step past an
// edge more than 100 above the lava takes one quarter step and stops, the punch ignores
// that it left the ground, and the edge sweeps outward about 3.5 a frame, so by the next
// frame it is under him again; he moves 2 to 4 a frame beside it at the platform's height,
// still punching, the pyramid his platform again on the third frame. The punch cancel, a
// full stick at the facing on the punch's second frame, is a walk that keeps the punch's
// speed, and the walk's step off the edge is the fall.
TEST_CASE("sc-ending: a punch from a landing stop steps 10, then 7, and never falls off the sweeping edge; the punch cancel's walk does")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");
	const int16_t cameraYaw = -24576;
	const Inputs punch(Buttons::B, 0, 0);
	const Inputs neutral(0, 0, 0);
	auto facing = Inputs::GetClosestInputByYawHau(-28518, 32, cameraYaw); // the landing's facing
	const Inputs stick(0, facing.first, facing.second);

	// The punch held through: 10, 7, 5, 3, all on the ground beside the edge, none a fall.
	auto held = TopLevelScriptBuilder<StopTrace>::Build(m64).ImportResource(&resources[0]).Run(4441, std::vector<Inputs> { punch, neutral, neutral, neutral });
	REQUIRE(held.frames.size() == 4u);
	const float speeds[4] = { 10.0f, 7.0f, 5.0f, 3.0f };
	for (size_t i = 0; i < 4; i++)
	{
		CHECK(held.frames[i].first == ACT_PUNCHING);
		CHECK(held.frames[i].second == speeds[i]);
		CHECK(held.positions[i][1] > 120.0f); // the platform's height above the lava, never the fall
		CHECK(held.positions[i][2] < -200.0f); // past the -z edge's line of the landing frame
	}
	CHECK(held.positions[0][3] == 0.0f); // past the edge: not his platform on the first frame
	CHECK(held.positions[2][3] == 1.0f); // the edge swept under him: his platform again

	// The punch cancel: the punch's frame, then the stick held, a walk at the punch's speed or
	// more that steps off, and the fall, which the sweeping edge may catch once or twice on
	// its way (a touch down that his speed steps off again, as the walk-off at 8 above has)
	// before he is clear of it and falling.
	auto cancel = TopLevelScriptBuilder<StopTrace>::Build(m64).ImportResource(&resources[0]).Run(4441, std::vector<Inputs> { punch, stick, stick, stick, stick, stick, stick, stick });
	REQUIRE(cancel.frames.size() == 8u);
	CHECK(cancel.frames[0].first == ACT_PUNCHING);
	CHECK(cancel.frames[0].second == 10.0f);
	const bool walkingOrAir = cancel.frames[1].first == ACT_WALKING || (cancel.frames[1].first & ACT_FLAG_AIR) != 0;
	CHECK(walkingOrAir);
	CHECK(cancel.frames[1].second > 9.0f);
	CHECK(cancel.frames[1].second < 13.0f);
	std::string trace;
	for (size_t i = 0; i < cancel.frames.size(); i++)
		trace += std::string(Sm64ActionName(cancel.frames[i].first)) + " " + std::to_string(cancel.frames[i].second) + " at " + std::to_string(cancel.positions[i][1]) + "; ";
	INFO("the frames after B and the stick held: ", trace);
	CHECK(cancel.frames.back().first == ACT_FREEFALL);
	CHECK(cancel.positions.back()[1] < 110.0f); // clear of the edge and falling
}

// The dive in the air (ROADMAP 4.11, 2026-10-21): B on a fall is a dive that adds 15 to the
// speed along the facing, 48 at most, and keeps the fall's vertical speed and the facing. The
// maintainer's third example, SingleBullyBlueprint2024.m64, leaves a landing stop at 8 and
// dives in the air on its second fall frame, 3584 to 3585, at 21.7, falling at 8.
TEST_CASE("sc-ending: B on a fall is a dive at the fall's speed plus 15, the vertical speed kept")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64((fs::path(config.M64Path).parent_path() / "SingleBullyBlueprint2024.m64").string());
	REQUIRE_MESSAGE(m64.load(), "the third example movie is not beside the config's movie");
	const Inputs dive(Buttons::B, 0, 0);
	const Inputs neutral(0, 0, 0);
	auto trace = TopLevelScriptBuilder<StopTrace>::Build(m64).ImportResource(&resources[0]).Run(3584, std::vector<Inputs> { dive, neutral });
	REQUIRE(trace.frames.size() == 2u);
	CHECK(trace.frames[0].first == ACT_DIVE);
	CHECK(trace.frames[0].second > 20.0f); // 6.44 at the fall, plus 15, less the air's drag
	CHECK(trace.frames[0].second < 22.0f);
	CHECK(trace.positions[0][1] < 103.0f); // the fall went on: 8 down from 110.6 above the lava, no rise
	CHECK(trace.frames[1].first == ACT_DIVE);
}

namespace
{
	// The maintainer's fourth example (pyramid_-1945_southwest_-p35726_p87575_-p20781.m64,
	// beside the config's movie; 2026-11-19): the uscx example turned half a turn. The
	// oscillations in corner 3, their last crossing at 4418 with the normal (-0.207, -0.498),
	// the final run along the -x edge into corner 4, the dive recover's landing at 4441, the
	// leave over the +z edge at 4443 where the edge stands 116 above the lava, a fall that
	// moves 54 units sideways up the edge, and the squish at 4450 with the normal the file's name
	// carries, the side's normal y at -0.499; no bully in the movie.
	fs::path SouthwestMovie(const PipelineConfig& pipeline)
	{
		return pipeline.m64.parent_path() / "pyramid_-1945_southwest_-p35726_p87575_-p20781.m64";
	}
	constexpr int64_t SouthwestCrossing = 4418;
	constexpr int64_t SouthwestLeave = 4443;
	constexpr int64_t SouthwestCatch = 4449;

	// The export cases' search, the ending from the last crossing above, ends when it has found
	// ExportSquishCancels squish cancels or fired ExportShots shots. A fixed number of shots
	// made those cases pass or fail by luck. How many shots a seed needs changes with every
	// change to the ending's moves, and it varies widely: over 30 seeds, the tenth squish
	// cancel came after 43 to 2,666 shots, within about 700 for half of them, and in 300
	// shots 3 to 5 seeds of the 30 found none. Seed 6 found 11 in 300 shots, then none once the
	// C-up move gave Mario first person. That change left the spread over the 30 seeds as it
	// was (2026-12-09; ROADMAP 4.11, "The C-up move never put Mario in first person").
	constexpr int ExportShots = 3000;
	constexpr int ExportSquishCancels = 10;

	BitfsScEndingArgs SouthwestArgs()
	{
		BitfsScEndingArgs args;
		args.initialFrame = SouthwestCrossing;
		args.oscQuadrant = 3;
		args.targetQuadrant = 4;
		args.platform = 84;
		args.targetGiven = false;
		args.squishEdgeX = 0;
		args.squishEdgeZ = 1;
		args.bully = 27;
		args.probeWindow = 10;
		return args;
	}

	// The ending's search with the source movie's own inputs for its moves up to a frame, and
	// its own moves from that frame on: every frame is judged by the stage's validation, its
	// metric script and its probe, as a pellet's frames are.
	class ReplayedEnding : public Scattershot_BitfsScEnding
	{
	public:
		ReplayedEnding(Alias_Scattershot_BitfsScEnding& scattershot, const BitfsScEndingArgs& args, int64_t replayBefore)
			: Scattershot_BitfsScEnding(scattershot, args), _replayBefore(replayBefore) {}

		bool ApplyMovement() override
		{
			if (int64_t(GetCurrentFrame()) >= _replayBefore)
				return Scattershot_BitfsScEnding::ApplyMovement();
			AdvanceFrameWrite(GetInputs(int64_t(GetCurrentFrame())));
			return true;
		}

	private:
		int64_t _replayBefore;
	};

	// The ending's search from a frame of a movie on the game, one thread, deterministic: the
	// movie's inputs before `replayBefore`, the stage's moves after, run as the thread class
	// given, ReplayedEnding or one derived from it.
	template <class TEnding, class... TMore>
	std::vector<ScattershotSolution<BitfsScEndingSolution>> RunEndingAs(LibSm64& resource, const fs::path& movie, int64_t startFrame, const BitfsScEndingArgs& args, int64_t replayBefore, int maxShots, int maxSolutions, TMore... more)
	{
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		pipeline.threads = 1;
		pipeline.outputDirectory = TestOutputDirectory();
		StageConfig stage = StageOfType(pipeline, "sc-ending");
		stage.m64 = movie;
		stage.startFrame = startFrame;
		stage.scattershot["deterministic"] = true;
		stage.scattershot["csvSamplePeriod"] = 1000000; // a CSV of the rows the ending forces, in the test directory
		stage.scattershot["seed"] = 6;
		stage.scattershot["pelletsPerShot"] = 200;
		stage.scattershot["pelletMaxScripts"] = 40; // the fourth example's crossing to its catch is 31 frames: one pellet replays them all
		stage.scattershot["pelletMaxFrameDistance"] = 50;
		stage.scattershot["maxConsecutiveFailedPellets"] = 10;
		stage.scattershot["maxShots"] = maxShots;
		stage.scattershot["maxSolutions"] = maxSolutions;
		Configuration config = pipeline.ScattershotConfiguration(stage);
		return Scattershot_BitfsScEnding::ConfigureScattershot(config)
			.ImportResourcePerThread([&](int) -> Sm64Resource* { return &resource; })
			.ConfigureMetricScript(args)
			.template Run<TEnding>(args, replayBefore, more...); // the chain's type depends on the lambda above, a dependent type inside this template
	}

	// That search from the fourth example's last crossing.
	template <class TEnding, class... TMore>
	std::vector<ScattershotSolution<BitfsScEndingSolution>> RunSouthwestAs(LibSm64& resource, const BitfsScEndingArgs& args, int64_t replayBefore, int maxShots, int maxSolutions, TMore... more)
	{
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		return RunEndingAs<TEnding>(resource, SouthwestMovie(pipeline), SouthwestCrossing, args, replayBefore, maxShots, maxSolutions, more...);
	}

	std::vector<ScattershotSolution<BitfsScEndingSolution>> RunSouthwest(LibSm64& resource, const BitfsScEndingArgs& args, int64_t replayBefore, int maxShots)
	{
		return RunSouthwestAs<ReplayedEnding>(resource, args, replayBefore, maxShots, 1);
	}
}

// The stage accepts the maintainer's fourth example (ROADMAP 4.11, 2026-11-20): with the
// movie's own inputs for its moves from the last crossing on, every frame passes the stage's
// validation and the probe finds the squish cancel on the frame before the movie's squish.
// The leave is the frame that failed before: Mario steps off where the edge stands 20 under
// the catch's window and moves sideways up it as he falls, and the rule on where the catch will
// come carried him along the edge by his velocity alone, about a unit a frame at the step
// off. It now asks whether the window is within what the air's controls can still reach.
TEST_CASE("sc-ending: the stage's rules accept the southwest example and its probe finds the squish cancel")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs args = SouthwestArgs();
	auto solutions = RunSouthwest(resources[0], args, std::numeric_limits<int64_t>::max(), 5);
	REQUIRE(solutions.size() == 1);
	const BitfsScEndingSolution& solution = solutions[0].data;
	CHECK(solution.approach == int(BitfsScEndingMetrics::Approach::DIVE_RECOVER));
	CHECK(solution.departureFrame == SouthwestLeave);
	CHECK(solution.squishFrame == SouthwestCatch);
	CHECK(solution.probeNormalX == doctest::Approx(-0.357264161).epsilon(0.000001)); // the normal in the movie's name
	CHECK(solution.probeNormalZ == doctest::Approx(-0.207810417).epsilon(0.000001));
	CHECK(std::fabs(solution.probeSpeed) >= args.squishMinSpeed);
	CHECK(solution.probeHeight - BitfsScEndingMetrics::LavaHeight >= args.squishMinClearance);
}

// A squish cancel's row back to its movie (docs/solutions-database.md, "Getting a row's
// movie"; ROADMAP 4.7). The fourth example's squish cancel, as the ending finds it with the
// movie's own inputs, made into a row with the values the database keeps of its state. The
// export replays it, finds that state bit for bit and writes the movie, and the movie played
// from the game's start reaches the same state. The movie ends with five seconds of no input
// after the row's inputs (ExportRow::PaddingFrames). A value one bit off, a frame off, a
// value missing, or a float the row holds more precisely than a float can be is named, alone,
// and no movie is written.
TEST_CASE("export-row: a squish cancel's row replays to its state and writes its movie; a value that differs is named")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = SouthwestMovie(pipeline);
	REQUIRE_MESSAGE(fs::exists(movie), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	auto found = RunSouthwest(resources[0], SouthwestArgs(), std::numeric_limits<int64_t>::max(), 5);
	REQUIRE(found.size() == 1);
	const BitfsScEndingSolution& squish = found[0].data;
	SolutionSet row;
	row.stage = "ending";
	row.type = "sc-ending";
	row.startFrame = SouthwestCrossing;
	row.setup = SolutionSetup { 84, 3, "x" };
	row.solutions.push_back(SolutionRecord { found[0].m64Diff, {
		{ "squishFrame", double(squish.squishFrame) }, { "marioX", squish.marioX }, { "marioY", squish.marioY }, { "marioZ", squish.marioZ },
		{ "fSpd", squish.fSpd }, { "ySpeed", squish.ySpeed }, { "faceYaw", double(squish.faceYaw) },
		{ "pyraNormX", squish.pyraNormX }, { "pyraNormY", squish.pyraNormY }, { "pyraNormZ", squish.pyraNormZ } } });
	CHECK(row.solutions[0].m64Diff.frames.begin()->first == uint64_t(SouthwestCrossing));
	CHECK(row.solutions[0].m64Diff.frames.rbegin()->first == uint64_t(squish.squishFrame - 1));

	// The solution's velocity over the ground (MarioXzVelocity.hpp; the maintainer,
	// 2026-12-07). Its x and z are the game's on the frame before the squish, read here by
	// playing the solution again. Its speed is their length, and its direction the game's own
	// atan2s of them.
	{
		M64 m64(movie);
		REQUIRE(m64.load());
		auto end = TopLevelScriptBuilder<SolutionEnd>::Build(m64).ImportResource(&resources[0]).Run(int64_t(SouthwestCrossing), found[0].m64Diff, 84);
		CHECK(end.frame == squish.squishFrame);
		CHECK(std::bit_cast<uint32_t>(squish.xSpeed) == std::bit_cast<uint32_t>(end.velX));
		CHECK(std::bit_cast<uint32_t>(squish.zSpeed) == std::bit_cast<uint32_t>(end.velZ));
		CHECK(squish.xzSpeed == std::sqrt(end.velX * end.velX + end.velZ * end.velZ));
		CHECK(squish.xzYaw == atan2s(end.velZ, end.velX));
		CHECK(squish.xzSpeed > 0);
	}

	const fs::path out = TestOutputDirectory() / "export-row.m64";
	fs::remove(out);
	std::vector<std::string> problems = ExportRowMovie(resources[0], movie, row, out);
	const std::string firstProblem = problems.empty() ? std::string() : problems.front();
	CHECK_MESSAGE(problems.empty(), firstProblem);
	REQUIRE(fs::exists(out));

	// The row's inputs end on the frame before the squish, and the movie goes on from there
	// with no input.
	{
		M64 written(out);
		REQUIRE(written.load());
		CHECK(written.frames.size() == size_t(squish.squishFrame + ExportRow::PaddingFrames));
		for (int64_t frame = squish.squishFrame; frame < squish.squishFrame + ExportRow::PaddingFrames; frame++)
		{
			REQUIRE(written.frames.contains(uint64_t(frame)));
			CHECK(written.frames.at(uint64_t(frame)) == Inputs());
		}
	}

	// The movie on its own: played from the game's start, the same state at the same frame.
	SolutionSet replay = row;
	replay.startFrame = squish.squishFrame;
	replay.solutions[0].m64Diff.frames.clear();
	CHECK(ExportRowMovie(resources[0], out, replay, TestOutputDirectory() / "export-row-again.m64").empty());

	auto problemsWith = [&](auto change)
	{
		SolutionSet changed = row;
		change(changed.solutions[0].metrics);
		fs::remove(out);
		std::vector<std::string> named = ExportRowMovie(resources[0], movie, changed, out);
		CHECK_FALSE(fs::exists(out));
		return named;
	};
	std::vector<std::string> named = problemsWith([&](std::map<std::string, double>& m) { m["marioX"] = double(std::nextafter(squish.marioX, INFINITY)); });
	REQUIRE(named.size() == 1);
	CHECK(named[0].starts_with("marioX: "));
	named = problemsWith([&](std::map<std::string, double>& m) { m["squishFrame"] += 1; });
	REQUIRE(named.size() == 1);
	CHECK(named[0].starts_with("squishFrame: "));
	named = problemsWith([&](std::map<std::string, double>& m) { m.erase("pyraNormY"); });
	REQUIRE(named.size() == 1);
	CHECK(named[0] == "pyraNormY: the row has none");
	named = problemsWith([&](std::map<std::string, double>& m) { m["fSpd"] = double(squish.fSpd) + 1e-12; });
	REQUIRE(named.size() == 1);
	CHECK(named[0].starts_with("fSpd: "));
}

namespace
{
	std::string FileBytes(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
	}
}

// A squish cancel's movie both ways (docs/solutions-database.md, "Getting a row's movie";
// ROADMAP 4.7): by a rerun of its stage, as `bitfs-turn --export-solution` makes it, and from
// its row's inputs, as `--export-row` does. The ending from the fourth example's last
// crossing, on the corner, one thread, deterministic, runs twice and keeps the same squish
// cancels in the same order, which is what a rerun rests on. Its last squish cancel is made
// into a movie both ways: each reaches the solution's state on the game bit for bit, and the
// two are the same file. A number past the last solution is named, and nothing is written.
TEST_CASE("export-solution: an ending run again keeps the same squish cancels, and a solution's movie is the one its row gives")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = SouthwestMovie(pipeline);
	REQUIRE_MESSAGE(fs::exists(movie), "the fourth example movie is not beside the config's movie");
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	StageConfig stage = StageOfType(pipeline, "sc-ending");
	stage.input.reset();
	stage.m64 = movie;
	stage.startFrame = SouthwestCrossing;
	stage.args.erase("initialFrame"); // the config reads it from its input; without one the stage starts from its own frame
	stage.args["targetQuadrant"] = 4;  // the corner the final run goes toward, which an input's oscillations would give
	stage.scattershot["deterministic"] = true;
	stage.scattershot["seed"] = 6;
	stage.scattershot["maxShots"] = ExportShots;
	stage.scattershot["maxSolutions"] = ExportSquishCancels;
	stage.scattershot["csvSamplePeriod"] = 1000000; // the rows the ending forces, in the test directory
	stage.visualize.reset(); // no viewer window from a test
	std::vector<LibSm64> games;
	OneResource(pipeline, games);
	std::shared_ptr<const BitfsCornerLevel> level;
	auto runStage = [&]()
	{
		StageResource on(games[0], pipeline, stage, level);
		StageContext context { pipeline, stage, on.pointers, games[0], nullptr };
		return RunStage(context);
	};
	const SolutionSet first = runStage();
	const SolutionSet second = runStage();
	REQUIRE(!first.solutions.empty());
	CHECK(first.ToJson() == second.ToJson());

	const size_t last = first.solutions.size() - 1;
	const fs::path bySolution = TestOutputDirectory() / "export-solution.m64";
	const fs::path byRow = TestOutputDirectory() / "export-solution-row.m64";
	fs::remove(bySolution);
	fs::remove(byRow);
	std::vector<std::string> problems = ExportSolutionMovie(games[0], movie, first, last, bySolution);
	const std::string firstProblem = problems.empty() ? std::string() : problems.front();
	CHECK_MESSAGE(problems.empty(), firstProblem);

	// The row as scripts/sc_db.py m64 hands it to --export-row: the solution's inputs and, as
	// its metrics, the state the database keeps of it.
	SolutionSet row;
	row.stage = first.stage;
	row.type = first.type;
	row.startFrame = first.startFrame;
	row.setup = first.setup;
	SolutionRecord record { first.solutions[last].m64Diff, {} };
	for (const char* name : { "squishFrame", "marioX", "marioY", "marioZ", "fSpd", "ySpeed", "faceYaw", "pyraNormX", "pyraNormY", "pyraNormZ" })
		record.metrics[name] = Metric(first.solutions[last], name);
	row.solutions.push_back(record);
	CHECK(ExportRowMovie(games[0], movie, row, byRow).empty());
	REQUIRE(fs::exists(bySolution));
	REQUIRE(fs::exists(byRow));
	CHECK(FileBytes(bySolution) == FileBytes(byRow));

	const fs::path none = TestOutputDirectory() / "export-solution-none.m64";
	fs::remove(none);
	problems = ExportSolutionMovie(games[0], movie, first, first.solutions.size(), none);
	REQUIRE(problems.size() == 1);
	CHECK(problems[0].ends_with("no solution " + std::to_string(first.solutions.size())));
	CHECK_FALSE(fs::exists(none));

	char line[160];
	std::snprintf(line, sizeof(line), "%zu squish cancel(s) in at most %d shots, the same on both runs; solution %zu's movie the same file both ways",
		first.solutions.size(), ExportShots, last);
	MESSAGE(line);
}

namespace
{
	// The knockback of a bully's push as the decomp works it out (interaction.c:
	// push_mario_out_of_object, then bully_knock_back_mario with init_bully_collision_data
	// and transfer_bully_speed), in the same 32-bit floats. From Mario as the frame starts
	// with him and the bully as the probe writes it: the angle of collision, and Mario's
	// facing and speed after the knockback. It leaves out the wall check of
	// push_mario_out_of_object: there is no wall beside the pyramid's top.
	struct Knockback
	{
		int16_t angle = 0;   // push_mario_out_of_object's pushAngle
		int16_t faceYaw = 0; // Mario after the knockback
		float speed = 0;
	};

	Knockback KnockBack(float marioX, float marioZ, float forwardVel, int16_t faceYaw, float bullyX, float bullyZ, float bullySpeed, int16_t bullyYaw, float bullyHitbox, float marioHitbox)
	{
		// The push: Mario set the two hitbox radii and the padding from the bully, on the
		// line from the bully to him.
		Knockback after;
		after.angle = atan2s(marioZ - bullyZ, marioX - bullyX);
		const float minDistance = bullyHitbox + marioHitbox + BitfsScEndingMetrics::PushPadding;
		const float pushedX = bullyX + minDistance * sins(uint16_t(after.angle));
		const float pushedZ = bullyZ + minDistance * coss(uint16_t(after.angle));

		// Each body's velocity, a negative speed turned round; then the speed along the line
		// between them handed from Mario to the bully, or the other way when Mario stands.
		struct Body
		{
			float posX;
			float posZ;
			float velX;
			float velZ;
			float ratio;
		};
		const auto body = [](float x, float z, float speed, int16_t yaw, float ratio)
		{
			if (speed < 0.0f)
			{
				speed *= -1.0f;
				yaw = int16_t(yaw + 0x8000);
			}
			return Body { x, z, speed * sins(uint16_t(yaw)), speed * coss(uint16_t(yaw)), ratio };
		};
		Body mario = body(pushedX, pushedZ, forwardVel, faceYaw, bullyHitbox * 3 / 53);
		Body bully = body(bullyX, bullyZ, bullySpeed, bullyYaw, 53.0f / bullyHitbox);
		const auto transfer = [](Body& one, Body& two)
		{
			const float rx = two.posX - one.posX;
			const float rz = two.posZ - one.posZ;
			const float projected1 = (rx * one.velX + rz * one.velZ) / (rx * rx + rz * rz);
			const float projected2 = (-rx * two.velX - rz * two.velZ) / (rx * rx + rz * rz);
			two.velX += two.ratio * projected1 * rx - projected2 * -rx;
			two.velZ += two.ratio * projected1 * rz - projected2 * -rz;
			one.velX += -projected1 * rx + one.ratio * projected2 * -rx;
			one.velZ += -projected1 * rz + one.ratio * projected2 * -rz;
		};
		if (forwardVel != 0.0f)
			transfer(mario, bully);
		else
			transfer(bully, mario);

		// Mario faces along his new velocity, at its speed. Where that is more than a quarter
		// turn from where he faced, he is turned round and the speed made negative.
		const int16_t newYaw = atan2s(mario.velZ, mario.velX);
		after.faceYaw = newYaw;
		after.speed = std::sqrt(mario.velX * mario.velX + mario.velZ * mario.velZ);
		const int16_t turn = int16_t(newYaw - faceYaw);
		if (turn < -0x4000 || turn > 0x4000)
		{
			after.faceYaw = int16_t(after.faceYaw + 0x8000);
			after.speed *= -1.0f;
		}
		return after;
	}

	// The small bully's hitbox and hurtbox radii (the decomp's sSmallBullyHitbox) and Mario's
	// hitbox radius, which the knockback and the push distances are made of.
	constexpr float SmallBullyHitbox = 73.0f;
	constexpr float SmallBullyHurtbox = 63.0f;
	constexpr float MarioHitbox = 37.0f;

	// A push step's distance, as the probe works it out for the small bully and Mario
	// (CatchPlacements) and as the database's table of pushes holds it (scripts/sc_db.py,
	// push_distances): PushCount steps from just over 52 to just under 115.
	float StepDistance(int step)
	{
		const float longest = SmallBullyHitbox + MarioHitbox + BitfsScEndingMetrics::PushPadding;
		const float farthest = longest - (longest - SmallBullyHurtbox) - BitfsScEndingMetrics::ReachMargin;
		const float nearest = BitfsScEndingMetrics::ReachMargin;
		const float behind = farthest - (farthest - nearest) * float(step) / float(BitfsScEndingMetrics::PushCount - 1);
		return longest - behind;
	}

	bool SameBits(float a, float b)
	{
		return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
	}

	bool SamePushes(const std::vector<BitfsScEndingPushes::Push>& a, const std::vector<BitfsScEndingPushes::Push>& b)
	{
		return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const BitfsScEndingPushes::Push& x, const BitfsScEndingPushes::Push& y)
			{
				return x.number == y.number && x.cancels == y.cancels && x.action == y.action && x.faceYaw == y.faceYaw
					&& SameBits(x.speed, y.speed) && SameBits(x.height, y.height) && SameBits(x.bullyX, y.bullyX) && SameBits(x.bullyZ, y.bullyZ);
			});
	}

	// Solutions replayed on a corner, each to its last frame, the frame before its squish:
	// the corner's record of Mario's last contact with the track platform there (the symbol
	// "trackPlatformContactIndex", -1 for none). It is what his own frames recorded, before
	// any push is played.
	class TrackPlatformRecords : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<int32_t> records; // one for each diff, in their order
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		TrackPlatformRecords(int64_t startFrame, const std::vector<const M64Diff*>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame); // leaves a save here (its own, or the run's start), to which every replay below returns by a load
			CustomStatus.records.reserve(_diffs.size());
			for (const M64Diff* diff : _diffs)
			{
				ExecuteAdhoc([&]()
					{
						Apply(*diff);
						CustomStatus.records.push_back(*static_cast<const int32_t*>(ReadState("trackPlatformContactIndex")));
						return true;
					});
			}
			return true;
		}
		bool assertion() override { return CustomStatus.records.size() == _diffs.size(); }

	private:
		int64_t _startFrame;
		const std::vector<const M64Diff*>& _diffs;
	};
}

// The export's probe (BitfsScEndingPushes; docs/solutions-database.md, "The bully pushes are
// stored"; ROADMAP 4.31). The ending's probe stops at the first push that cancels the squish;
// the export's plays every placement the catch offers. On the maintainer's example movie it
// first plays on the frame before the squish, as many placements as the ending's catch counts
// there. Its first push that cancels is the ending probe's, with Mario's action, speed and
// height after it the same bit for bit. It leaves no trace: the frames after it, advanced to
// and loaded back to, are the plain replay's (hard rule 1), and a second run reads the same.
// Each push's number is its step and its angle of collision, and its distance is the table's
// for its step. The angle is the one the game takes from Mario and the bully. For every push
// that cancels, the knockback worked out from the decomp's code gives Mario's facing and speed
// as the game leaves them, bit for bit, so the angle stored is the one the knockback read.
TEST_CASE("export-pushes: on the example's catch the export's probe plays every placement with the knockback's own angle, and leaves the game as it found it")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	Configuration config = pipeline.ScattershotConfiguration(pipeline.stages.at(0));
	M64 m64(ExampleMovie(config));
	REQUIRE_MESSAGE(m64.load(), "the example movie is not beside the config's movie");

	const int frames = 10;
	const BitfsScEndingArgs args = ExampleArgs();
	auto plain = TopLevelScriptBuilder<ProbeTrace<DefaultMetricScript<Sm64Resource>>>::Build(m64).ImportResource(&resources[0]).Run(ExampleCrossing, frames);
	REQUIRE(plain.asserted);
	auto ending = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingMetrics>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(ending.asserted);
	REQUIRE(ending.probedFrames == 1);
	REQUIRE(ending.squishCancels == 1);
	const size_t at = size_t(ending.probeFrames[0] - plain.departureFrame); // the frame before the squish, among the recorded ones
	REQUIRE(at < plain.forward.size());

	auto pushes = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingPushes>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(pushes.asserted);
	REQUIRE(!pushes.probeFrames.empty());
	CHECK(pushes.probeFrames[0] == ending.probeFrames[0]);
	CHECK(int(pushes.played.size()) == ending.catches[at]);
	CHECK(pushes.forward == plain.forward);
	CHECK(pushes.reloaded == plain.forward);

	const auto first = std::find_if(pushes.played.begin(), pushes.played.end(), [](const BitfsScEndingPushes::Push& push) { return push.cancels; });
	REQUIRE(first != pushes.played.end());
	CHECK(int(first - pushes.played.begin()) == ending.probeIndices[0]);
	CHECK(first->action == ending.probeActions[0]);
	CHECK(SameBits(first->speed, ending.probeSpeeds[0]));
	CHECK(SameBits(first->height, ending.probeHeights[0]));

	CHECK(pushes.bullyHitbox == SmallBullyHitbox);
	CHECK(pushes.marioHitbox == MarioHitbox);
	const ProbeTraceFrame& mario = plain.forward[at];
	REQUIRE(mario.frame == ending.probeFrames[0]);
	int cancels = 0;
	int lowStep = BitfsScEndingMetrics::PushCount;
	int highStep = -1;
	for (const BitfsScEndingPushes::Push& push : pushes.played)
	{
		CAPTURE(push.number);
		CHECK(push.number == BitfsScEndingPushes::Number(push.step, push.angle));
		CHECK(SameBits(push.distance, StepDistance(push.step)));
		const Knockback after = KnockBack(mario.marioX, mario.marioZ, mario.fSpd, mario.faceYaw, push.bullyX, push.bullyZ, args.bullySpeed, push.bullyYaw, SmallBullyHitbox, MarioHitbox);
		CHECK(after.angle == push.angle);
		if (!push.cancels)
			continue;
		cancels++;
		lowStep = std::min(lowStep, push.step);
		highStep = std::max(highStep, push.step);
		CHECK(push.action == ACT_IDLE);
		CHECK(after.faceYaw == push.faceYaw);
		CHECK(SameBits(after.speed, push.speed));
	}

	auto again = TopLevelScriptBuilder<ProbeTrace<BitfsScEndingPushes>>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(ExampleCrossing, frames);
	REQUIRE(again.asserted);
	CHECK(again.probeFrames == pushes.probeFrames);
	CHECK(SamePushes(again.played, pushes.played));
	CHECK(again.forward == plain.forward);

	char line[320];
	std::snprintf(line, sizeof(line), "the export's probe played %zu placements on frame %lld (on %d recorded frame(s) in all); %d pushes cancel the squish, steps %d to %d; the first is placement %d, the ending probe's",
		pushes.played.size(), (long long)pushes.probeFrames[0], pushes.probedFrames, cancels, lowStep, highStep, int(first - pushes.played.begin()));
	MESSAGE(line);
}

// The pushes of an ending run's squish cancels (WorkOutPushes, Stages.hpp; ROADMAP 4.31): the
// ending from the fourth example's last crossing, as the export-solution case runs it, then
// what the pipeline does after the search: the replay on the game (VerifyOnGame) and the
// pushes on the stage's own resource, here one corner. Each squish cancel's replay there is
// cancelled first by the push the search recorded. The same pushes are worked out on three
// copies of the game, whose threads each take every third squish cancel: the corner gives
// the game's pushes, bit for bit, and how the squish cancels are split among threads
// changes nothing. Each squish cancel carries its pushes,
// in ascending order and each once, as many as its pushCount, with its pushShortest and
// pushLongest the distances of its first and last push's step. A row of each, as
// scripts/sc_db.py m64 --push hands it to --export-row, plays the same pushes (RowPushes).
// Each push's angle is the one the game takes from Mario on the row's frame and the bully,
// and the decomp's knockback gives the facing and the speed the game leaves him with.
TEST_CASE("export-pushes: an ending run's squish cancels get the game's pushes on the corner, on one resource or three, and each row plays the same")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = SouthwestMovie(pipeline);
	REQUIRE_MESSAGE(fs::exists(movie), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> games;
	GameCopies(pipeline, 0, 1, games);
	std::vector<LibSm64> three;
	GameCopies(pipeline, 1, 3, three);
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	StageConfig stage = StageOfType(pipeline, "sc-ending");
	stage.input.reset();
	stage.m64 = movie;
	stage.startFrame = SouthwestCrossing;
	stage.args.erase("initialFrame"); // as in the export-solution case
	stage.args["targetQuadrant"] = 4;
	stage.scattershot["deterministic"] = true;
	stage.scattershot["seed"] = 6;
	stage.scattershot["maxShots"] = ExportShots;
	stage.scattershot["maxSolutions"] = ExportSquishCancels;
	stage.scattershot["csvSamplePeriod"] = 1000000;
	stage.visualize.reset();
	const float bullySpeed = float(stage.args.value("bullySpeed", double(BitfsScEndingArgs().bullySpeed)));

	std::shared_ptr<const BitfsCornerLevel> level;
	StageResource on(games[0], pipeline, stage, level);
	StageContext context { pipeline, stage, on.pointers, games[0], nullptr };
	SolutionSet set = RunStage(context);
	REQUIRE(!set.solutions.empty());
	CHECK(VerifyOnGame(context, set) == 0);
	const size_t found = set.solutions.size();
	SolutionSet onGame = set;
	CHECK_NOTHROW(WorkOutPushes(context, set)); // on the stage's corner, as the pipeline works them out
	// The same stage on the game: its resources are copies of the game, and its config says
	// so. The game keeps no record of Mario's contacts with the track platform, and the
	// pushes ask a resource for that record only where the stage's config says it has one
	// (RecordsTrackPlatformContacts, Stages.cpp).
	StageConfig gameStage = stage;
	gameStage.resource = "game";
	std::vector<Sm64Resource*> threeGames { &three[0], &three[1], &three[2] };
	const StageContext gameContext { pipeline, gameStage, threeGames, games[0], nullptr };
	CHECK_NOTHROW(WorkOutPushes(gameContext, onGame));
	REQUIRE(set.solutions.size() == found);
	REQUIRE(onGame.solutions.size() == found);
	CHECK(onGame.ToJson() == set.ToJson());

	size_t pushCount = 0;
	size_t played = 0;
	for (size_t i = 0; i < set.solutions.size(); i++)
	{
		CAPTURE(i);
		const SolutionRecord& record = set.solutions[i];
		REQUIRE(record.pushes.has_value());
		const std::vector<int32_t>& numbers = *record.pushes;
		REQUIRE(!numbers.empty());
		CHECK(std::adjacent_find(numbers.begin(), numbers.end(), [](int32_t a, int32_t b) { return a >= b; }) == numbers.end());
		CHECK(Metric(record, "pushCount") == double(numbers.size()));
		CHECK(Metric(record, "placementsPlayed") >= double(numbers.size()));
		CHECK(SameBits(float(Metric(record, "pushShortest")), StepDistance(numbers.front() / BitfsScEndingPushes::AnglesPerStep)));
		CHECK(SameBits(float(Metric(record, "pushLongest")), StepDistance(numbers.back() / BitfsScEndingPushes::AnglesPerStep)));
		pushCount += numbers.size();
		played += size_t(Metric(record, "placementsPlayed"));

		// The row as scripts/sc_db.py m64 hands it to --export-row: the inputs and, as its
		// metrics, the state the database keeps of the squish cancel.
		SolutionSet row;
		row.stage = set.stage;
		row.type = set.type;
		row.startFrame = set.startFrame;
		row.setup = set.setup;
		SolutionRecord rowRecord { record.m64Diff, {} };
		for (const char* name : { "squishFrame", "marioX", "marioY", "marioZ", "fSpd", "ySpeed", "faceYaw", "pyraNormX", "pyraNormY", "pyraNormZ" })
			rowRecord.metrics[name] = Metric(record, name);
		row.solutions.push_back(rowRecord);
		const auto sortedNumbers = [](const std::vector<BitfsScEndingPushes::Push>& pushes)
		{
			std::vector<int32_t> sorted;
			for (const BitfsScEndingPushes::Push& push : pushes)
				sorted.push_back(push.number);
			std::sort(sorted.begin(), sorted.end());
			sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
			return sorted;
		};
		const std::vector<BitfsScEndingPushes::Push> cancels = RowPushes(games[0], pipeline, stage, movie, row, nullptr);
		CHECK(sortedNumbers(cancels) == numbers);
		if (i == 0)
		{
			// The committed config names the ending's start frame from its hand-overs
			// ("initialFrame": "input:equilibriumFrame"), so a row's pushes are played with the
			// run's hand-overs as the stage's input: the same pushes.
			StageConfig fromInput = stage;
			fromInput.input = "handover";
			fromInput.args["initialFrame"] = "input:equilibriumFrame";
			SolutionSet handOver;
			handOver.stage = "handover";
			handOver.solutions.push_back(SolutionRecord { {}, { { "equilibriumFrame", double(SouthwestCrossing) } } });
			CHECK(sortedNumbers(RowPushes(games[0], pipeline, fromInput, movie, row, &handOver)) == numbers);
			CHECK_THROWS_WITH_AS(RowPushes(games[0], pipeline, fromInput, movie, row, nullptr), doctest::Contains("but the stage has no input"), std::exception);
		}

		const float x = float(Metric(record, "marioX"));
		const float z = float(Metric(record, "marioZ"));
		const float speed = float(Metric(record, "fSpd"));
		const int16_t face = int16_t(Metric(record, "faceYaw"));
		for (const BitfsScEndingPushes::Push& push : cancels)
		{
			CAPTURE(push.number);
			const Knockback after = KnockBack(x, z, speed, face, push.bullyX, push.bullyZ, bullySpeed, push.bullyYaw, SmallBullyHitbox, MarioHitbox);
			CHECK(after.angle == push.angle);
			CHECK(after.faceYaw == push.faceYaw);
			CHECK(SameBits(after.speed, push.speed));
		}
	}

	char line[240];
	std::snprintf(line, sizeof(line), "%zu squish cancel(s), every one kept on the game, with %.1f pushes each of %.1f placements played, the same on the corner and on three copies of the game; each row plays its pushes",
		set.solutions.size(), double(pushCount) / double(set.solutions.size()), double(played) / double(set.solutions.size()));
	MESSAGE(line);
}

// A bully push that takes Mario against the track platform (the maintainer, 2026-12-07;
// ROADMAP 4.28). A squish cancel says Mario touched the platform when any push that cancels
// its squish takes him against it: the search's own push, the first that cancels, or another
// the row lists. On the setups played so far the platform is nowhere near the squish, so no
// run has had such a push. This test puts the platform there.
//
// The stage is the ending from the fourth example's last crossing, as in the case above, run
// three times, each on a corner of its own. The first run is the stage as it is: the pushes
// of its squish cancels say where the bully lands Mario. Before each of the other two runs,
// and before any script, the track platform is written onto the corner so that it arrives
// beside the squish on the squish's frame. It moves 10 units a frame toward +x, on a track of
// the test's own, with a wall of its box facing +x. A wall pushes Mario out from 50 units, so
// the wall reaches him wherever his x is under the wall's x plus 50: the wall's line. The
// wall stands across the height the push's wall check is made at, 60 units above Mario's
// feet on the squish's frame.
//
// In the second run the line is put where only the longest pushes land him. The search's own
// push is the first that cancels the squish, which is the shortest there, and it lands him 55
// units or more short of the line. So the search sets no contact, and working out the pushes
// afterwards (WorkOutPushes) sets it. In the third run the line is put just past where the
// shortest push lands him, so the search's own push takes him against the wall, and the
// search sets the contact itself.
//
// The platform is in the way of more than the pushes there. Mario runs along the low end of
// the squish edge before he leaves it, and in the third run the wall passes through that
// place, so some squish cancels touch it on Mario's own frames as well. The test tells the
// three apart by the corner's record at each squish cancel's last frame, before any push: a
// contact there was made on his own frames. The searches of the three runs differ for the
// same reason, so their squish cancels are not the same ones.
TEST_CASE("export-pushes: a push that takes Mario against the track platform makes the squish cancel one that touched it")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = SouthwestMovie(pipeline);
	REQUIRE_MESSAGE(fs::exists(movie), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> games;
	GameCopies(pipeline, 0, 1, games);
	pipeline.threads = 1;
	pipeline.outputDirectory = TestOutputDirectory();
	StageConfig stage = StageOfType(pipeline, "sc-ending");
	stage.input.reset();
	stage.m64 = movie;
	stage.startFrame = SouthwestCrossing;
	stage.args.erase("initialFrame"); // as in the export-solution case
	stage.args["targetQuadrant"] = 4;
	// This case's three searches are made without the snake move, whatever the config's
	// weight for it (ROADMAP 4.53). The last check below needs a squish cancel that touches
	// the wall under the search's own push and not on Mario's own frames, among the ten its
	// search finds first, and which ten those are follows from the moves' weights. With the
	// snake at 1, as the committed config has it since 2026-12-14, all ten of the third run's
	// touched the wall on Mario's own frames, and the check found none.
	stage.args["moves"]["snake"] = 0;
	stage.scattershot["deterministic"] = true;
	stage.scattershot["seed"] = 6;
	stage.scattershot["maxShots"] = ExportShots;
	stage.scattershot["maxSolutions"] = ExportSquishCancels;
	stage.scattershot["csvSamplePeriod"] = 1000000;
	stage.visualize.reset();
	const bool recordsContacts = stage.OnCorner() && stage.objects.trackPlatform;
	REQUIRE_MESSAGE(recordsContacts, "the config's ending stage is not on a corner with the track platform among its objects");

	// One run of the stage on a corner of its own, the platform written by `place` before any
	// script runs on it: the state every script then starts from. Each squish cancel's
	// contact as the search left it, the corner's record at its last frame, and the set
	// after the pushes were worked out.
	struct Played
	{
		SolutionSet set;
		std::vector<bool> bySearch;
		std::vector<int32_t> ownFrames;
	};
	std::shared_ptr<const BitfsCornerLevel> level;
	const auto play = [&](const auto& place)
	{
		StageResource on(games[0], pipeline, stage, level);
		REQUIRE(on.corners.size() == 1);
		place(on.corners[0]);
		StageContext context { pipeline, stage, on.pointers, games[0], nullptr };
		Played played;
		played.set = RunStage(context);
		REQUIRE(!played.set.solutions.empty());
		std::vector<const M64Diff*> diffs;
		for (const SolutionRecord& record : played.set.solutions)
		{
			played.bySearch.push_back(Metric(record, "trackPlatformContact") != 0.0);
			diffs.push_back(&record.m64Diff);
		}
		M64 m64(movie);
		REQUIRE(m64.load());
		auto records = TopLevelScriptBuilder<TrackPlatformRecords>::Build(m64).ImportResource(on.pointers[0]).Run(played.set.startFrame, diffs);
		REQUIRE(records.asserted);
		played.ownFrames = records.records;
		WorkOutPushes(context, played.set); // throws where the replay's first push touches the platform and the search's did not, or the other way
		return played;
	};
	const auto touched = [](const SolutionRecord& record) { return Metric(record, "trackPlatformContact") != 0.0; };

	// The stage as it is: the platform is on its track, far from the pyramid.
	const Played control = play([](BitfsCorner&) {});
	for (size_t i = 0; i < control.set.solutions.size(); i++)
	{
		CAPTURE(i);
		CHECK(control.ownFrames[i] == -1);
		CHECK(!control.bySearch[i]);
		CHECK(!touched(control.set.solutions[i]));
	}

	// Where its pushes land Mario: on x, the shortest push of each squish cancel, which is the
	// search's own, and the longest. The pushes are along the squish edge, toward -x.
	struct Squish
	{
		int64_t frame;
		float y;
		float z;
		float firstX; // where the first push that cancels the squish lands him
		float leastX; // the least x any push that cancels it lands him at
	};
	std::vector<Squish> squishes;
	const float pushedTo = SmallBullyHitbox + MarioHitbox + BitfsScEndingMetrics::PushPadding;
	for (const SolutionRecord& record : control.set.solutions)
	{
		SolutionSet row;
		row.stage = control.set.stage;
		row.type = control.set.type;
		row.startFrame = control.set.startFrame;
		row.setup = control.set.setup;
		SolutionRecord rowRecord { record.m64Diff, {} };
		for (const char* name : { "squishFrame", "marioX", "marioY", "marioZ", "fSpd", "ySpeed", "faceYaw", "pyraNormX", "pyraNormY", "pyraNormZ" })
			rowRecord.metrics[name] = Metric(record, name);
		row.solutions.push_back(rowRecord);
		const std::vector<BitfsScEndingPushes::Push> cancels = RowPushes(games[0], pipeline, stage, movie, row, nullptr);
		REQUIRE(!cancels.empty());
		const auto landsAt = [&](const BitfsScEndingPushes::Push& push) { return push.bullyX + pushedTo * sins(uint16_t(push.angle)); };
		Squish squish { int64_t(Metric(record, "squishFrame")), float(Metric(record, "marioY")), float(Metric(record, "marioZ")), landsAt(cancels.front()), landsAt(cancels.front()) };
		for (const BitfsScEndingPushes::Push& push : cancels)
			squish.leastX = std::min(squish.leastX, landsAt(push));
		CHECK(squish.firstX < float(Metric(record, "marioX")) - 40.0f); // the push is toward -x
		squishes.push_back(squish);
	}
	const Squish& longest = *std::min_element(squishes.begin(), squishes.end(), [](const Squish& a, const Squish& b) { return a.leastX < b.leastX; });
	const Squish& shortest = *std::max_element(squishes.begin(), squishes.end(), [](const Squish& a, const Squish& b) { return a.firstX < b.firstX; });
	float checkTop = squishes[0].y;
	for (const Squish& squish : squishes)
		checkTop = std::max(checkTop, squish.y);
	checkTop += 60.0f; // the highest the push's wall check is made at (push_mario_out_of_object)

	// The platform's box, from its collision data: a vertex count, then x, y and z of each.
	const std::vector<int16_t>& box = level->CollisionOf(BitFsTrackPlatformSlot)->data;
	int lowX = box[2];
	int highY = box[3];
	for (int vertex = 0; vertex < box[1]; vertex++)
	{
		lowX = std::min(lowX, int(box[size_t(2 + 3 * vertex)]));
		highY = std::max(highY, int(box[size_t(2 + 3 * vertex + 1)]));
	}

	// The platform written so that on the frame after `lastFrame`, the squish's, its wall
	// that faces +x is `reach` less 50 on x, to the nearest unit, and the box's top is a unit
	// or two over the highest wall check of a push. It is turned half a turn, the facing a
	// platform that moves toward +x turns to, so that nothing turns it further, and its track
	// is the test's: one waypoint 4,000 units ahead at its own height and z, so it moves along
	// x alone and tilts no way. Its triangles are loaded at whole units, rounded toward zero,
	// so its x is put half a unit off: what the game's arithmetic loses over the frames cannot
	// move the wall a unit. Returns the wall's x on the squish's frame.
	Waypoint track[3] = {};
	const auto placePlatform = [&](BitfsCorner& corner, float reach, int64_t lastFrame, float z)
	{
		Object& platform = static_cast<Object*>(corner.addr("gObjectPool"))[BitFsTrackPlatformSlot];
		REQUIRE(platform.oAction == BitFsTrackPlatformMoving);
		const int wall = int(std::lround(reach - 50.0f));
		REQUIRE(wall < 0);
		const int64_t moves = lastFrame + 1 - int64_t(corner.getCurrentFrame()); // the platform moves once a frame, the squish's included
		REQUIRE(moves > 0);
		const float startX = float(wall) - 0.5f + float(lowX) - 10.0f * float(moves);
		const int16_t y = int16_t(int(std::ceil(checkTop + 1.0f)) - highY);
		const int16_t wholeZ = int16_t(std::lround(z));
		track[0] = Waypoint { 0, { int16_t(std::floor(startX)), y, wholeZ } };
		track[1] = Waypoint { 1, { int16_t(int(std::floor(startX)) + 4000), y, wholeZ } };
		track[2] = Waypoint { -1, { 0, 0, 0 } };
		platform.oPosX = startX;
		platform.oPosY = float(y);
		platform.oPosZ = float(wholeZ);
		platform.oFaceAnglePitch = 0;
		platform.oFaceAngleYaw = -0x8000;
		platform.oFaceAngleRoll = 0;
		platform.oPlatformOnTrackPrevWaypoint = track;
		return wall;
	};

	// A run's squish cancels counted by where their contact came from. A contact made on
	// Mario's own frames is in the corner's record at the squish cancel's last frame, and
	// the search has to have set it. With no contact there, one the search set was made
	// under its own push, and one set after the search was made under another push.
	struct Counts
	{
		size_t ownFrames = 0;
		size_t searchsPush = 0;
		size_t anotherPush = 0;
		size_t none = 0;
	};
	const auto count = [&](const Played& played)
	{
		Counts counts;
		for (size_t i = 0; i < played.set.solutions.size(); i++)
		{
			CAPTURE(i);
			const bool own = played.ownFrames[i] >= BitFsTrackPlatformContactFrom;
			const bool after = touched(played.set.solutions[i]);
			CHECK((!own || played.bySearch[i]));   // a contact on his own frames is the search's to set
			CHECK((!played.bySearch[i] || after)); // working out the pushes takes no contact away
			if (own)
				counts.ownFrames++;
			else if (played.bySearch[i])
				counts.searchsPush++;
			else if (after)
				counts.anotherPush++;
			else
				counts.none++;
		}
		return counts;
	};
	const Counts asItIs = count(control);
	CHECK(asItIs.none == control.set.solutions.size());

	// The wall reaches only where the longest pushes land Mario, 3 units short of the furthest.
	// Squish cancels then get the contact from a push other than the search's own.
	int farWall = 0;
	const Played longPushes = play([&](BitfsCorner& corner) { farWall = placePlatform(corner, longest.leastX + 3.0f, longest.frame, longest.z); });
	const Counts reachedByLong = count(longPushes);
	CHECK(reachedByLong.anotherPush > 0);

	// The wall reaches a unit and a half past where the shortest push lands him, so the
	// search's own push takes him against it.
	int nearWall = 0;
	const Played firstPush = play([&](BitfsCorner& corner) { nearWall = placePlatform(corner, shortest.firstX + 1.5f, shortest.frame, shortest.z); });
	const Counts reachedByFirst = count(firstPush);
	CHECK(reachedByFirst.searchsPush > 0);

	char line[640];
	std::snprintf(line, sizeof(line), "the stage as it is: %zu squish cancel(s), none touches the track platform. With its wall at x %d on the squish's frame, where only long pushes land Mario: "
		"%zu squish cancel(s); %zu touch it under a push other than the search's, %zu under the search's, %zu on Mario's own frames, %zu not at all. "
		"With its wall at x %d, where the search's own push lands him: %zu squish cancel(s); %zu touch it under the search's push, %zu under another, %zu on Mario's own frames, %zu not at all",
		control.set.solutions.size(), farWall, longPushes.set.solutions.size(), reachedByLong.anotherPush, reachedByLong.searchsPush, reachedByLong.ownFrames, reachedByLong.none,
		nearWall, firstPush.set.solutions.size(), reachedByFirst.searchsPush, reachedByFirst.anotherPush, reachedByFirst.ownFrames, reachedByFirst.none);
	MESSAGE(line);
}

// The fall to the catch (ROADMAP 4.11, 2026-11-20). The squish needs the top more than 78
// above Mario, which a fall from the edge has on its seventh air frame; the example's is
// squished after six, because it moves sideways up the rising edge and the top over it rises 20,
// and a frame later its side is no longer steep. From the example's leave, the movie's
// inputs up to it, the stage's air moves find a squish cancel with the fall as one move
// (FALL_TO_CATCH), caught within six air frames; the one-frame air moves alone, whose
// stick is on the line in and out of the platform, are run beside it for the count.
TEST_CASE("sc-ending: from the southwest example's leave, the fall to the catch finds a squish cancel")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs fall = SouthwestArgs();
	fall.weightStrainBack = 0;
	fall.weightAirDive = 0;
	fall.weightNutLand = 0;
	auto solutions = RunSouthwest(resources[0], fall, SouthwestLeave, 20);
	REQUIRE(solutions.size() == 1);
	const BitfsScEndingSolution& solution = solutions[0].data;
	CHECK(solution.departureFrame == SouthwestLeave);
	CHECK(solution.squishFrame - solution.departureFrame <= 6);
	CHECK(std::fabs(solution.probeSpeed) >= fall.squishMinSpeed);
	CHECK(solution.probeHeight - BitfsScEndingMetrics::LavaHeight >= fall.squishMinClearance);

	BitfsScEndingArgs oneFrame = SouthwestArgs();
	oneFrame.weightFallToCatch = 0;
	auto without = RunSouthwest(resources[0], oneFrame, SouthwestLeave, 20);
	char line[200];
	std::snprintf(line, sizeof(line), "the fall to the catch: caught %lld frames after the leave, normal (%.3f, %.3f); the one-frame air moves alone: %zu squish cancel(s) in 20 shots",
		(long long)(solution.squishFrame - solution.departureFrame), double(solution.probeNormalX), double(solution.probeNormalZ), without.size());
	MESSAGE(line);
}

// The air model plays a fall as well (ROADMAP 4.27): at every frame of the fourth example's
// fall beside the squish edge, from its leave at 4443 to the frame before its catch, each of
// 321 sticks played in the game gives the model's position, speed, vertical speed, action and
// platform exactly, with B up and with B down, the dive in the air. A stick that takes Mario
// in under the face, where the side is a ceiling over him, is stopped by the game there; the
// model has that rule since 2026-11-30, so those sticks are the same too. They are counted
// apart, to show that the frames have some.
TEST_CASE("sc-ending: the air model is the game's on every frame of the southwest example's fall")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());
	int played = 0;
	int underFace = 0;
	int underFaceDiffer = 0;
	for (int64_t frame = SouthwestLeave; frame < SouthwestCatch; frame++)
	{
		for (uint16_t buttons : { uint16_t(0), uint16_t(Buttons::B) })
		{
			auto status = TopLevelScriptBuilder<AirGrid>::Build(m64).ImportResource(&resources[0]).Run(frame, buttons);
			REQUIRE(status.checks.size() == 321u);
			int mismatches = 0;
			const AirCheck* first = nullptr;
			for (const AirCheck& check : status.checks)
			{
				CHECK(check.modelPlays);
				played++;
				if (check.gameUnderFace)
				{
					underFace++;
					underFaceDiffer += check.same ? 0 : 1;
					continue;
				}
				if (!check.same)
				{
					mismatches++;
					if (first == nullptr)
						first = &check;
				}
			}
			CHECK_MESSAGE(mismatches == 0, "frame ", frame, " buttons ", buttons, ": ", mismatches, " sticks differ from the model; the first, (", int(first->sx), ", ", int(first->sy), "): game action ",
				first->gameAction, " at (", first->gameX, ", ", first->gameY, ", ", first->gameZ, ") speed ", first->gameSpeed, " vy ", first->gameVy, " platform ", first->gamePlatform,
				"; model action ", first->modelAction, " at (", first->modelX, ", ", first->modelY, ", ", first->modelZ, ") speed ", first->modelSpeed, " vy ", first->modelVy, " platform ", first->modelPlatform);
		}
	}
	char line[200];
	CHECK(underFaceDiffer == 0);
	std::snprintf(line, sizeof(line), "the fall's frames: %d sticks played, %d of them took Mario under the face, where %d differ from the model", played, underFace, underFaceDiffer);
	MESSAGE(line);
}

namespace
{
	// The ending's search on the fourth example with the dive recover's landing stop as its
	// solution, so that a run's solutions are its landings.
	class RecoverLandings : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.approach == BitfsScEndingMetrics::Approach::DIVE_RECOVER && state.marioAction == ACT_FREEFALL_LAND_STOP;
		}
	};

	// What a dive recover's flight did with the band, as the game has it.
	struct RecoverFlown
	{
		int frames = 0;    // the frames from the dive to the landing stop
		int aboveBand = 0; // of them, those at whose end the pyramid was not Mario's platform
	};

	// Each landing's path replayed (Apply) under the stage's metric script, which reads the
	// game's own platform pointer on every frame.
	class RecoverTrace : public TopLevelScript<Sm64Resource, BitfsScEndingMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<RecoverFlown> recovers; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		RecoverTrace(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				RecoverFlown flown;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const auto& state = GetMetrics(frame);
							if (flown.frames == 0 && state.phase != BitfsScEndingMetrics::Phase::DIVE)
								continue;
							flown.frames++;
							flown.aboveBand += state.onPlatform ? 0 : 1;
						}
						return true;
					});
				CustomStatus.recovers.push_back(flown);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};

	// The search from the example's last crossing with the stage's own moves, the run and the
	// dive recover alone, then the flight of every landing it made.
	std::vector<RecoverFlown> RunRecoverLandings(LibSm64& resource, double landingBand, int maxShots)
	{
		BitfsScEndingArgs args = SouthwestArgs();
		args.weightBrake = 0;
		args.weightDiveSlide = 0; // the dive recover alone: the slide to the edge is the other use of a dive
		args.landingBand = landingBand;
		auto solutions = RunSouthwestAs<RecoverLandings>(resource, args, SouthwestCrossing, maxShots, 100000);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		M64 m64(SouthwestMovie(pipeline));
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<RecoverTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(args)
			.Run(SouthwestCrossing, diffs);
		return trace.recovers;
	}
}

// The band asked of every dive (ROADMAP 4.11, 2026-11-22; the stage's default asks it of none). A
// rollout within 4 units of the top keeps the pyramid Mario's platform, so it tilts toward
// him; above that it tilts back toward flat, and the squish cancel needs that tilt. With
// `landingBand` at 1 the stage's model must find, before the dive is written, a held stick
// whose flight keeps the band on every frame and lands in reach. The stage's search from the
// fourth example's last crossing, run with the setting at 0 and at 1, and every landing's
// flight then read from the game: at 0 some landings come from a flight with a frame
// above the band; at 1 none does, and the search still lands. One thread, deterministic.
// 400 shots: the search with the setting at 1 lands few dive recovers, and how many it lands in
// a hundred shots changes with any change to the stage (7, 3 and 0 in turn over the changes of
// 2026-11-29, ROADMAP 4.30, where 200, 400 and 800 shots gave 2, 7 and 8).
TEST_CASE("sc-ending: with the band asked of every dive, no dive recover's flight leaves it")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 400;
	const std::vector<RecoverFlown> free = RunRecoverLandings(resources[0], 0.0, shots);
	const std::vector<RecoverFlown> band = RunRecoverLandings(resources[0], 1.0, shots);
	REQUIRE(!free.empty());
	REQUIRE(!band.empty());

	size_t freeAbove = 0, bandAbove = 0;
	for (const RecoverFlown& flown : free)
		freeAbove += flown.aboveBand > 0 ? 1 : 0;
	for (const RecoverFlown& flown : band)
		bandAbove += flown.aboveBand > 0 ? 1 : 0;
	CHECK(freeAbove > 0);
	CHECK(bandAbove == 0);

	char line[240];
	std::snprintf(line, sizeof(line), "with the band asked of no dive, %zu of %zu landings in %d shots came from a flight with a frame above it; asked of every dive, %zu of %zu",
		freeAbove, free.size(), shots, bandAbove, band.size());
	MESSAGE(line);
}

namespace
{
	// The ending's search on the fourth example from its leave, with a landing back on the
	// platform after the departure as its solution, so that a run's solutions are the
	// landings it kept. With `Ruled` the stage's own validation judges every state; without,
	// only the death rule does, so that the landings the stage refuses are found too.
	template <bool Ruled>
	class LandingsAfterDeparture : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool ValidateState() override
		{
			if (Ruled)
				return Scattershot_BitfsScEnding::ValidateState();
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.departed && state.onPlatform && !(state.marioAction & ACT_FLAG_AIR);
		}
	};

	// Each landing's path replayed (Apply), then one neutral frame: whether the landing was
	// on a NUT spot, as the game shows it. The frame ends with Mario in the air and the
	// fall's own step already taken, so with a vertical speed below zero; a step off by his
	// own speed ends it in the air with none yet. And whether that frame took a fall's 4
	// off the vertical speed he landed with: the game's own sign that a fall's step ran on
	// it (BitfsScEndingMetrics::CUpNutFallYSpeed), which the metric script tells a fall
	// that goes on through a landing by.
	class LandingTrace : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<bool> nutSpots; // one per diff
			std::vector<bool> fellOn;   // one per diff: the frame after the landing ended with his vertical speed 4 under the landing's
			std::vector<bool> fellLess; // one per diff: it ended with that speed lower than the landing's at all
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		LandingTrace(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			for (const M64Diff& diff : _diffs)
			{
				bool nutSpot = false, fellOn = false, fellLess = false;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const float landed = marioState->vel[1];
						AdvanceFrameWrite(Inputs(0, 0, 0));
						nutSpot = (marioState->action & ACT_FLAG_AIR) != 0 && marioState->vel[1] < 0.0f;
						fellOn = marioState->vel[1] == landed + BitfsScEndingMetrics::CUpNutFallYSpeed;
						fellLess = marioState->vel[1] < landed;
						return true;
					});
				CustomStatus.nutSpots.push_back(nutSpot);
				CustomStatus.fellOn.push_back(fellOn);
				CustomStatus.fellLess.push_back(fellLess);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};

	// The search from the example's leave, the movie's inputs up to it, then every landing it
	// kept: whether it was on a NUT spot. `fallsOnDiffer` counts the landings where the
	// vertical speed says otherwise: it fell by a fall's 4 on the frame after a landing that
	// was not on a NUT spot, or fell at all there, or did not fall by 4 after one that was.
	template <bool Ruled>
	std::vector<bool> RunLandings(LibSm64& resource, int maxShots, int& fallsOnDiffer)
	{
		const BitfsScEndingArgs args = SouthwestArgs();
		auto solutions = RunSouthwestAs<LandingsAfterDeparture<Ruled>>(resource, args, SouthwestLeave, maxShots, 100000);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		M64 m64(SouthwestMovie(pipeline));
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<LandingTrace>::Build(m64)
			.ImportResource(&resource)
			.Run(SouthwestCrossing, diffs);
		for (size_t i = 0; i < trace.nutSpots.size(); i++)
			fallsOnDiffer += trace.fellOn[i] != trace.nutSpots[i] || trace.fellLess[i] != trace.nutSpots[i] ? 1 : 0;
		return trace.nutSpots;
	}
}

// After the departure a landing back on the platform ends the lineage, unless it is on a NUT
// spot (ROADMAP 4.11, 2026-11-22; the maintainer: a landing that is not a hover or a NUT
// spot is refused). A landing starts the fall again from no vertical speed, and the tilt
// across the squish edge does not last a second fall: landed states were two thirds of the
// stage's states after the departure and none was ever caught. The stage keeps a landing on
// its first frame only, and only where a neutral frame from it drops Mario with no step of
// his own. The stage's search from the fourth example's leave, with a landing as its
// solution, run under the death rule alone and under the stage's validation, and a neutral
// frame played after every landing found: without the rule some landings are not on a NUT
// spot, with it every landing kept is. And Mario's vertical speed tells the two apart, as
// the metric script reads it for a fall that goes on through a landing (cUpNutFall): on the
// frame after a landing on a NUT spot it is 4 under the landing's, since a fall's step ran,
// and after any other landing it is not lower at all. A landing on a NUT spot is rare, and
// this search found none when the check was written (2026-12-16: 18 landings, none on a NUT
// spot). So the case shows the second half on the game, and the first half only where a
// later search happens to land on one. The case of the searched landing further down replays
// a landing on a NUT spot from a movie of its own. One thread, deterministic.
TEST_CASE("sc-ending: after the departure a landing back on the platform ends the lineage unless it is on a NUT spot")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 20;
	int fallsOnDiffer = 0;
	const std::vector<bool> free = RunLandings<false>(resources[0], shots, fallsOnDiffer);
	const std::vector<bool> ruled = RunLandings<true>(resources[0], shots, fallsOnDiffer);
	REQUIRE(!free.empty());

	const size_t freeOther = size_t(std::count(free.begin(), free.end(), false));
	const size_t ruledOther = size_t(std::count(ruled.begin(), ruled.end(), false));
	CHECK(freeOther > 0);
	CHECK(ruledOther == 0);
	// The vertical speed on the frame after each landing: 4 lower after a landing on a NUT
	// spot, not lower after any other.
	const size_t onNutSpot = free.size() - freeOther + ruled.size() - ruledOther;
	CHECK(fallsOnDiffer == 0);

	char line[400];
	std::snprintf(line, sizeof(line), "under the death rule alone %zu of %zu landings in %d shots were not on a NUT spot; under the stage's validation %zu of %zu; "
		"on the frame after a landing the vertical speed fell after none of the %zu that were not on a NUT spot, and by 4 after each of the %zu that were",
		freeOther, free.size(), shots, ruledOther, ruled.size(), freeOther + ruledOther, onNutSpot);
	MESSAGE(line);
}

namespace
{
	constexpr int64_t SouthwestLanding = 4441; // the fourth example's dive recover on its landing stop, the stop's first frame

	// The ending's search on the fourth example from its landing stop, under the death rule
	// alone, with a fall that has hovered twice as its solution: two frames after the
	// departure in the air with the pyramid Mario's platform again.
	class HoveringFalls : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.departed && state.strainBackFrames >= 2;
		}
	};

	// What a fall's path did, read frame by frame.
	struct HoverFlown
	{
		int leaveFrames = 0; // from the landing stop's first frame to the departure
		float speedOff = 0;  // off the squish edge on the departure's frame
		int hovers = 0;      // frames after the departure in the air with the pyramid his platform
		int modelFrames = 0; // the fall's frames the air model played beside the game
		int afterHover = 0;  // those that began with the pyramid his platform: the frames after a hover
		int modelDiffer = 0; // those the model and the game ended apart on
		int airFrames = 0;   // the fall's frames, from the departure to the path's end
		int diveFrame = 0;   // the frame of the fall, counted from 1, on which B is pressed for the dive in the air; 0 for a fall with none
		int diveFrames = 0;  // the frames the model played that pressed that B or began in the dive
		int stickFrames = 0;     // the fall's frames again under other sticks, each played in the game beside the model
		int stickAfterHover = 0; // those of them that began with the pyramid his platform
		int stickDiveFrames = 0; // those of them that pressed the dive's B or began in the dive
		int stickBonks = 0;      // those of them the game ended in a bonk: a side face stopped a dive, or a fall at over 16
		int stickDiffer = 0;     // those of them the model and the game ended apart on
		bool up = false;     // at the departure Mario faces toward +x, which is up the fourth example's squish edge
		bool endsInDive = false; // his action on the path's last frame is the dive
		float diveSpeed = 0; // his speed on that frame
		int fallNextFrames = 0;  // the path's frames the fall is the next move from, whose falls the metric script holds
		int fallNextCaught = 0;  // those of them that have a fall that ends in a catch
		int fallNextDiffer = 0;  // those of them whose falls, searched again from the game's state, are not the ones it holds
		int slowLeaveFrames = 0; // the path's frames the metric script holds the slow leave from idle for
		int slowLeaveLeft = 0;   // those of them that have a walk that leaves the platform
		int slowLeaveDiffer = 0; // those of them where the slowest such walk, each tried again in the game, is not the one it holds
		// A landing back on the top after the departure (ROADMAP 4.56). On a NUT spot the fall
		// goes on: the landing's frame takes a fall's 4 off his vertical speed, and the next
		// frame drops him and takes 4 more.
		int landings = 0;            // frames after the departure that ended with him on the ground, the pyramid his platform
		int nutLandings = 0;         // the metric script's count of them on the path's last frame
		int64_t landedFrame = -1;    // the first of them
		bool landedFromHover = false; // the frame before it was a hover
		float ySpeedBefore = 0;      // his vertical speed as the landing's frame began,
		float ySpeedLanded = 0;      // as it ended,
		float ySpeedAfter = 0;       // and as the frame after it ended
		bool airAfter = false;       // that frame ended in the air
		float alongStepAfter = 0;    // the normal's x on that frame less its x on the landing's frame, each without its sign: the tilt's step along the fourth example's squish edge
		float alongStepLater = 0;    // the same step a frame later, when he is in the air
		int afterLanding = 0;        // the model's frames that began with him landed on a NUT spot: the drop
		int stickAfterLanding = 0;   // those of the frames under other sticks
		int stickLanded = 0;         // the frames under other sticks that the game ended with him landed on the top
		// The fall searched from the path's departure with those landings asked for, as the
		// stage's fall move searches a departure the metric script holds no falls for.
		int searchCatches = 0;       // the catches it found
		int searchLanded = 0;        // those of them through a landing on a NUT spot
		bool searchOwn = false;      // the path's own fall is one of those: its sticks are the path's inputs from the fall's first frame to its end
		// The C-up NUT spot trick's fall (the glossary; ROADMAP 4.55). It begins on the top, so
		// its first frames come before the departure: the pyramid is still Mario's platform on
		// them. The fall's first frame is then the one after the last frame before the trick's
		// fall, and the model, the other sticks and the search above begin there.
		struct TrickFrame
		{
			uint32_t action = 0;     // Mario's action as the frame begins,
			float speed = 0;         // his forward speed,
			float ySpeed = 0;        // his vertical speed,
			bool onPlatform = false; // whether the pyramid is his platform,
			bool trickFall = false;  // the metric script's cUpNutFall,
			float along = 0;         // and the normal's x without its sign: the tilt along the fourth example's squish edge
		};
		int64_t trickLast = -1;      // the last frame before the trick's fall, as the metric script has it (cUpNutNext); -1 for a path with none
		std::vector<TrickFrame> trickFrames; // the frames from that one to the frame after the departure
		int afterTrick = 0;          // the model's frames that began on that last frame: the trick's fall's first
		int stickAfterTrick = 0;     // those of the frames under other sticks
	};

	// Each fall's path replayed (Apply) under the stage's metric script, which reads the
	// game's own platform pointer on every frame.
	class HoverTrace : public TopLevelScript<Sm64Resource, BitfsScEndingMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<HoverFlown> falls; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		HoverTrace(int64_t startFrame, const std::vector<M64Diff>& diffs, const BitfsScEndingArgs& args) : _startFrame(startFrame), _diffs(diffs), _args(args) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				HoverFlown flown;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						bool departed = false;
						int64_t departure = end;
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const auto& state = GetMetrics(frame);
							if (!departed && flown.trickLast < 0 && state.cUpNutNext)
								flown.trickLast = frame;
							if (!departed && state.departed)
							{
								departed = true;
								departure = frame;
								flown.leaveFrames = int(frame - SouthwestLanding);
								// The squish edge is the +z one: the speed off it is the speed's part along +z.
								flown.speedOff = state.fSpd * float(std::cos(double(state.faceYaw) * 3.14159265358979323846 / 32768.0));
								flown.up = state.faceYaw > 0;
							}
							else if (departed && state.onPlatform && (state.marioAction & ACT_FLAG_AIR))
								flown.hovers++;
							else if (departed && state.onPlatform)
							{
								// A landing back on the top: what the frames around it did to his
								// vertical speed and to the tilt.
								flown.landings++;
								if (flown.landedFrame >= 0 || frame >= end)
									continue;
								const float ySpeedLanded = state.ySpd;
								const float alongLanded = std::fabs(state.pyraNormX);
								const auto before = GetMetrics(frame - 1);
								const auto after = GetMetrics(frame + 1);
								flown.landedFrame = frame;
								flown.landedFromHover = before.onPlatform && (before.marioAction & ACT_FLAG_AIR) != 0;
								flown.ySpeedBefore = before.ySpd;
								flown.ySpeedLanded = ySpeedLanded;
								flown.ySpeedAfter = after.ySpd;
								flown.airAfter = (after.marioAction & ACT_FLAG_AIR) != 0;
								flown.alongStepAfter = std::fabs(after.pyraNormX) - alongLanded;
								if (frame + 2 <= end)
									flown.alongStepLater = std::fabs(GetMetrics(frame + 2).pyraNormX) - std::fabs(after.pyraNormX);
							}
						}
						flown.airFrames = int(end - departure);
						flown.endsInDive = GetMetrics(end).marioAction == ACT_DIVE;
						flown.diveSpeed = GetMetrics(end).fSpd;
						flown.nutLandings = GetMetrics(end).nutLandings;

						// The fall's first frame: the departure, or for the C-up NUT spot trick's
						// fall the last frame before it, where Mario is still on the top.
						const int64_t fallFrom = flown.trickLast >= 0 ? flown.trickLast : departure;
						for (int64_t frame = flown.trickLast; flown.trickLast >= 0 && frame <= std::min(departure + 1, end); frame++)
						{
							const auto state = GetMetrics(frame);
							flown.trickFrames.push_back({ state.marioAction, state.fSpd, state.ySpd, state.onPlatform, state.cUpNutFall, std::fabs(state.pyraNormX) });
						}

						// The air model on the fall's own frames: from the state before each of its
						// inputs, the model's frame against the game's. The frame after a hover is
						// the one the game does not carry Mario on (AirStep::Pyramid::marioOnPlatform).
						using AirStep = BitfsScEndingMetrics::AirStep;
						MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
						Object* objectPool = (Object*)(ReadState("gObjectPool"));
						Object* pyramid = &objectPool[84];
						Camera* camera = *(Camera**)(ReadState("gCamera"));
						for (int64_t frame = fallFrom; frame < end; frame++)
						{
							Load(uint64_t(frame));
							// A frame that begins with him landed on a NUT spot is a frame of the
							// fall too (ROADMAP 4.56): the tilt carries him off the top, the game
							// turns his landing into the fall before the landing's step, and the
							// stick and B act on the fall. The model plays it as a fall's frame.
							const bool landed = LandedOnNutSpot(marioState, pyramid);
							// So is the frame after the last one before the C-up NUT spot trick's
							// fall: the game stops him and drops him before any step of his, and
							// the fall's step is that frame's. The model plays it as a fall's
							// frame from no speed, as the fall's search does (SearchFall).
							const bool trick = frame == flown.trickLast;
							if (!(marioState->action & ACT_FLAG_AIR) && !landed && !trick)
								continue;
							auto predicted = AirStep::Mario::Of(marioState, pyramid);
							if (landed || trick)
								predicted.action = ACT_FREEFALL;
							if (trick)
								predicted.forwardVel = 0.0f;
							auto predictedPyramid = AirStep::Pyramid::Of(pyramid);
							const bool hovering = predicted.onPlatform && !landed && !trick;
							const Inputs inputs = GetInputs(frame);
							// The dive in the air: B on a fall's frame, and the dive's frames after it.
							const bool diving = marioState->action == ACT_DIVE || ((inputs.buttons & Buttons::B) != 0 && marioState->action == ACT_FREEFALL);
							if (diving && flown.diveFrame == 0)
								flown.diveFrame = int(frame - fallFrom) + 1;
							PlayOtherSticks(flown, hovering, diving, (inputs.buttons & Buttons::B) != 0, landed, trick);
							const auto intended = inputs.stick_x == 0 && inputs.stick_y == 0
								? std::pair<int16_t, float>(marioState->faceAngle[1], 0.0f)
								: Inputs::GetIntendedYawMagFromInput(inputs.stick_x, inputs.stick_y, camera->yaw);
							if (!AirStep::Frame(predicted, predictedPyramid, intended.first, intended.second, (inputs.buttons & Buttons::B) != 0))
								continue;
							AdvanceFrameRead();
							flown.modelFrames++;
							flown.afterHover += hovering ? 1 : 0;
							flown.afterLanding += landed ? 1 : 0;
							flown.afterTrick += trick ? 1 : 0;
							flown.diveFrames += diving ? 1 : 0;
							flown.modelDiffer += SameAsGame(marioState, pyramid, predicted) ? 0 : 1;
						}

						// What the metric script holds for the stage's moves, against the same thing
						// worked out here from the game's state on that frame (2026-12-06). The
						// stage plays what the script holds, so it has to be what the frame gives.
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const auto state = GetMetrics(frame);
							if (!state.fallNext && !state.slowLeaveTried)
								continue;
							Load(uint64_t(frame));
							if (state.fallNext)
								CheckFalls(flown, state, frame);
							if (state.slowLeaveTried)
								CheckSlowLeave(flown, state);
						}

						// Where the landings on a NUT spot are asked for (weightAirNutSpot): the
						// fall searched from its first frame, and the path's own fall in it.
						if (departed && _args.weightAirNutSpot > 0)
						{
							Load(uint64_t(fallFrom));
							SearchOwnFall(flown, fallFrom, end);
						}
						return true;
					});
				CustomStatus.falls.push_back(flown);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
		BitfsScEndingArgs _args; // the metric script's own (ConfigureMetricScript)

		// The falls the metric script holds for a departure the fall is the next move from,
		// against the same search made here from the game's state at the cursor: the same
		// catches in the same order, each with the same sticks.
		void CheckFalls(HoverFlown& flown, const BitfsScEndingMetrics::CustomScriptStatus& state, int64_t frame)
		{
			using Fall = BitfsScEndingMetrics::Fall;
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			const auto pushes = BitfsScEndingMetrics::PushRange::Of(objectPool, _args.bully, marioState->marioObj);
			const bool bDown = (GetInputs(frame - 1).buttons & Buttons::B) != 0;
			const std::shared_ptr<const Fall> again = BitfsScEndingMetrics::SearchFall(_args, state, marioState, &objectPool[_args.platform], pushes, camera->yaw, bDown);
			bool same = (again == nullptr) == (state.fall == nullptr);
			if (same && again != nullptr)
			{
				same = again->inputs == state.fall->inputs && again->catches.size() == state.fall->catches.size();
				for (size_t i = 0; same && i < again->catches.size(); i++)
				{
					const Fall::Catch& x = again->catches[i];
					const Fall::Catch& y = state.fall->catches[i];
					same = x.frames == y.frames && x.landings == y.landings && x.diveFrame == y.diveFrame && x.place == y.place && x.speed == y.speed
						&& again->paths[x.path] == state.fall->paths[y.path];
				}
			}
			flown.fallNextFrames++;
			flown.fallNextCaught += state.fall != nullptr ? 1 : 0;
			flown.fallNextDiffer += same ? 0 : 1;
		}

		// The fall searched from the path's fall's first frame `from`, at the cursor, with the
		// landings on a NUT spot asked for (ROADMAP 4.56): the search the stage's fall move
		// makes on a departure the metric script holds no falls for, and the one the metric
		// script makes on the last frame before the C-up NUT spot trick's fall. And the path's
		// own fall among its catches: one through a landing whose sticks, frame for frame, are
		// the inputs the path plays from there to its end, with B on its dive's frame alone.
		void SearchOwnFall(HoverFlown& flown, int64_t from, int64_t end)
		{
			using Fall = BitfsScEndingMetrics::Fall;
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			const auto state = GetMetrics(from);
			const auto pushes = BitfsScEndingMetrics::PushRange::Of(objectPool, _args.bully, marioState->marioObj);
			const bool bDown = (GetInputs(from - 1).buttons & Buttons::B) != 0;
			const std::shared_ptr<const Fall> fall = BitfsScEndingMetrics::SearchFall(_args, state, marioState, &objectPool[_args.platform], pushes, camera->yaw, bDown);
			if (fall == nullptr)
				return;
			flown.searchCatches = int(fall->catches.size());
			for (const Fall::Catch& found : fall->catches)
			{
				if (found.landings == 0)
					continue;
				flown.searchLanded++;
				if (from + found.frames != end)
					continue;
				bool played = true;
				for (int f = 0; played && f < found.frames; f++)
				{
					const Inputs inputs = GetInputs(from + f);
					const auto stick = fall->inputs[fall->paths[found.path][size_t(f)]];
					played = inputs.stick_x == stick.first && inputs.stick_y == stick.second && ((inputs.buttons & Buttons::B) != 0) == (found.diveFrame == f + 1);
				}
				flown.searchOwn = flown.searchOwn || played;
			}
		}

		// The slow leave the metric script holds for an idle frame, against the leave's
		// sticks tried here from the game's state at the cursor, a frame each: the slowest
		// walk that leaves the platform, by its speed off the squish edge, and of two as
		// slow the one tried first.
		void CheckSlowLeave(HoverFlown& flown, const BitfsScEndingMetrics::CustomScriptStatus& state)
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			const float outX = float(_args.squishEdgeX);
			const float outZ = float(_args.squishEdgeZ);
			bool found = false;
			float slowest = 0.0f;
			std::pair<int8_t, int8_t> slowestStick(int8_t(0), int8_t(0));
			for (int index = 0; index < BitfsScEndingMetrics::LeaveSlowSticks; index++)
			{
				const auto stick = BitfsScEndingMetrics::LeaveSlowStick(index, atan2s(outZ, outX), camera->yaw);
				ExecuteAdhoc([&]()
					{
						AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
						if (MarioDeath::IsDying(*marioState) || !(marioState->action & ACT_FLAG_AIR))
							return true;
						const float speed = outX * marioState->vel[0] + outZ * marioState->vel[2];
						if (!found || speed < slowest)
						{
							found = true;
							slowest = speed;
							slowestStick = stick;
						}
						return true;
					});
			}
			const bool same = found == state.slowLeaveFound
				&& (!found || (slowestStick.first == state.slowLeaveX && slowestStick.second == state.slowLeaveY));
			flown.slowLeaveFrames++;
			flown.slowLeaveLeft += found ? 1 : 0;
			flown.slowLeaveDiffer += same ? 0 : 1;
		}

		// The air model beside the game.
		static constexpr int OtherYaws = 16;
		static constexpr float OtherMagnitudes[2] = { 32.0f, 16.0f };

		// Whether a frame begins with Mario landed on a NUT spot: in the fall's landing on the
		// pyramid's top, where its next tilt carries him off it (AirStep::Pyramid::NutSpot).
		static bool LandedOnNutSpot(const MarioState* marioState, const Object* pyramid)
		{
			return marioState->action == ACT_FREEFALL_LAND && marioState->marioObj->platform == pyramid
				&& BitfsScEndingMetrics::AirStep::Pyramid::Of(pyramid).NutSpot(marioState->pos[0], marioState->pos[1], marioState->pos[2]);
		}

		// Whether the game's Mario after a frame is the model's.
		static bool SameAsGame(const MarioState* marioState, const Object* pyramid, const BitfsScEndingMetrics::AirStep::Mario& predicted)
		{
			return marioState->action == predicted.action && marioState->pos[0] == predicted.x && marioState->pos[1] == predicted.y
				&& marioState->pos[2] == predicted.z && marioState->forwardVel == predicted.forwardVel && marioState->vel[1] == predicted.vy
				&& (marioState->marioObj->platform == pyramid) == predicted.onPlatform;
		}

		// The frame at the cursor under other sticks than the fall's own (2026-12-06): sixteen
		// directions from Mario's facing at a full and a half magnitude, as many as the fall's
		// search plays, with the fall's own B. Each is played in the game beside the model and
		// reverted. The search plays a fall on sticks all round, on a hover's frames and a
		// dive's alike, so the model has to be the game's on them too, not only on the sticks
		// of the falls it chose. With `landed` the frame begins with him landed on a NUT spot,
		// and the model plays it as a fall's frame. With `trick` it is the frame after the last
		// one before the C-up NUT spot trick's fall, and the model plays it as a fall's frame
		// from no speed.
		void PlayOtherSticks(HoverFlown& flown, bool hovering, bool diving, bool pressB, bool landed, bool trick)
		{
			using AirStep = BitfsScEndingMetrics::AirStep;
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Object* pyramid = &objectPool[84];
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			for (int direction = 0; direction < OtherYaws; direction++)
			{
				for (float magnitude : OtherMagnitudes)
				{
					ExecuteAdhoc([&]()
						{
							auto predicted = AirStep::Mario::Of(marioState, pyramid);
							if (landed || trick)
								predicted.action = ACT_FREEFALL;
							if (trick)
								predicted.forwardVel = 0.0f;
							auto predictedPyramid = AirStep::Pyramid::Of(pyramid);
							const auto stick = Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + direction * (65536 / OtherYaws)), magnitude, camera->yaw);
							const auto intended = Inputs::GetIntendedYawMagFromInput(stick.first, stick.second, camera->yaw);
							if (!AirStep::Frame(predicted, predictedPyramid, intended.first, intended.second, pressB))
								return true;
							AdvanceFrameWrite(Inputs(pressB ? Buttons::B : 0, stick.first, stick.second));
							flown.stickFrames++;
							flown.stickAfterHover += hovering ? 1 : 0;
							flown.stickAfterLanding += landed ? 1 : 0;
							flown.stickAfterTrick += trick ? 1 : 0;
							flown.stickLanded += marioState->action == ACT_FREEFALL_LAND && marioState->marioObj->platform == pyramid ? 1 : 0;
							flown.stickDiveFrames += diving ? 1 : 0;
							flown.stickBonks += marioState->action == ACT_SOFT_BONK || marioState->action == ACT_BACKWARD_AIR_KB ? 1 : 0;
							flown.stickDiffer += SameAsGame(marioState, pyramid, predicted) ? 0 : 1;
							return true;
						});
				}
			}
		}
	};

	// The search from the example's landing stop, the movie's inputs up to it, with the slow
	// leave, the walk off and the fall to the catch as its moves, then the path of every fall
	// that hovered. The walk off's small sticks are there for more departures than the slow
	// leave's one (2026-12-06): the fall's search plays one set of sticks from a departure,
	// turned by an angle taken from its place, so one departure is one sample of it.
	std::vector<HoverFlown> RunHoveringFalls(LibSm64& resource, int maxShots)
	{
		BitfsScEndingArgs args = SouthwestArgs();
		args.weightParallel = 0;
		args.weightQuickturn = 0;
		args.weightCUp = 0;
		args.weightWait = 0;
		args.weightNutStop = 0;
		args.weightPunchCancel = 0;
		args.weightStrainBack = 0;
		args.weightAirDive = 0;
		args.weightNutLand = 0;
		auto solutions = RunSouthwestAs<HoveringFalls>(resource, args, SouthwestLanding, maxShots, 100000);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		M64 m64(SouthwestMovie(pipeline));
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<HoverTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(args)
			.Run(SouthwestCrossing, diffs, args);
		return trace.falls;
	}
}

// The low-speed departure and the hover (ROADMAP 4.11, 2026-11-23; the maintainer: a hover is
// easy with the right strain and a low-speed departure, and a dive recover that lands close
// to the edge has that departure in time). A hover is a frame after the departure on which
// Mario is in the air with the pyramid his platform again: the pyramid tilts toward him on
// the next frame and not toward flat, and his fall goes on. From the fourth example's landing
// stop, the stage's slow leave (LEAVE_SLOW), its walk off (WALK_OFF) and the air's moves are
// drawn, and every fall that hovered twice is replayed and read from the game: the pyramid
// was his platform on two air frames after the departure, and some such fall left within
// two frames of the landing at 8 a frame or less off the edge. The air model is played beside
// the game on every frame of these falls (ROADMAP 4.27, 2026-11-30): on the frame after a
// hover the game does not carry Mario with the tilt, since he was not the pyramid's platform
// at the tilt before, and the model has to leave him where he is too. One thread,
// deterministic.
//
// The falls here are those of the air's one-frame moves, two or three frames each. The fall
// to the catch (FALL_TO_CATCH) is drawn too and adds none (2026-12-06). From this landing a
// fall that is caught is rare: from the slow leave's departure the search has 1 to 22
// catches at 15 of 32 turns of its sticks and none at the others, the turn that
// departure's place gives it among them. Until that day the turn was drawn for each call,
// and the case had 72 falls of 307 frames. So every frame of these falls is also played
// under the sticks the search plays, 32 of them, beside the model
// (HoverTrace::PlayOtherSticks).
TEST_CASE("sc-ending: the slow leave from a landing stop is over in two frames and the fall after it hovers")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 20;
	const std::vector<HoverFlown> falls = RunHoveringFalls(resources[0], shots);
	REQUIRE(!falls.empty());

	size_t prompt = 0;
	float slowest = 1000.0f;
	for (const HoverFlown& flown : falls)
	{
		CHECK(flown.hovers >= 2);
		if (flown.leaveFrames <= 2 && flown.speedOff <= 8.0f)
		{
			prompt++;
			slowest = std::min(slowest, flown.speedOff);
		}
	}
	CHECK(prompt > 0);

	// And the air model plays these falls as the game does, the frame after a hover among
	// them: there the game leaves Mario where he is while the pyramid tilts toward him.
	int modelFrames = 0;
	int afterHover = 0;
	int modelDiffer = 0;
	int stickFrames = 0;
	int stickAfterHover = 0;
	int stickDiffer = 0;
	int heldDiffer = 0;
	for (const HoverFlown& flown : falls)
	{
		modelFrames += flown.modelFrames;
		afterHover += flown.afterHover;
		modelDiffer += flown.modelDiffer;
		stickFrames += flown.stickFrames;
		stickAfterHover += flown.stickAfterHover;
		stickDiffer += flown.stickDiffer;
		heldDiffer += flown.fallNextDiffer + flown.slowLeaveDiffer;
	}
	CHECK(afterHover > 0);
	CHECK(modelDiffer == 0);
	CHECK(stickAfterHover > 0);
	CHECK(stickDiffer == 0);
	// What the metric script holds for the stage on these paths, where it holds any, is what
	// the frame gives (HoverTrace::CheckFalls, CheckSlowLeave).
	CHECK(heldDiffer == 0);

	char line[480];
	std::snprintf(line, sizeof(line), "%zu falls in %d shots hovered twice; %zu of them left within two frames of the landing at 8 a frame or less, the slowest at %.2f; "
		"the air model played %d of their frames, %d of them after a hover, and differed from the game on %d; "
		"under the search's other sticks it played %d frames more, %d of them after a hover, and differed on %d",
		falls.size(), shots, prompt, double(slowest), modelFrames, afterHover, modelDiffer, stickFrames, stickAfterHover, stickDiffer);
	MESSAGE(line);
}

namespace
{
	// A squish cancel through a landing on a NUT spot (the glossary; ROADMAP 4.56), as a movie
	// beside the config's movie: the track movie to the stages' start, then the inputs of one
	// squish cancel an ending run found with moves.airNutSpot at 1 (2026-12-16), written by
	// bitfs-turn --export-row. The setup is the fourth example's: oscillations in corner 3,
	// the squish off the +z edge. The dive recover lands at the squish edge, a frame of no
	// input takes the landing's speed, and a small stick walks Mario off the edge at 3.4 of
	// speed. The fall's first two frames are hovers. On its third frame a stick the search
	// aimed there lands him on the top, on a NUT spot. The next frame's tilt carries him off
	// the top and the fall goes on, four more frames to the squish.
	constexpr const char* NutLandingMovieName = "bitfs-nut-spot-landing-jp.m64";
	constexpr int64_t NutLandingCrossing = 3595;  // the hand-over's last crossing, which the ending began at
	constexpr int64_t NutLandingDeparture = 3617; // the departure
	constexpr int64_t NutLandingLanded = 3620;    // the frame that ends with Mario landed on the NUT spot
	constexpr int64_t NutLandingSquish = 3624;    // the frame before the squish
}

// A landing on a NUT spot after the departure, searched (ROADMAP 4.56, 2026-12-16; the
// glossary, "NUT spot" and "VSC"). The fall's search keeps such a landing and plays sticks
// aimed at one (moves.airNutSpot). The landing's frame is a frame on the platform, so the
// pyramid tilts toward Mario on the next frame and not toward flat. And the game keeps his
// vertical speed through it, so the fall goes on from the speed it had. One movie of it, a
// squish cancel an ending run found (NutLandingMovieName). The checks:
// - The stage accepts the movie: with its own inputs for the stage's moves, a frame each,
//   every frame passes the stage's validation, the landing's among them, and the probe
//   finds the squish cancel, with one landing on a NUT spot counted.
// - The landing, read from the game. It comes off a hover. Its frame takes a fall's 4 off
//   his vertical speed, and the next frame ends in the air with 4 more off: the fall went
//   on. On that next frame the tilt along the squish edge gains a step, and a frame later,
//   with him in the air, it loses one.
// - The air model beside the game on every frame of the fall, the drop from the NUT spot
//   among them, under the movie's own inputs and under the 32 sticks the fall's search
//   plays. A frame that begins with him landed on a NUT spot is played as a fall's frame.
// - The fall searched from the movie's departure, as the stage's fall move searches it, has
//   the movie's own fall among its catches: through a landing, with the movie's sticks.
// One thread, deterministic.
TEST_CASE("sc-ending: a searched fall lands on a NUT spot, the game drops Mario with the fall's speed kept, and the squish is cancelled")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = pipeline.m64.parent_path() / NutLandingMovieName;
	REQUIRE_MESSAGE(fs::exists(movie), "the movie of a landing on a NUT spot is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs args = SouthwestArgs(); // the same setup
	args.initialFrame = NutLandingCrossing;
	args.weightAirNutSpot = 1;

	// The stage's own rules on the movie's frames, and its probe.
	auto solutions = RunEndingAs<ReplayedEnding>(resources[0], movie, NutLandingCrossing, args, std::numeric_limits<int64_t>::max(), 5, 1);
	REQUIRE(solutions.size() == 1);
	const BitfsScEndingSolution& solution = solutions[0].data;
	CHECK(solution.approach == int(BitfsScEndingMetrics::Approach::DIVE_RECOVER));
	CHECK(solution.departureFrame == NutLandingDeparture);
	CHECK(solution.squishFrame == NutLandingSquish);
	CHECK(solution.nutLandings == 1);
	CHECK(solution.strainBackFrames == 2);

	// The movie's fall replayed and read from the game.
	M64 m64(movie);
	REQUIRE(m64.load());
	M64Diff recorded;
	for (int64_t frame = NutLandingCrossing; frame < NutLandingSquish; frame++)
		recorded.frames[uint64_t(frame)] = m64.frames.at(uint64_t(frame));
	const std::vector<M64Diff> diffs = { recorded };
	auto trace = TopLevelScriptBuilder<HoverTrace>::Build(m64)
		.ImportResource(&resources[0])
		.ConfigureMetricScript(args)
		.Run(NutLandingCrossing, diffs, args);
	REQUIRE(trace.falls.size() == 1);
	const HoverFlown& flown = trace.falls[0];

	// The landing: off a hover, with the fall's speed kept through it, and a step of tilt
	// along the squish edge gained on the frame after it.
	const float fallStep = BitfsScEndingMetrics::CUpNutFallYSpeed; // a fall's step: -4
	CHECK(flown.hovers == 2);
	CHECK(flown.landings == 1);
	CHECK(flown.nutLandings == 1);
	CHECK(flown.landedFrame == NutLandingLanded);
	CHECK(flown.landedFromHover);
	CHECK(flown.ySpeedBefore < 0.0f);
	CHECK(flown.ySpeedLanded == flown.ySpeedBefore + fallStep);
	CHECK(flown.airAfter);
	CHECK(flown.ySpeedAfter == flown.ySpeedLanded + fallStep);
	CHECK(flown.alongStepAfter > 0.005f);
	CHECK(flown.alongStepLater < -0.005f);
	CHECK(flown.airFrames == int(NutLandingSquish - NutLandingDeparture));

	// The air model on the fall's frames, the drop among them.
	CHECK(flown.modelFrames == flown.airFrames);
	CHECK(flown.afterHover == 2);
	CHECK(flown.afterLanding == 1);
	CHECK(flown.modelDiffer == 0);
	CHECK(flown.stickFrames > 0);
	CHECK(flown.stickAfterLanding > 0);
	CHECK(flown.stickDiffer == 0);

	// The fall searched from the departure has catches through a landing, the movie's own
	// among them. Where the metric script holds a frame's falls, they are the search's.
	CHECK(flown.searchLanded > 0);
	CHECK(flown.searchOwn);
	CHECK(flown.fallNextDiffer == 0);

	char line[720];
	std::snprintf(line, sizeof(line), "the fall of %d frames hovered on %d and landed on a NUT spot on frame %lld: his vertical speed %.0f before it, %.0f on it, %.0f a frame later, "
		"the tilt along the edge %+.3f on the frame after the landing and %+.3f on the one after that; the air model played %d of the fall's frames, %d of them the drop, and differed from the game on %d; "
		"under the search's other sticks it played %d frames more, %d of them the drop and %d ending landed on the top, and differed on %d; "
		"the fall searched from the departure has %d catches, %d of them through a landing, the movie's own fall %s",
		flown.airFrames, flown.hovers, static_cast<long long>(flown.landedFrame), double(flown.ySpeedBefore), double(flown.ySpeedLanded), double(flown.ySpeedAfter),
		double(flown.alongStepAfter), double(flown.alongStepLater), flown.modelFrames, flown.afterLanding, flown.modelDiffer,
		flown.stickFrames, flown.stickAfterLanding, flown.stickLanded, flown.stickDiffer,
		flown.searchCatches, flown.searchLanded, flown.searchOwn ? "among them" : "not among them");
	MESSAGE(line);
}

namespace
{
	// The ending's search on the fourth example with a squish cancel that ends in a dive as
	// its solution: Mario is in the dive on the frame before the squish.
	class DiveCancels : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.squishCancel && state.marioAction == ACT_DIVE;
		}
	};
}

// The dive in the air, searched with the fall (ROADMAP 4.27, 2026-12-06; the maintainer: a
// dive recover to the edge, a quickturn, a leave somewhat along the edge and a dive at some
// point in the air, both ways along the edge). From the fourth example's landing stop, the
// movie's inputs up to it and the stage's moves after, the search finds squish cancels that
// end in a dive. Each is replayed and read from the game: Mario left the platform walking,
// facing 45 degrees or more from straight off the squish edge, B was pressed on a frame of
// the fall, and he is in the dive on the frame before the squish, slower than a dive attacks
// the bully from. The air model is played beside the game on every frame of these falls, the
// frame of the B press and the dive's frames after it among them, and on each of those frames
// again under the 32 sticks the fall's search plays: the strain in a dive, and the bonk where
// a stick takes the dive in under the side face. From this landing the tilt
// leaves a fall five frames, so every one of these dives is up the edge and on the fall's
// first frame. The dives down the edge and the late ones are checked in the air model
// (test_bitfs_ending_geometry.cpp), and a pipeline run's are replayed on the game as every
// squish cancel of a corner stage is. One thread, deterministic.
//
// The stage's moves play two things the metric script holds for a frame: the falls of a
// departure the fall is the next move from, and from idle the slow leave's stick. On every
// such frame of these paths the same thing is worked out again from the game's state, the
// falls by a search made again and the slow leave by its walks tried a frame each, and it
// is what the script holds.
TEST_CASE("sc-ending: a leave along the edge and a dive in the fall end in a squish cancel in the game")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const BitfsScEndingArgs args = SouthwestArgs();
	const int shots = 300;
	auto cancels = RunSouthwestAs<DiveCancels>(resources[0], args, SouthwestLanding, shots, 100000);
	REQUIRE(!cancels.empty());

	std::vector<M64Diff> diffs;
	for (const auto& cancel : cancels)
	{
		const BitfsScEndingSolution& solution = cancel.data;
		CHECK(std::fabs(solution.fSpd) < BitfsScEndingMetrics::DiveAttackSpeed);
		CHECK((solution.leaveAction == ACT_WALKING || solution.leaveAction == ACT_IDLE));
		CHECK(solution.squishAction == ACT_DIVE); // the solution carries the action of the frame before the squish, which the search's IsSolution asked for
		CHECK(std::abs(int(solution.edgeFacing)) >= 8192);
		if (!cancel.m64Diff.frames.empty())
			diffs.push_back(cancel.m64Diff);
	}
	REQUIRE(diffs.size() == cancels.size());
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());
	auto trace = TopLevelScriptBuilder<HoverTrace>::Build(m64)
		.ImportResource(&resources[0])
		.ConfigureMetricScript(args)
		.Run(SouthwestCrossing, diffs, args);
	REQUIRE(trace.falls.size() == cancels.size());

	int up = 0, down = 0;
	int firstDive = 99, lastDive = 0;
	int modelFrames = 0, diveFrames = 0, modelDiffer = 0;
	int stickFrames = 0, stickDiveFrames = 0, stickBonks = 0, stickDiffer = 0;
	int fallNextFrames = 0, fallNextCaught = 0, fallNextDiffer = 0;
	int slowLeaveFrames = 0, slowLeaveLeft = 0, slowLeaveDiffer = 0;
	float slowest = 1000.0f, fastest = 0.0f;
	for (const HoverFlown& flown : trace.falls)
	{
		CHECK(flown.endsInDive);
		CHECK(flown.diveFrame >= 1);
		CHECK(flown.diveFrame <= flown.airFrames);
		// The leave along the edge's departure has the fall next, and the fall played from
		// it is one the metric script found there.
		CHECK(flown.fallNextCaught >= 1);
		(flown.up ? up : down)++;
		firstDive = std::min(firstDive, flown.diveFrame);
		lastDive = std::max(lastDive, flown.diveFrame);
		modelFrames += flown.modelFrames;
		diveFrames += flown.diveFrames;
		modelDiffer += flown.modelDiffer;
		stickFrames += flown.stickFrames;
		stickDiveFrames += flown.stickDiveFrames;
		stickBonks += flown.stickBonks;
		stickDiffer += flown.stickDiffer;
		fallNextFrames += flown.fallNextFrames;
		fallNextCaught += flown.fallNextCaught;
		fallNextDiffer += flown.fallNextDiffer;
		slowLeaveFrames += flown.slowLeaveFrames;
		slowLeaveLeft += flown.slowLeaveLeft;
		slowLeaveDiffer += flown.slowLeaveDiffer;
		slowest = std::min(slowest, flown.diveSpeed);
		fastest = std::max(fastest, flown.diveSpeed);
	}
	CHECK(diveFrames > 0);
	CHECK(modelDiffer == 0);
	// The dive under the search's other sticks: the strain in a dive is the model's too, and
	// so is the bonk where a stick takes the dive in under the side face. The game negates a
	// dive's speed there, and until 2026-12-06 the model kept its sign: 41 frames apart.
	CHECK(stickDiveFrames > 0);
	CHECK(stickBonks > 0);
	CHECK(stickDiffer == 0);
	// What the metric script holds for the stage is what the frame gives (2026-12-06): the
	// falls of each departure the fall is the next move from, searched again from the game's
	// state, and the slow leave of each idle frame at the edge, its walks tried again.
	CHECK(fallNextDiffer == 0);
	CHECK(slowLeaveFrames > 0);
	CHECK(slowLeaveLeft > 0);
	CHECK(slowLeaveDiffer == 0);

	char line[760];
	std::snprintf(line, sizeof(line), "%zu squish cancels in %d shots end in a dive: %d face up the edge at the departure and %d down it, the dive on the fall's frames %d to %d, the speed at the squish %.1f to %.1f; "
		"the air model played %d of their frames, %d of them the dive's, and differed from the game on %d; "
		"under the search's other sticks it played %d frames more, %d of them the dive's and %d of them a bonk, and differed on %d; "
		"the metric script's falls on %d departures, %d with a catch, differed from a search made again on %d; "
		"its slow leave on %d idle frames, %d with a walk that leaves, differed from the walks tried again on %d",
		cancels.size(), shots, up, down, firstDive, lastDive, double(slowest), double(fastest), modelFrames, diveFrames, modelDiffer, stickFrames, stickDiveFrames, stickBonks, stickDiffer,
		fallNextFrames, fallNextCaught, fallNextDiffer, slowLeaveFrames, slowLeaveLeft, slowLeaveDiffer);
	MESSAGE(line);
}

namespace
{
	// The frame of the fourth example's final run the slide's search takes over from: three
	// frames before the example's own dive, Mario turning toward the squish edge at 33.9 of
	// speed, 218 units inside it.
	constexpr int64_t SouthwestSlideFrom = 4430;

	// The ending's search on the fourth example with a slide's leave as its solution: the
	// frame a dive held on its slide carries Mario off the platform. Every state is judged
	// by the stage's validation, so a leave it keeps is one the stage keeps.
	class SlideLeaves : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.departed && int64_t(GetCurrentFrame()) == state.departureFrame
				&& state.approach == BitfsScEndingMetrics::Approach::DIVE_SLIDE;
		}
	};
}

// The slide to the edge (ROADMAP 4.27, 2026-11-24; the maintainer's idea): a dive with no pause
// and no rollout, held on its slide until the slide carries Mario off the squish edge. The
// slide runs up the slope there and slows by itself. From the fourth example's final run,
// the movie's inputs up to three frames before its dive and then the stage's run and slide
// moves alone, the search makes such leaves: each is named the slide's approach by the
// metric script, leaves the platform from the slide, and passes the stage's validation,
// which refuses a leave that moves off the edge faster than `maxLeaveSpeed`. One thread,
// deterministic.
TEST_CASE("sc-ending: a dive held on its slide carries Mario off the squish edge in a fall the stage keeps")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs args = SouthwestArgs();
	args.weightDive = 0;
	args.weightBrake = 0;
	const int shots = 20;
	auto leaves = RunSouthwestAs<SlideLeaves>(resources[0], args, SouthwestSlideFrom, shots, 100000);
	REQUIRE(!leaves.empty());

	int64_t first = std::numeric_limits<int64_t>::max();
	float slowest = 1000.0f;
	for (const auto& leave : leaves)
	{
		const BitfsScEndingSolution& solution = leave.data;
		CHECK(solution.approach == int(BitfsScEndingMetrics::Approach::DIVE_SLIDE));
		CHECK(solution.leaveAction == ACT_DIVE_SLIDE);
		CHECK(solution.departureFrame > SouthwestSlideFrom);
		first = std::min(first, int64_t(solution.departureFrame));
		slowest = std::min(slowest, solution.leaveSpeed);
	}

	// The example pauses three frames on its dive and the slide does not, so the slide's
	// frames are three ahead of the movie's: the example's leave at 4443 is frame 4440 here.
	char line[240];
	std::snprintf(line, sizeof(line), "%zu slides in %d shots left the squish edge in a fall; the first %lld frame(s) after the frame the example's dive recover leaves on; the slowest slid at %.2f on its last frame",
		leaves.size(), shots, (long long)(first - (SouthwestLeave - 3)), double(slowest));
	MESSAGE(line);
}

namespace
{
	// The ending's search on the fourth example with a run off's squish cancels as its
	// solutions: those whose approach the metric script names RUN_OFF.
	class RunOffCancels : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.squishCancel && state.approach == BitfsScEndingMetrics::Approach::RUN_OFF;
		}
	};
}

// The searched run off along the edge (ROADMAP 4.34, 2026-12-01). From the fourth example's
// final run, the movie's inputs up to three frames before its dive and then the stage's moves
// with the dive recover, the slide and the brake off, the search finds squish cancels off a
// run: Mario leaves the squish edge walking at over 16 of speed, the metric script names the
// approach RUN_OFF, and the probe cancels the squish in the game. From this run every such
// fall is caught after five air frames or fewer, a frame sooner than the example's own fall,
// and keeps its speed to the squish. The other kind of fall a run off has, the ceiling stop,
// takes six air frames here, and from this run the tilt does not last them: none of 203
// squish cancels in 300 shots had one. The stop itself is checked without the game
// (test_bitfs_ending_geometry.cpp) and frame by frame against it (the case on the example's
// fall above). The air model is played beside the game on every frame of these falls, and on
// each again under the 32 sticks the fall's search plays. One thread, deterministic.
TEST_CASE("sc-ending: the searched run off leaves at over 16 and is caught after five air frames")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs args = SouthwestArgs();
	args.weightDive = 0;
	args.weightDiveSlide = 0;
	args.weightBrake = 0;
	const int shots = 60;
	auto cancels = RunSouthwestAs<RunOffCancels>(resources[0], args, SouthwestSlideFrom, shots, 100000);
	REQUIRE(!cancels.empty());

	int stopped = 0;
	int moving = 0;
	int sooner = 0; // squished after five air frames or fewer
	float slowestLeave = 1000.0f;
	float fastestLeave = 0.0f;
	float fastestSquish = 0.0f;
	for (const auto& cancel : cancels)
	{
		const BitfsScEndingSolution& solution = cancel.data;
		CHECK(solution.approach == int(BitfsScEndingMetrics::Approach::RUN_OFF));
		CHECK(solution.leaveAction == ACT_WALKING);
		CHECK(solution.leaveSpeed > BitfsScEndingMetrics::RunOffSpeed);
		CHECK(solution.departureFrame > SouthwestSlideFrom);
		CHECK(std::fabs(solution.probeSpeed) >= args.squishMinSpeed);
		CHECK(solution.probeHeight - BitfsScEndingMetrics::LavaHeight >= args.squishMinClearance);
		if (solution.ceilingStop != 0)
		{
			CHECK(solution.fSpd == 0.0f);
			stopped++;
		}
		else
		{
			moving++;
			fastestSquish = std::max(fastestSquish, solution.fSpd);
		}
		sooner += solution.squishFrame - solution.departureFrame <= 5 ? 1 : 0;
		slowestLeave = std::min(slowestLeave, solution.leaveSpeed);
		fastestLeave = std::max(fastestLeave, solution.leaveSpeed);
	}
	CHECK(moving > 0);
	CHECK(sooner == int(cancels.size()));

	// The air model beside the game on these falls, and on each of their frames under the
	// sticks the fall's search plays (2026-12-06): the strain on a fall at 18 to 27 of speed.
	// No stick takes such a fall in under the side face within one frame here, so none of
	// these frames is a bonk. A fall's bonk is checked without the game
	// (test_bitfs_ending_geometry.cpp), and a dive's on the game in the dive's case above.
	std::vector<M64Diff> diffs;
	for (const auto& cancel : cancels)
	{
		if (!cancel.m64Diff.frames.empty())
			diffs.push_back(cancel.m64Diff);
	}
	REQUIRE(diffs.size() == cancels.size());
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());
	auto trace = TopLevelScriptBuilder<HoverTrace>::Build(m64)
		.ImportResource(&resources[0])
		.ConfigureMetricScript(args)
		.Run(SouthwestCrossing, diffs, args);
	REQUIRE(trace.falls.size() == cancels.size());
	int modelFrames = 0, modelDiffer = 0;
	int stickFrames = 0, stickDiffer = 0;
	int fallNextFrames = 0, fallNextDiffer = 0;
	for (const HoverFlown& flown : trace.falls)
	{
		// A run off's departure has the fall next, and the fall played from it is one the
		// metric script found there.
		CHECK(flown.fallNextCaught >= 1);
		modelFrames += flown.modelFrames;
		modelDiffer += flown.modelDiffer;
		stickFrames += flown.stickFrames;
		stickDiffer += flown.stickDiffer;
		fallNextFrames += flown.fallNextFrames;
		fallNextDiffer += flown.fallNextDiffer;
	}
	CHECK(modelFrames > 0);
	CHECK(modelDiffer == 0);
	CHECK(stickFrames > 0);
	CHECK(stickDiffer == 0);
	// The falls the metric script holds on those departures are the ones a search made
	// again from the game's state finds (2026-12-06).
	CHECK(fallNextDiffer == 0);

	char line[640];
	std::snprintf(line, sizeof(line), "%zu squish cancels off a run in %d shots, the leaves at %.2f to %.2f of speed: %d kept their speed to the squish, the fastest at %.2f, and %d ended in a ceiling stop; %d were squished after five air frames or fewer; "
		"the air model played %d of their frames and differed from the game on %d; under the search's other sticks it played %d frames more and differed on %d; "
		"the metric script's falls on %d departures differed from a search made again on %d",
		cancels.size(), shots, double(slowestLeave), double(fastestLeave), moving, double(fastestSquish), stopped, sooner, modelFrames, modelDiffer, stickFrames, stickDiffer,
		fallNextFrames, fallNextDiffer);
	MESSAGE(line);
}

namespace
{
	// The ending's search on the fourth example with its moves chosen for it from the last
	// crossing on, and a state of that path as its solution. SnakeOnce plays the snake, and
	// the state the move ends on is the solution. DownhillRun plays the run's own frame, the
	// minimum downhill angle, and the state a number of frames after the crossing is the
	// solution. SnakeThenRun plays the snake and then that frame, to the same number.
	class SnakeOnce : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		void SelectMovementOptions() override { AddMovementOption(CustomMoves::SNAKE); }
		bool IsSolution() override { return int64_t(GetCurrentFrame()) > SouthwestCrossing; }
	};

	class DownhillRun : public ReplayedEnding
	{
	public:
		DownhillRun(Alias_Scattershot_BitfsScEnding& scattershot, const BitfsScEndingArgs& args, int64_t replayBefore, int frames)
			: ReplayedEnding(scattershot, args, replayBefore), _frames(frames) {}

		void SelectMovementOptions() override { AddMovementOption(CustomMoves::RUN_DOWNHILL_MIN); }
		bool IsSolution() override { return int64_t(GetCurrentFrame()) == SouthwestCrossing + _frames; }

	private:
		int _frames;
	};

	class SnakeThenRun : public ReplayedEnding
	{
	public:
		SnakeThenRun(Alias_Scattershot_BitfsScEnding& scattershot, const BitfsScEndingArgs& args, int64_t replayBefore, int frames)
			: ReplayedEnding(scattershot, args, replayBefore), _frames(frames) {}

		void SelectMovementOptions() override
		{
			AddMovementOption(int64_t(GetCurrentFrame()) == SouthwestCrossing ? CustomMoves::SNAKE : CustomMoves::RUN_DOWNHILL_MIN);
		}
		bool IsSolution() override { return int64_t(GetCurrentFrame()) >= SouthwestCrossing + _frames; }

	private:
		int _frames;
	};

	// Paths from the fourth example's last crossing, replayed frame by frame. After each
	// frame: Mario's height above the lava, his speed, whether he walks, and whether the
	// game slowed the walk for the slope, which it does where his facing is in the uphill
	// half of the floor the frame began on (apply_slope_accel). And for each path, whether
	// one more frame of its last stick is a lava boost: he has reached the lava.
	class RunTrace : public TopLevelScript<Sm64Resource>
	{
	public:
		struct Frame
		{
			float height = 0;
			float speed = 0;
			bool walking = false;
			bool climbed = false;
		};
		class CustomScriptStatus
		{
		public:
			float startHeight = 0;
			float startSpeed = 0;
			std::vector<std::vector<Frame>> paths; // one per diff
			std::vector<bool> lavaNext;            // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		RunTrace(const std::vector<M64Diff>& diffs) : _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			LongLoad(SouthwestCrossing);
			CustomStatus.startHeight = marioState->pos[1] - BitfsScEndingMetrics::LavaHeight;
			CustomStatus.startSpeed = marioState->forwardVel;
			for (const M64Diff& diff : _diffs)
			{
				std::vector<Frame> path;
				bool lavaNext = false;
				ExecuteAdhoc([&]()
					{
						Inputs last;
						for (const auto& [frame, inputs] : diff.frames)
						{
							AdvanceFrameWrite(inputs);
							const int floorDYaw = int16_t(marioState->floorAngle - marioState->faceAngle[1]);
							path.push_back(Frame { marioState->pos[1] - BitfsScEndingMetrics::LavaHeight, marioState->forwardVel,
								marioState->action == ACT_WALKING || marioState->action == ACT_FINISH_TURNING_AROUND,
								floorDYaw <= -0x4000 || floorDYaw >= 0x4000 });
							last = inputs;
						}
						AdvanceFrameWrite(last);
						lavaNext = marioState->action == ACT_LAVA_BOOST;
						return true;
					});
				CustomStatus.paths.push_back(path);
				CustomStatus.lavaNext.push_back(lavaNext);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		std::vector<M64Diff> _diffs;
	};
}

// The snake (ROADMAP 4.53, 2026-12-14; the maintainer's word): a climb before the downhill
// run, and the turn back onto it, as one move. The run to the squish edge is downhill along
// the low edge and has to stay above the lava, so how long it can go on depends on how high
// it begins. From the fourth example's last crossing Mario is 12.5 above the lava at 29.5 of
// speed. The run's own frame, the minimum downhill angle, has eight frames from there:
// after them it is 3.3 above the lava at 37.5, and on one more frame of the same stick the
// lava burns him. The snake's frames are walks. On each frame of the climb the game slows
// the walk for the slope, by 0.3 to 0.5, and the move ends on its first frame that faces
// downhill again, which gains 1.3 to 1.4. A snake of eight frames ends 45 above the lava at
// 27.8: 42 units higher than the plain run after as many frames, and 10 of speed slower.
// That height is the room the snake is for. Sixteen frames after the crossing, a run that
// began with a snake and went on at the minimum downhill angle is still 32 to 58 above the
// lava. One thread, deterministic.
TEST_CASE("sc-ending: the snake climbs, turns back onto the downhill run and leaves Mario higher above the lava")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());

	const BitfsScEndingArgs args = SouthwestArgs();
	const int plainFrames = 8;
	const int longFrames = 16;
	auto plain = RunSouthwestAs<DownhillRun>(resources[0], args, SouthwestCrossing, 1, 1, plainFrames);
	REQUIRE(plain.size() == 1);
	auto snakes = RunSouthwestAs<SnakeOnce>(resources[0], args, SouthwestCrossing, 3, 100000);
	REQUIRE(!snakes.empty());
	auto runs = RunSouthwestAs<SnakeThenRun>(resources[0], args, SouthwestCrossing, 3, 100000, longFrames);
	REQUIRE(!runs.empty());

	std::vector<M64Diff> diffs;
	diffs.push_back(plain[0].m64Diff);
	for (const auto& snake : snakes)
		diffs.push_back(snake.m64Diff);
	for (const auto& run : runs)
		diffs.push_back(run.m64Diff);
	auto trace = TopLevelScriptBuilder<RunTrace>::Build(m64).ImportResource(&resources[0]).Run(diffs);
	REQUIRE(trace.paths.size() == diffs.size());

	// The plain run: every frame a walk that faces downhill and gains speed, and no room
	// for another.
	const auto& plainPath = trace.paths[0];
	REQUIRE(plainPath.size() == size_t(plainFrames));
	{
		float last = trace.startSpeed;
		for (const auto& frame : plainPath)
		{
			CHECK(frame.walking);
			CHECK(!frame.climbed);
			CHECK(frame.speed > last);
			last = frame.speed;
		}
	}
	CHECK(trace.lavaNext[0]);

	// The snakes. A frame that faces up the slope is slower than the frame before it, and a
	// frame that faces down it is faster. Every snake has a frame of the first kind and ends
	// on one of the second. After as many frames, the plain run is lower and faster.
	size_t shortest = snakes.empty() ? 0 : 1000, longest = 0;
	size_t gainFrames = 0;
	float gain = 0.0f, gainHeight = 0.0f, gainSpeed = 0.0f;
	for (size_t i = 0; i < snakes.size(); i++)
	{
		const auto& path = trace.paths[1 + i];
		REQUIRE(path.size() >= 2);
		shortest = std::min(shortest, path.size());
		longest = std::max(longest, path.size());
		int climbs = 0;
		float last = trace.startSpeed;
		for (const auto& frame : path)
		{
			CHECK(frame.walking);
			CHECK(frame.climbed == (frame.speed < last));
			climbs += frame.climbed ? 1 : 0;
			last = frame.speed;
		}
		CHECK(climbs >= 1);
		CHECK(!path.back().climbed);
		if (path.size() > plainPath.size())
			continue;
		const auto& beside = plainPath[path.size() - 1];
		CHECK(path.back().height > beside.height);
		CHECK(path.back().speed < beside.speed);
		if (path.back().height - beside.height > gain)
		{
			gain = path.back().height - beside.height;
			gainFrames = path.size();
			gainHeight = path.back().height;
			gainSpeed = path.back().speed;
		}
	}
	CHECK(gain > 20.0f);

	// The room: a run that began with a snake is still on the top, above where the plain
	// run ended, twice as many frames after the crossing.
	float lowest = 1000.0f, highest = 0.0f;
	for (size_t i = 0; i < runs.size(); i++)
	{
		const auto& path = trace.paths[1 + snakes.size() + i];
		REQUIRE(path.size() >= size_t(longFrames));
		for (const auto& frame : path)
			CHECK(frame.walking);
		CHECK(!path.back().climbed);
		CHECK(path.back().height > plainPath.back().height);
		lowest = std::min(lowest, path.back().height);
		highest = std::max(highest, path.back().height);
	}

	char line[400];
	std::snprintf(line, sizeof(line), "from %.1f above the lava at %.2f: the plain run is %.1f above it at %.2f after %d frames; %zu snakes of %zu to %zu frames, one of %zu ending %.1f above the lava at %.2f, %.1f higher than the plain run after as many; %zu runs that began with a snake are %.1f to %.1f above the lava after %d frames",
		double(trace.startHeight), double(trace.startSpeed), double(plainPath.back().height), double(plainPath.back().speed), plainFrames,
		snakes.size(), shortest, longest, gainFrames, double(gainHeight), double(gainSpeed), double(gain),
		runs.size(), double(lowest), double(highest), longFrames);
	MESSAGE(line);
}

namespace
{
	// From a frame of a movie's run: what Z does with the stick at Mario's facing, with no
	// stick and with the stick against his facing, and the speeds of the crouch slide and of
	// the turnaround from there, a frame each, every one played and reverted.
	class CrouchSlideTrace : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			float speed = 0;               // Mario's speed on the frame
			uint32_t withStick = 0;        // his action after Z with the stick at his facing,
			uint32_t neutral = 0;          // with no stick,
			uint32_t heldBack = 0;         // and with the stick against his facing
			std::vector<float> slide;      // the crouch slide's speed after each frame: the stick at the facing on Z's frame, none after
			std::vector<float> turnaround; // the turnaround's, the stick held against the facing
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		CrouchSlideTrace(int64_t frame, int frames) : _frame(frame), _frames(frames) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_frame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			CustomStatus.speed = marioState->forwardVel;
			const auto ahead = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
			const auto back = Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + 0x8000), 32, camera->yaw);

			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(Inputs(Buttons::Z, ahead.first, ahead.second));
					CustomStatus.withStick = marioState->action;
					CustomStatus.slide.push_back(marioState->forwardVel);
					for (int i = 1; i < _frames && marioState->action == ACT_CROUCH_SLIDE; i++)
					{
						AdvanceFrameWrite(Inputs(0, 0, 0));
						CustomStatus.slide.push_back(marioState->forwardVel);
					}
					return true;
				});
			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(Inputs(Buttons::Z, 0, 0));
					CustomStatus.neutral = marioState->action;
					return true;
				});
			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(Inputs(Buttons::Z, back.first, back.second));
					CustomStatus.heldBack = marioState->action;
					CustomStatus.turnaround.push_back(marioState->forwardVel);
					for (int i = 1; i < _frames && marioState->action == ACT_TURNING_AROUND; i++)
					{
						AdvanceFrameWrite(Inputs(0, back.first, back.second));
						CustomStatus.turnaround.push_back(marioState->forwardVel);
					}
					return true;
				});
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _frame;
		int _frames;
	};
}

// The crouch slide (ROADMAP 4.33, 2026-11-30): Z on a run. The game reads Z on a walk only
// after the brake and the turnaround (act_walking), so Z is a crouch slide with the stick
// held and not back; with no stick the frame is the brake, and with the stick against the
// facing at 16 of speed or more the turnaround. The slide is the dive's slide without the
// dive: each frame it loses about a twelfth of its speed and what the slope takes along
// its path, so it slows by itself, and by less the slower it is. The fourth example at
// 4430, Mario running up the top at an angle to the slope at 33.85: the slide loses 4.0,
// 3.9, 3.1 and 2.2 where a turnaround takes 4.9 on every frame. So from a run's speed the
// turnaround is the faster brake, and the slide's use is that it needs no stop after it.
TEST_CASE("sc-ending: Z on a run is a crouch slide with the stick held; it slows by itself, and by less than a turnaround")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());

	const int frames = 4;
	auto trace = TopLevelScriptBuilder<CrouchSlideTrace>::Build(m64).ImportResource(&resources[0]).Run(SouthwestSlideFrom, frames);
	CHECK(trace.speed > 29.0f);
	CHECK(trace.withStick == ACT_CROUCH_SLIDE);
	CHECK(trace.neutral == ACT_BRAKING);
	CHECK(trace.heldBack == ACT_TURNING_AROUND);
	REQUIRE(trace.slide.size() == size_t(frames));
	REQUIRE(trace.turnaround.size() == size_t(frames));
	float lastLoss = 1000.0f;
	for (int i = 0; i < frames; i++)
	{
		const float slideLoss = (i == 0 ? trace.speed : trace.slide[size_t(i) - 1]) - trace.slide[size_t(i)];
		const float turnLoss = (i == 0 ? trace.speed : trace.turnaround[size_t(i) - 1]) - trace.turnaround[size_t(i)];
		CHECK(slideLoss > 0.0f);      // the slide slows by itself, every frame,
		CHECK(slideLoss < lastLoss);  // by less the slower it is,
		CHECK(slideLoss < turnLoss);  // and by less than the turnaround,
		CHECK(turnLoss > 4.7f);       // which takes 4.9 a frame up the slope
		CHECK(turnLoss < 5.1f);
		lastLoss = slideLoss;
	}

	char line[240];
	std::snprintf(line, sizeof(line), "from %.2f: the crouch slide %.2f, %.2f, %.2f, %.2f; the turnaround %.2f, %.2f, %.2f, %.2f",
		double(trace.speed), double(trace.slide[0]), double(trace.slide[1]), double(trace.slide[2]), double(trace.slide[3]),
		double(trace.turnaround[0]), double(trace.turnaround[1]), double(trace.turnaround[2]), double(trace.turnaround[3]));
	MESSAGE(line);
}

namespace
{
	// The fourth example's run toward the squish edge, three frames before the frame the
	// slide's search takes over from, and the frames this script turns up the slope from
	// there before its own dive: a dive recover from that frame lands on the platform.
	constexpr int64_t SouthwestRecoverFrom = 4428;
	constexpr int SouthwestRecoverTurn = 7;

	// From a frame of a movie's run toward the squish edge: a dive recover of this script's
	// own, played to its landing stop's first frame. First a turn straight up the slope,
	// then the dive straight ahead with the pause buffer, as the stage's, and the rollout
	// with the stick held at the facing. Then what each of four inputs makes of the
	// landing's frame, played and reverted, and what the stage's metric script calls the
	// landing and the stop after it.
	class LandingFrameTrace : public TopLevelScript<Sm64Resource, BitfsScEndingMetrics>
	{
	public:
		struct After
		{
			uint32_t action = 0;
			uint32_t prevAction = 0; // the action before it: what the frame began as, where Mario ran off the edge on it
			float speed = 0;
		};
		class CustomScriptStatus
		{
		public:
			bool landed = false;
			std::string flight; // the dive recover's frames, for a failure's message: the action, the speed and the distance inside the squish edge
			float speed = 0;    // Mario's speed on the landing stop's first frame
			float inside = 0;   // and how far inside the +z squish edge he is, by the face
			BitfsScEndingMetrics::Phase phase = BitfsScEndingMetrics::Phase::SWING;
			BitfsScEndingMetrics::Approach approach = BitfsScEndingMetrics::Approach::NONE;
			After stick;     // a full stick at the facing
			After stickZ;    // the same with Z
			After stickBack; // a full stick against the facing
			After stickB;    // a full stick at the facing, and B
			After neutral;   // no stick
			bool stopBoosted = true; // what the metric script calls the stop after the landing: boosted, and its phase
			BitfsScEndingMetrics::Phase stopPhase = BitfsScEndingMetrics::Phase::SWING;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		LandingFrameTrace(int64_t frame, int turnFrames) : _frame(frame), _turnFrames(turnFrames) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_frame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			Object* pyramid = &objectPool[84];
			auto inside = [&]()
			{
				const auto face = BitfsScEndingMetrics::Face::Of(pyramid);
				return face.EdgeOut(0, 1, marioState->pos[0], marioState->pos[2]) - face.Out(0, 1, marioState->pos[0], marioState->pos[2]);
			};
			auto note = [&]()
			{
				CustomStatus.flight += std::string(Sm64ActionName(marioState->action)) + " " + std::to_string(marioState->forwardVel) + " at " + std::to_string(inside()) + "; ";
			};

			// The turn: a full stick straight up the slope, or as far toward it as the game
			// turns without a turnaround. Up the slope the top rises under the dive and the
			// rollout as fast as they climb, so both are short.
			for (int i = 0; i < _turnFrames; i++)
			{
				const int16_t uphill = atan2s(-pyramid->oTiltingPyramidNormalZ, -pyramid->oTiltingPyramidNormalX);
				const int away = int(int16_t(uphill - marioState->faceAngle[1]));
				const int16_t yaw = std::abs(away) > 0x4000 ? int16_t(marioState->faceAngle[1] + (away > 0 ? 0x4000 : -0x4000)) : uphill;
				const auto turn = Inputs::GetClosestInputByYawHau(yaw, 32, camera->yaw);
				AdvanceFrameWrite(Inputs(0, turn.first, turn.second));
			}

			const auto dive = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
			AdvanceFrameWrite(Inputs(Buttons::B | Buttons::START, dive.first, dive.second));
			AdvanceFrameWrite(Inputs(0, 0, 0));
			AdvanceFrameWrite(Inputs(Buttons::START, 0, 0));
			AdvanceFrameWrite(Inputs(0, 0, 0));
			note();
			for (int i = 0; i < 16 && marioState->action != ACT_FREEFALL_LAND_STOP; i++)
			{
				const auto held = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
				AdvanceFrameWrite(Inputs(marioState->action == ACT_DIVE_SLIDE ? Buttons::B : 0, held.first, held.second));
				note();
			}
			if (marioState->action != ACT_FREEFALL_LAND_STOP)
				return false;

			CustomStatus.landed = true;
			CustomStatus.speed = marioState->forwardVel;
			CustomStatus.inside = inside();
			const auto landing = GetMetrics(int64_t(GetCurrentFrame()));
			CustomStatus.phase = landing.phase;
			CustomStatus.approach = landing.approach;

			const auto ahead = Inputs::GetClosestInputByYawHau(marioState->faceAngle[1], 32, camera->yaw);
			const auto back = Inputs::GetClosestInputByYawHau(int16_t(marioState->faceAngle[1] + 0x8000), 32, camera->yaw);
			Play(Inputs(0, ahead.first, ahead.second), CustomStatus.stick, marioState);
			Play(Inputs(Buttons::Z, ahead.first, ahead.second), CustomStatus.stickZ, marioState);
			Play(Inputs(0, back.first, back.second), CustomStatus.stickBack, marioState);
			Play(Inputs(Buttons::B, ahead.first, ahead.second), CustomStatus.stickB, marioState);
			Play(Inputs(0, 0, 0), CustomStatus.neutral, marioState);
			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(Inputs(0, 0, 0));
					const auto stop = GetMetrics(int64_t(GetCurrentFrame()));
					CustomStatus.stopBoosted = stop.boosted;
					CustomStatus.stopPhase = stop.phase;
					return true;
				});
			return true;
		}
		bool assertion() override { return CustomStatus.landed; }

	private:
		int64_t _frame;
		int _turnFrames;

		// One frame with an input, read and reverted.
		void Play(Inputs inputs, After& after, MarioState* marioState)
		{
			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(inputs);
					after.action = marioState->action;
					after.prevAction = marioState->prevAction;
					after.speed = marioState->forwardVel;
					return true;
				});
		}
	};
}

// The boost rests on one frame (ROADMAP 4.33, 2026-11-30; the maintainer's idea): a landing
// stop's first frame still has the landing's speed. A stick on it turns the stop into a run
// at that speed on the same frame, a stick with Z into a crouch slide at it, and a stick held
// back into a turnaround at it; with no stick the stop takes the speed. The fourth example
// from 4428: seven frames turned up the slope, a dive, and a rollout with the stick held
// ahead, which lands 26 units inside the squish edge at 45.7. Mario runs off the edge on
// the landing's frame whichever of the three he does, so each is read from the action the
// fall came out of. No dive recover on this movie lands further inside: with any turn and
// any held stick the rollout flies past the squish edge or lands within 26 units of it,
// which is why the boost itself finds nothing here (ROADMAP 4.33). What the metric script
// calls a landing that is run on from, boosted, is therefore not pinned by a test; the runs
// on the pipeline's own hand-overs show it.
TEST_CASE("sc-ending: on a landing stop's first frame a stick is a run at the landing's speed, with Z a crouch slide, held back a turnaround")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	M64 m64(SouthwestMovie(pipeline));
	REQUIRE(m64.load());

	const BitfsScEndingArgs args = SouthwestArgs();
	auto trace = TopLevelScriptBuilder<LandingFrameTrace>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(SouthwestRecoverFrom, SouthwestRecoverTurn);
	INFO("the dive recover's frames from the pause on: ", trace.flight);
	REQUIRE_MESSAGE(trace.landed, "the dive recover did not land");
	using Phase = BitfsScEndingMetrics::Phase;
	using Approach = BitfsScEndingMetrics::Approach;

	// The landing: a dive recover's, on the platform, with its speed.
	CHECK(trace.phase == Phase::EDGE);
	CHECK(trace.approach == Approach::DIVE_RECOVER);
	CHECK(trace.speed > 40.0f);
	CHECK(trace.inside > 0.0f);
	CHECK(trace.inside < trace.speed); // a frame at that speed takes him off the edge

	// A stick: the run at the landing's speed, which the slope changes by under a unit.
	const bool ran = trace.stick.action == ACT_WALKING || trace.stick.prevAction == ACT_WALKING;
	CHECK(ran);
	CHECK(trace.stick.speed > trace.speed - 1.5f);
	CHECK(trace.stick.speed < trace.speed + 1.5f);

	// A stick and Z: the crouch slide, on the same frame, slower by its first frame's loss.
	const bool slid = trace.stickZ.action == ACT_CROUCH_SLIDE || trace.stickZ.prevAction == ACT_CROUCH_SLIDE;
	CHECK(slid);
	CHECK(trace.stickZ.speed < trace.stick.speed);
	CHECK(trace.stickZ.speed > trace.speed - 8.0f);

	// A stick held back: the turnaround, which takes 4.9 a frame up the slope.
	const bool turned = trace.stickBack.action == ACT_TURNING_AROUND || trace.stickBack.prevAction == ACT_TURNING_AROUND;
	CHECK(turned);
	CHECK(trace.stickBack.speed < trace.speed - 4.0f);
	CHECK(trace.stickBack.speed > trace.speed - 6.0f);

	// A stick and B: the run's dive, on the same frame, at the landing's speed and the
	// dive's 15, 48 at the most. It is how a second dive recover begins with no frame of
	// the run between. Up this slope the dive lands on its own frame, so the frame ends on
	// its slide.
	const bool dived = trace.stickB.action == ACT_DIVE || (trace.stickB.action == ACT_DIVE_SLIDE && trace.stickB.prevAction == ACT_DIVE);
	CHECK(dived);
	CHECK(trace.stickB.speed > 47.0f);
	CHECK(trace.stickB.speed < 49.0f);

	// No stick: the stop takes the speed, and the metric script carries nothing on.
	CHECK(trace.neutral.action == ACT_FREEFALL_LAND_STOP);
	CHECK(trace.neutral.speed == 0.0f);
	CHECK(!trace.stopBoosted);
	CHECK(trace.stopPhase == Phase::EDGE);

	char line[240];
	std::snprintf(line, sizeof(line), "the landing at %.2f, %.1f inside the squish edge; after a stick %.2f, a stick and Z %.2f, a stick held back %.2f",
		double(trace.speed), double(trace.inside), double(trace.stick.speed), double(trace.stickZ.speed), double(trace.stickBack.speed));
	MESSAGE(line);
}

namespace
{
	// A squish cancel by the C-up NUT spot trick (the glossary), as a movie beside the config's
	// movie. Two of them: an ending run found each on the track movie (2026-12-16; ROADMAP
	// 4.11), and each movie is the track movie to the stages' start with that run's inputs
	// after it. The setup is the fourth example's: oscillations in corner 3, the squish off the
	// +z edge. In both the dive recover lands, a frame of no input takes the landing's speed,
	// and the quickturn leaves Mario idle right at the squish edge, with C-up on the
	// quickturn's first frame, which zoomed the camera in. On the idle frame comes the press,
	// with a small stick.
	struct CUpTrick
	{
		const char* movie;
		int64_t crossing;  // the hand-over's last crossing, which the ending began at
		int64_t idle;      // Mario idle after the quickturn: the frame of the press
		int64_t last;      // the last frame before the trick's fall
		int64_t departure; // the departure
		int64_t squish;    // the frame before the squish
	};
	constexpr CUpTrick CUpTricks[] = {
		// The press's walk is at 2.94, and first person slows it down by 1 a frame. Three frames
		// later Mario is at 0.94 on a NUT spot, and the fall departs on its first frame.
		{ "bitfs-cup-nut-spot-trick-jp.m64", 3607, 3631, 3634, 3635, 3640 },
		// The press's walk is under 1, and Mario is on a NUT spot a frame later. The fall's
		// first frame is a hover: he is in the air with the pyramid still his platform, and
		// departs on the next frame.
		{ "bitfs-cup-nut-spot-trick-hover-jp.m64", 3603, 3627, 3628, 3630, 3635 },
	};

	fs::path CUpTrickMovie(const PipelineConfig& pipeline, const CUpTrick& trick)
	{
		return pipeline.m64.parent_path() / trick.movie;
	}

	BitfsScEndingArgs CUpTrickArgs(const CUpTrick& trick)
	{
		BitfsScEndingArgs args = SouthwestArgs(); // the same setup
		args.initialFrame = trick.crossing;
		return args;
	}

	// The ending's search on one of those movies with the C-up move played once, on the idle
	// frame: the movie's inputs up to the move without their C-up, the move, and after it the
	// move the stage chooses. Where `pressedBefore` is a frame before the move, C-up is pressed
	// there: a zoom in that is not the move's. A solution is a departure after the move. Every
	// frame is judged by the stage's own rules.
	class CUpOnce : public ReplayedEnding
	{
	public:
		CUpOnce(Alias_Scattershot_BitfsScEnding& scattershot, const BitfsScEndingArgs& args, int64_t moveFrame, int64_t pressedBefore)
			: ReplayedEnding(scattershot, args, moveFrame), _moveFrame(moveFrame), _pressedBefore(pressedBefore) {}

		void SelectMovementOptions() override
		{
			if (int64_t(GetCurrentFrame()) == _moveFrame)
				AddMovementOption(CustomMoves::CUP_DECEL);
			else
				ReplayedEnding::SelectMovementOptions();
		}

		bool ApplyMovement() override
		{
			const int64_t frame = int64_t(GetCurrentFrame());
			if (frame >= _moveFrame)
				return ReplayedEnding::ApplyMovement();
			Inputs inputs = GetInputs(frame);
			inputs.buttons &= uint16_t(~Buttons::C_UP);
			if (frame == _pressedBefore)
				inputs.buttons |= Buttons::C_UP;
			AdvanceFrameWrite(inputs);
			return true;
		}

		bool IsSolution() override
		{
			const int64_t frame = int64_t(GetCurrentFrame());
			return frame > _moveFrame && GetMetrics(frame).departed;
		}

	private:
		int64_t _moveFrame;
		int64_t _pressedBefore;
	};

	// A walk in first person without the stage's C-up move, on the fourth example. From the
	// final run at SouthwestSlideFrom the stage's run to the squish edge and its release are
	// drawn against each other while Mario runs, and the release is played on every frame of
	// the brake. Where the brake has stopped him, this class presses C-up twice, a frame
	// apart: the first press zooms the camera in, the second turns the C-up mode on. The
	// second comes with a full stick straight off the squish edge, a walk from the stop at
	// about 8 of speed. Frames of no input follow: in first person the walk is a slowdown of
	// 1 a frame, which no stick ends. Near the edge it carries Mario off the platform, at
	// whatever speed it has left. Further in it stops him on the platform. A solution is a
	// departure after the presses, or Mario standing in first person. Of the stage's rules
	// only the death rule is kept.
	class FirstPersonWalk : public ReplayedEnding
	{
	public:
		using ReplayedEnding::ReplayedEnding;

		void SelectMovementOptions() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			if (marioState->action == ACT_WALKING)
				AddRandomMovementOption({ {CustomMoves::RUN_TO_EDGE, 1}, {CustomMoves::RELEASE, 1} });
			else
				AddMovementOption(CustomMoves::RELEASE);
		}

		bool ApplyMovement() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			const int16_t* flags = static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
			if (int64_t(GetCurrentFrame()) < SouthwestSlideFrom)
				return ReplayedEnding::ApplyMovement();
			if (*flags & CamMoveCUpMode)
			{
				AdvanceFrameWrite(Inputs(0, 0, 0));
				return true;
			}
			if (marioState->action != ACT_BRAKING_STOP)
				return ReplayedEnding::ApplyMovement();
			AdvanceFrameWrite(Inputs(Buttons::C_UP, 0, 0));
			AdvanceFrameWrite(Inputs(0, 0, 0));
			// Straight off the +z edge is the game's angle 0.
			const auto stick = Inputs::GetClosestInputByYawHau(0, 32.0f, camera->yaw);
			AdvanceFrameWrite(Inputs(Buttons::C_UP, stick.first, stick.second));
			return (*flags & CamMoveCUpMode) != 0;
		}

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		bool IsSolution() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			const int64_t frame = int64_t(GetCurrentFrame());
			const auto state = GetMetrics(frame);
			if (state.departed)
				return frame == state.departureFrame && Pressed(frame);
			return marioState->action == ACT_FIRST_PERSON;
		}

	private:
		// Whether a frame of the path, before `frame`, has C-up: this class's presses. A brake
		// that leaves the platform before them is no solution.
		bool Pressed(int64_t frame)
		{
			for (int64_t earlier = SouthwestSlideFrom; earlier < frame; earlier++)
				if (GetInputs(earlier).buttons & Buttons::C_UP)
					return true;
			return false;
		}
	};

	// One frame played from the last frame before the trick's fall, as the game ends it.
	struct CUpFall
	{
		bool firstPerson = false;     // the update's input flags: first person,
		bool offFloor = false;        // and no floor within 100 under Mario as it began
		uint32_t action = 0;          // his action at the frame's end
		float speed = 0;              // his forward speed then
		float ySpeed = 0;             // his vertical speed then
		bool trickFall = false;       // the metric script's cUpNutFall
		bool departed = false;        // the frame is the departure
		bool hover = false;           // it ended in the air with the pyramid still his platform
		bool landed = false;          // it ended on the ground with the pyramid his platform: back on the top
		// After a landing, the next frame under no input.
		bool dropped = false;         // it ended in the air
		float nextYSpeed = 0;         // his vertical speed at its end
		bool nextTrickFall = false;   // the metric script's cUpNutFall on it
		bool left = false;            // he departed: on this frame, or on a later frame of no input, after a hover or a landing
		bool leftFirstPerson = false; // the metric script's leaveFirstPerson at that departure
		uint32_t leaveAction = 0;     // and its leaveAction
	};

	// What the game shows of a path, its inputs replayed from the frame the search began at. A
	// state is the one a frame begins with.
	struct CUpPath
	{
		int64_t press = -1;               // the path's last frame with C-up: the press that turns the C-up mode on
		int16_t flagsAtPress = 0;         // the camera's movement flags as the press's frame begins
		bool marioAsUnzoomed = false;     // Mario then as he is with no C-up on any frame before, bit for bit
		int16_t flagsAfter = 0;           // the flags as the press's frame ends
		float walkSpeed = 0;              // Mario's forward speed then: the press's walk

		int slowFrames = 0;               // the frames after the press that Mario began walking or slowing down at CUpNutSpeed or under, on the pyramid, with the C-up mode on
		int slowFell = 0;                 // those of them the game began with no floor within 100 under him
		int slowDiffer = 0;               // those of them where the metric script's cUpNutNext said otherwise

		int64_t last = -1;                // the last frame before the trick's fall, as the metric script has it (cUpNutNext); -1 for a path with none
		uint32_t lastAction = 0;          // Mario as that frame begins: his action,
		float lastSpeed = 0;              // his forward speed,
		bool lastOnPlatform = false;      // whether the pyramid is his platform,
		bool lastCUpMode = false;         // and whether the camera's C-up mode is on
		bool lastFallNext = false;        // the metric script has the fall as the next move from there
		CUpFall fall;                     // that frame as the path played it,
		CUpFall neutral;                  // under no input,
		CUpFall dive;                     // under B alone,
		std::vector<CUpFall> sticks;      // under each of eight full sticks,
		std::vector<CUpFall> scan;        // and, where the trace was asked to scan, under every stick the C-up move tries

		int64_t departure = -1;           // the departure frame, as the metric script has it; -1 for a path still on the platform
		uint32_t leaveAction = 0;         // the metric script's leaveAction and leaveSpeed: Mario as the update that left began
		float leaveSpeed = 0;
		bool leaveFirstPerson = false;    // and its leaveFirstPerson
		bool firstPersonAtLeave = false;  // the update that left: its input flags have first person,
		bool offFloorAtLeave = false;     // and no floor within 100 under Mario as it began
		float ySpeedAtLeave = 0;          // his vertical speed at that update's end
	};

	// Each path replayed frame by frame under the stage's metric script, from the frame given,
	// and again to the press's frame with no C-up before it. From the last frame before the
	// trick's fall, the next frame is also played under other inputs. With `scan` those are
	// also the sticks the C-up move tries, 2,209 of them: small sticks, which move a falling
	// Mario by a unit and a half at the most, so that some land him back on the top right at
	// its edge.
	class CUpTrace : public TopLevelScript<Sm64Resource, BitfsScEndingMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<CUpPath> paths; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		CUpTrace(const std::vector<M64Diff>& diffs, int64_t from, bool scan = false) : _diffs(diffs), _from(from), _scan(scan) {}

		bool validation() override { return true; }
		bool execution() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			const int16_t* flags = static_cast<const int16_t*>(ReadState("gCameraMovementFlags"));
			LongLoad(_from);
			for (const M64Diff& diff : _diffs)
			{
				CUpPath path;
				for (const auto& [frame, inputs] : diff.frames)
					if (inputs.buttons & Buttons::C_UP)
						path.press = int64_t(frame);
				if (path.press <= _from)
				{
					CustomStatus.paths.push_back(path);
					continue;
				}
				const int64_t end = int64_t(diff.frames.rbegin()->first);
				auto inputsAt = [&](const M64Diff& inputs, int64_t frame)
				{
					return inputs.frames.contains(uint64_t(frame)) ? inputs.frames.at(uint64_t(frame)) : GetInputs(frame);
				};

				MarioState unzoomedMario{};
				ExecuteAdhoc([&]()
					{
						for (int64_t frame = _from; frame < path.press; frame++)
						{
							Inputs inputs = inputsAt(diff, frame);
							inputs.buttons &= uint16_t(~Buttons::C_UP);
							AdvanceFrameWrite(inputs);
						}
						unzoomedMario = *marioState;
						return true;
					});

				ExecuteAdhoc([&]()
					{
						for (int64_t frame = _from; frame <= end; frame++)
						{
							if (frame == path.press)
							{
								path.flagsAtPress = *flags;
								path.marioAsUnzoomed = SameMario(*marioState, unzoomedMario);
							}

							// The state this frame begins with, as the metric script has it. The
							// script has no state of the first frame here: no frame was played to it.
							bool departedBefore = false, slow = false, nutNext = false;
							if (frame > _from)
							{
								const auto state = GetMetrics(frame);
								departedBefore = state.departed;
								nutNext = state.cUpNutNext;
								slow = frame > path.press && (marioState->action == ACT_WALKING || marioState->action == ACT_DECELERATING)
									&& std::fabs(marioState->forwardVel) <= BitfsScEndingMetrics::CUpNutSpeed && state.onPlatform
									&& (*flags & Scattershot_BitfsScEnding::CamMoveCUpMode) != 0;
								if (nutNext && path.last < 0 && frame > path.press)
								{
									path.last = frame;
									path.lastAction = marioState->action;
									path.lastSpeed = marioState->forwardVel;
									path.lastOnPlatform = state.onPlatform;
									path.lastCUpMode = (*flags & Scattershot_BitfsScEnding::CamMoveCUpMode) != 0;
									path.lastFallNext = state.fallNext;
									path.fall = PlayFall(inputsAt(diff, frame));
									path.neutral = PlayFall(Inputs(0, 0, 0));
									path.dive = PlayFall(Inputs(Buttons::B, 0, 0));
									for (const auto& [stickX, stickY] : FullSticks)
										path.sticks.push_back(PlayFall(Inputs(0, stickX, stickY)));
									// The C-up move's sticks: on each axis none, or 8 to its most
									// either way. The game reads a smaller value as none.
									const int most = Scattershot_BitfsScEnding::CUpStick;
									for (int stickX = -most; _scan && stickX <= most; stickX++)
										for (int stickY = -most; stickY <= most; stickY++)
											if ((stickX == 0 || std::abs(stickX) >= 8) && (stickY == 0 || std::abs(stickY) >= 8))
												path.scan.push_back(PlayFall(Inputs(0, int8_t(stickX), int8_t(stickY))));
								}
							}

							AdvanceFrameWrite(inputsAt(diff, frame));
							if (frame == path.press)
							{
								path.flagsAfter = *flags;
								path.walkSpeed = marioState->forwardVel;
							}

							// A frame Mario began slow enough for the trick: whether the game
							// found him off his floor, and whether the metric script had said so.
							const bool offFloor = (marioState->input & INPUT_OFF_FLOOR) != 0;
							if (slow)
							{
								path.slowFrames++;
								path.slowFell += offFloor ? 1 : 0;
								path.slowDiffer += nutNext != offFloor ? 1 : 0;
							}
							// The update that left the platform.
							if (!departedBefore && GetMetrics(frame + 1).departed)
							{
								path.firstPersonAtLeave = (marioState->input & INPUT_FIRST_PERSON) != 0;
								path.offFloorAtLeave = offFloor;
								path.ySpeedAtLeave = marioState->vel[1];
							}
						}
						const auto state = GetMetrics(GetCurrentFrame());
						path.departure = state.departed ? state.departureFrame : -1;
						path.leaveAction = state.leaveAction;
						path.leaveSpeed = state.leaveSpeed;
						path.leaveFirstPerson = state.leaveFirstPerson;
						return true;
					});
				CustomStatus.paths.push_back(path);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		// The frames of no input played after a hover: a fall has three hovers at the most.
		static constexpr int HoverFrames = 6;
		// Full sticks, eight ways.
		static constexpr std::array<std::pair<int8_t, int8_t>, 8> FullSticks = { {
			{ int8_t(0), int8_t(127) }, { int8_t(90), int8_t(90) }, { int8_t(127), int8_t(0) }, { int8_t(90), int8_t(-90) },
			{ int8_t(0), int8_t(-127) }, { int8_t(-90), int8_t(-90) }, { int8_t(-127), int8_t(0) }, { int8_t(-90), int8_t(90) } } };

		// One frame under the inputs given, from the state the script is at, and reverted. A
		// frame that ends with Mario landed back on the top is followed by one frame of no
		// input: on a NUT spot that frame drops him again. A frame that ends in a hover, or
		// such a drop, is played on under no input until he departs or is on the ground again.
		CUpFall PlayFall(const Inputs& inputs)
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			CUpFall fall;
			ExecuteAdhoc([&]()
				{
					AdvanceFrameWrite(inputs);
					auto state = GetMetrics(GetCurrentFrame());
					fall.firstPerson = (marioState->input & INPUT_FIRST_PERSON) != 0;
					fall.offFloor = (marioState->input & INPUT_OFF_FLOOR) != 0;
					fall.action = marioState->action;
					fall.speed = marioState->forwardVel;
					fall.ySpeed = marioState->vel[1];
					fall.trickFall = state.cUpNutFall;
					fall.departed = state.departed;
					fall.hover = !state.departed && state.onPlatform && (marioState->action & ACT_FLAG_AIR) != 0;
					fall.landed = !state.departed && state.onPlatform && (marioState->action & ACT_FLAG_AIR) == 0;
					if (fall.landed)
					{
						AdvanceFrameWrite(Inputs(0, 0, 0));
						state = GetMetrics(GetCurrentFrame());
						fall.dropped = (marioState->action & ACT_FLAG_AIR) != 0;
						fall.nextYSpeed = marioState->vel[1];
						fall.nextTrickFall = state.cUpNutFall;
					}
					for (int i = 0; (fall.hover || fall.dropped) && i < HoverFrames && !state.departed && (marioState->action & ACT_FLAG_AIR) != 0; i++)
					{
						AdvanceFrameWrite(Inputs(0, 0, 0));
						state = GetMetrics(GetCurrentFrame());
					}
					fall.left = state.departed;
					fall.leftFirstPerson = state.leaveFirstPerson;
					fall.leaveAction = state.leaveAction;
					return true;
				});
			return fall;
		}

		static bool SameMario(const MarioState& a, const MarioState& b)
		{
			return std::memcmp(a.pos, b.pos, sizeof(a.pos)) == 0 && std::memcmp(a.vel, b.vel, sizeof(a.vel)) == 0
				&& std::memcmp(&a.forwardVel, &b.forwardVel, sizeof(a.forwardVel)) == 0
				&& std::memcmp(a.faceAngle, b.faceAngle, sizeof(a.faceAngle)) == 0
				&& a.action == b.action && a.actionState == b.actionState && a.actionTimer == b.actionTimer;
		}

		const std::vector<M64Diff>& _diffs;
		int64_t _from;
		bool _scan;
	};
}

// The C-up NUT spot trick (the glossary; the maintainer, 2026-12-16), and the value that says
// a squish cancel left by it, leaveFirstPerson. In first person a walk is a slowdown of 1 a
// frame that no stick ends. A Mario who begins a frame of it at 1 of speed or under, off his
// floor, goes from the walk to the fall on that frame with no step of his on the ground: the
// slowdown stops him, and a stopped Mario who is off his floor falls. The fall's own step is
// that frame's, under that frame's inputs.
//
// Two movies of the trick, each a squish cancel an ending run found (CUpTricks): in one the
// fall departs on its first frame, in the other that frame is a hover. First each movie as it
// is. Then the stage's C-up move, played on the movie's idle frame, three ways: with the
// camera zoomed out, as the source movies have it; after a C-up on the final run, which
// zoomed the camera in; and after a C-up on the frame before the move's, which zoomed it in
// there and is still held. The stage chooses the moves after it. Every path is replayed on
// the game. The checks, in the order of a path:
// - The move stands some frames or none and then presses. Zoomed out, or with C-up held, it
//   rewrites the two frames before its own: C-up on the first, none on the second, their
//   other inputs kept. The zoom changes nothing about Mario. As the press's frame begins the
//   camera is zoomed in and not yet in the C-up mode, and on the next frame the mode is on.
// - The move ends on the last frame before the trick's fall: Mario walks or slows down at 1
//   of speed or under, on the pyramid, with the C-up mode on, and the metric script has the
//   fall as the next move from there.
// - The next frame is the fall's first whatever is written on it. Under the path's own
//   inputs, under none, under B and under eight full sticks, the game begins it with Mario
//   in first person and off his floor, and ends it with his vertical speed at -4: one step
//   of a fall, which a step off an edge does not have. That speed is the proof that the
//   trick worked (the maintainer, 2026-12-16), and the metric script's value goes by it.
//   It holds wherever the fall's step left him: in the air, in a hover, or landed back on
//   the top. Each movie's own fall is also played under every stick the C-up move tries,
//   2,209 of them. Some of those land him back on the top: 952 in the first movie and none
//   in the second, measured 2026-12-16. The case asks only that some do. Under no input his
//   forward speed is 0: the slowdown stopped him. Under B he dives.
// - After a landing back on the top, one more frame of no input. On a NUT spot it would
//   drop him again, his vertical speed 4 lower again, and the trick's fall would go on: a
//   NUT spot chained from the trick. No landing of these movies is on one. Each leaves him
//   standing, his vertical speed no lower, and the metric script's value is false from
//   there. So the chain itself is not played here. The case after this one plays it, on a
//   movie of its own: there the trick's frame is a hover, and the landing on a NUT spot is
//   the frame after it (ROADMAP 4.55).
// - A fall that departs on that frame left by the trick, from the walk or the slowdown. One
//   whose first frame is a hover, in the air with the pyramid still his platform, left by
//   the trick too, a frame or more later and from the air.
//
// Then first person without the trick, on the fourth example: a walk from a brake's stop,
// with C-up pressed by the test, carries Mario off the squish edge in first person at over 1
// of speed, or stops him on the platform. A step off the edge in first person is a walk off
// like any, and leaveFirstPerson is false for it: until 2026-12-16 it was true (ROADMAP
// 4.11). On every frame that Mario begins slow enough for the trick, the metric script's
// cUpNutNext says whether the game then finds him off his floor. One thread, deterministic.
TEST_CASE("sc-ending: the C-up move ends on the last frame before the C-up NUT spot trick's fall, and leaveFirstPerson is that trick, not first person alone")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	for (const CUpTrick& trick : CUpTricks)
		REQUIRE_MESSAGE(fs::exists(CUpTrickMovie(pipeline, trick)), "a movie of the C-up NUT spot trick is not beside the config's movie");
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);
	auto noCUp = [](Inputs inputs)
	{
		inputs.buttons &= uint16_t(~Buttons::C_UP);
		return inputs;
	};
	const float nutSpeed = BitfsScEndingMetrics::CUpNutSpeed;
	const int shots = 40;
	// The move's search ends at this many falls: a press of the hover's movie has several
	// times the falls of the other's, and a search of all of them takes minutes.
	const int moveFalls = 30;
	std::string summary;

	// One frame played from the last frame before the trick's fall: the trick worked on it,
	// whatever was written on it. The proof is Mario's vertical speed at the frame's end (the
	// maintainer, 2026-12-16), and it holds wherever the fall's step left him: in the air, in a
	// hover, or landed back on the top. After a landing the next frame is one of two kinds.
	// On a NUT spot it drops him again with no step of his own: his vertical speed falls by 4
	// again, the trick's fall goes on, and a departure from it left by the trick. Anywhere
	// else the fall is over: his vertical speed does not fall, whatever he does there.
	const float trickYSpeed = BitfsScEndingMetrics::CUpNutFallYSpeed;
	struct Counts
	{
		int air = 0, hovers = 0, landings = 0, chained = 0, chainedLeft = 0;
	};
	auto fell = [&](const CUpFall& fall, uint32_t lastAction, Counts& counts)
	{
		CHECK(fall.firstPerson);
		CHECK(fall.offFloor);
		CHECK(fall.ySpeed == trickYSpeed);
		CHECK(fall.trickFall);
		const bool air = (fall.action & ACT_FLAG_AIR) != 0;
		CHECK(air != fall.landed);
		counts.air += air ? 1 : 0;
		counts.hovers += fall.hover ? 1 : 0;
		counts.landings += fall.landed ? 1 : 0;
		if (fall.landed)
		{
			const bool chained = fall.dropped && fall.nextYSpeed == 2.0f * trickYSpeed;
			CHECK(fall.nextTrickFall == chained);
			if (!chained)
				CHECK(fall.nextYSpeed >= fall.ySpeed);
			if (fall.left)
				CHECK(fall.leftFirstPerson == chained);
			if (fall.left && chained)
				CHECK((fall.leaveAction == ACT_FREEFALL_LAND || (fall.leaveAction & ACT_FLAG_AIR) != 0));
			counts.chained += chained ? 1 : 0;
			counts.chainedLeft += chained && fall.left ? 1 : 0;
			return;
		}
		CHECK(fall.departed != fall.hover);
		if (!fall.left)
			return;
		CHECK(fall.leftFirstPerson);
		if (fall.departed)
			CHECK(fall.leaveAction == lastAction);
		else
			CHECK((fall.leaveAction & ACT_FLAG_AIR) != 0);
	};
	auto counted = [](const Counts& counts)
	{
		return std::to_string(counts.air) + " ended in the air, " + std::to_string(counts.hovers) + " of them in a hover, and "
			+ std::to_string(counts.landings) + " on the top, " + std::to_string(counts.chained) + " of those on a NUT spot that dropped him again";
	};

	// A path that left by the trick: the frame it fell from, the frame after it under every
	// input tried, and its own departure.
	int direct = 0, hoverFirst = 0;
	Counts others;
	auto leftByTheTrick = [&](const CUpPath& path)
	{
		REQUIRE(path.last > path.press);
		CHECK((path.lastAction == ACT_WALKING || path.lastAction == ACT_DECELERATING));
		CHECK(std::fabs(path.lastSpeed) <= nutSpeed);
		CHECK(path.lastOnPlatform);
		CHECK(path.lastCUpMode);
		CHECK(path.lastFallNext);
		CHECK(path.slowFrames > 0);
		CHECK(path.slowDiffer == 0);

		Counts own;
		fell(path.fall, path.lastAction, own);
		CHECK((path.fall.action & ACT_FLAG_AIR) != 0);
		fell(path.neutral, path.lastAction, own);
		CHECK(path.neutral.action == ACT_FREEFALL);
		CHECK(path.neutral.speed == 0.0f);
		CHECK(path.neutral.departed);
		fell(path.dive, path.lastAction, own);
		CHECK((path.dive.action == ACT_DIVE || path.dive.action == ACT_DIVE_SLIDE));
		for (const CUpFall& stick : path.sticks)
			fell(stick, path.lastAction, others);

		// The path's own fall departs, and the leave is the trick's.
		REQUIRE(path.departure >= 0);
		CHECK(path.leaveFirstPerson);
		if (path.fall.departed)
		{
			direct++;
			CHECK(path.departure == path.last + 1);
			CHECK(path.leaveAction == path.lastAction);
			CHECK(path.leaveSpeed == path.lastSpeed);
			CHECK(path.firstPersonAtLeave);
			CHECK(path.offFloorAtLeave);
			CHECK(path.ySpeedAtLeave == trickYSpeed);
		}
		else
		{
			hoverFirst++;
			CHECK(path.fall.hover);
			CHECK(path.departure > path.last + 1);
			CHECK((path.leaveAction & ACT_FLAG_AIR) != 0);
		}
	};

	// The trick's movies, and the C-up move on each. `landedBack` counts the played frames of
	// the two movies' own falls that ended with Mario landed back on the top: the case the
	// vertical speed tells and the frame's ending in the air would not.
	int landedBack = 0;
	for (const CUpTrick& trick : CUpTricks)
	{
		INFO("the movie: ", std::string(trick.movie));
		M64 m64(CUpTrickMovie(pipeline, trick));
		REQUIRE(m64.load());
		const BitfsScEndingArgs args = CUpTrickArgs(trick);
		const bool hovers = trick.departure > trick.last + 1;
		{
			INFO("the movie's own squish cancel");
			M64Diff recorded;
			for (int64_t frame = trick.crossing; frame < trick.squish; frame++)
				recorded.frames[uint64_t(frame)] = m64.frames.at(uint64_t(frame));
			const std::vector<M64Diff> diffs = { recorded };
			auto trace = TopLevelScriptBuilder<CUpTrace>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(diffs, trick.crossing, true);
			REQUIRE(trace.paths.size() == 1);
			const CUpPath& path = trace.paths[0];
			CHECK(path.press == trick.idle);
			CHECK(path.last == trick.last);
			leftByTheTrick(path);
			CHECK(path.departure == trick.departure);
			CHECK(path.fall.hover == hovers);
			// The fall's first frame under every stick the C-up move tries. Each is the trick,
			// by Mario's vertical speed, and some land him back on the top.
			Counts scanned;
			for (const CUpFall& stick : path.scan)
				fell(stick, path.lastAction, scanned);
			landedBack += scanned.landings;
			char line[240];
			std::snprintf(line, sizeof(line), "%s%s: a walk at %.3f after the press, the fall from %s at %.3f, %s", summary.empty() ? "" : "; ", trick.movie,
				double(path.walkSpeed), path.lastAction == ACT_WALKING ? "the walk" : "a slowdown", double(path.lastSpeed),
				hovers ? "its first frame a hover" : "a departure on its first frame");
			summary += line;
			summary += "; of that frame under the move's " + std::to_string(path.scan.size()) + " sticks, " + counted(scanned)
				+ ", " + std::to_string(scanned.chainedLeft) + " of which then departed";
		}

		struct Variant
		{
			const char* name;
			int64_t pressedBefore; // a C-up before the move, -1 for none
			bool rewrites;         // the move rewrites the two frames before its own
		};
		const Variant variants[] = {
			{ "zoomed out", -1, true },
			{ "zoomed in on the final run", trick.crossing + 5, false },
			{ "C-up held from the frame before", trick.idle - 1, true },
		};
		for (const Variant& variant : variants)
		{
			INFO("the variant: ", std::string(variant.name));
			auto solutions = RunEndingAs<CUpOnce>(resources[0], CUpTrickMovie(pipeline, trick), trick.crossing, args, trick.idle, shots, moveFalls, variant.pressedBefore);
			REQUIRE(!solutions.empty());
			std::vector<M64Diff> diffs;
			for (const auto& solution : solutions)
				diffs.push_back(solution.m64Diff);
			auto trace = TopLevelScriptBuilder<CUpTrace>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(diffs, trick.crossing);
			REQUIRE(trace.paths.size() == diffs.size());

			direct = hoverFirst = 0;
			others = Counts();
			int waited = 0;
			for (size_t i = 0; i < trace.paths.size(); i++)
			{
				const CUpPath& path = trace.paths[i];
				const M64Diff& diff = diffs[i];
				// The press: on the move's first frame, or after frames of no input.
				REQUIRE(path.press >= trick.idle);
				CHECK(path.press <= trick.idle + Scattershot_BitfsScEnding::CUpWaits);
				for (int64_t frame = trick.idle; frame < path.press; frame++)
					CHECK(diff.frames.at(uint64_t(frame)) == Inputs(0, 0, 0));
				waited += path.press > trick.idle ? 1 : 0;
				// The rewrite: C-up on the first of the two frames before the move's where the
				// camera is zoomed out or C-up is held, none on the second, their other inputs
				// the movie's. The path has no other C-up than the one that zoomed in and the
				// press.
				const Inputs zoom = diff.frames.at(uint64_t(trick.idle - 2));
				const Inputs release = diff.frames.at(uint64_t(trick.idle - 1));
				CHECK(((zoom.buttons & Buttons::C_UP) != 0) == variant.rewrites);
				CHECK((release.buttons & Buttons::C_UP) == 0);
				CHECK(noCUp(zoom) == noCUp(m64.frames.at(uint64_t(trick.idle - 2))));
				CHECK(noCUp(release) == noCUp(m64.frames.at(uint64_t(trick.idle - 1))));
				int cUps = 0;
				for (const auto& [frame, inputs] : diff.frames)
					cUps += (inputs.buttons & Buttons::C_UP) != 0 ? 1 : 0;
				CHECK(cUps == 2);
				// The zoom changes nothing about Mario: the press's frame begins with him as he is
				// without it, the camera zoomed in and not in the C-up mode. As it ends the C-up
				// mode is on.
				CHECK(path.marioAsUnzoomed);
				CHECK((path.flagsAtPress & Scattershot_BitfsScEnding::CamMoveZoomedOut) == 0);
				CHECK((path.flagsAtPress & Scattershot_BitfsScEnding::CamMoveCUpMode) == 0);
				CHECK((path.flagsAfter & Scattershot_BitfsScEnding::CamMoveCUpMode) != 0);
				// The move ends on the last frame before the trick's fall, and the fall is the
				// trick's.
				leftByTheTrick(path);
			}
			// Each movie's kind of fall is among the falls the search makes from its press.
			CHECK((hovers ? hoverFirst : direct) > 0);
			summary += std::string("; ") + variant.name + ": " + std::to_string(trace.paths.size()) + " falls of the trick's, "
				+ std::to_string(waited) + " after a frame stood or more, " + std::to_string(direct) + " departed on the fall's first frame and "
				+ std::to_string(hoverFirst) + " after a hover; of that frame under eight full sticks, " + counted(others);
		}
	}
	CHECK(landedBack > 0);

	// First person without the trick.
	{
		INFO("a walk from a brake's stop, in first person");
		M64 m64(SouthwestMovie(pipeline));
		REQUIRE(m64.load());
		const BitfsScEndingArgs args = SouthwestArgs();
		auto solutions = RunSouthwestAs<FirstPersonWalk>(resources[0], args, SouthwestSlideFrom, shots, 100000);
		REQUIRE(!solutions.empty());
		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
			diffs.push_back(solution.m64Diff);
		auto trace = TopLevelScriptBuilder<CUpTrace>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(diffs, SouthwestCrossing);
		REQUIRE(trace.paths.size() == diffs.size());

		int departures = 0, standing = 0, stepsOff = 0, tricks = 0, slowFrames = 0, slowFell = 0;
		float slowest = 0.0f;
		for (const CUpPath& path : trace.paths)
		{
			REQUIRE(path.press > SouthwestSlideFrom);
			CHECK((path.flagsAfter & Scattershot_BitfsScEnding::CamMoveCUpMode) != 0);
			CHECK(path.slowDiffer == 0);
			slowFrames += path.slowFrames;
			slowFell += path.slowFell;
			if (path.departure < 0)
			{
				standing++;
				continue;
			}
			// The leave is the trick's where the game shows the trick, and nowhere else: Mario
			// began the update that left walking or slowing down at CUpNutSpeed or under, in
			// first person, off his floor.
			departures++;
			const bool slow = (path.leaveAction == ACT_WALKING || path.leaveAction == ACT_DECELERATING) && std::fabs(path.leaveSpeed) <= nutSpeed;
			CHECK(path.leaveFirstPerson == (slow && path.firstPersonAtLeave && path.offFloorAtLeave));
			tricks += path.leaveFirstPerson ? 1 : 0;
			if (path.leaveFirstPerson)
				CHECK(path.ySpeedAtLeave == trickYSpeed);
			if (path.firstPersonAtLeave && !path.leaveFirstPerson)
			{
				// A step off the edge in first person: faster than the trick allows, and with
				// no step of a fall on that frame.
				CHECK(std::fabs(path.leaveSpeed) > nutSpeed);
				CHECK(path.ySpeedAtLeave == 0.0f);
				slowest = stepsOff == 0 ? std::fabs(path.leaveSpeed) : std::min(slowest, std::fabs(path.leaveSpeed));
				stepsOff++;
			}
		}
		CHECK(stepsOff > 0);
		char line[480];
		std::snprintf(line, sizeof(line), "; a walk in first person from a brake's stop: %d departures, %d of them steps off the edge in first person, "
			"the slowest at %.2f of speed, and %d by the trick; %d paths stopped on the platform; of %d frames begun slow enough for the trick, "
			"%d began off the floor", departures, stepsOff, double(slowest), tricks, standing, slowFrames, slowFell);
		summary += line;
	}
	const std::string line = "the move until it has " + std::to_string(moveFalls) + " falls each way, the walk in " + std::to_string(shots) + " shots: " + summary;
	MESSAGE(line);
}

namespace
{
	// A squish cancel by the C-up NUT spot trick with a landing on a NUT spot chained to it (the
	// glossary; ROADMAP 4.55 and 4.56), as a movie beside the config's movie: the track movie
	// to the stages' start, then the inputs of one squish cancel an ending run found with
	// moves.airNutSpot at 1 (2026-12-16), written by bitfs-turn --export-row. The setup and
	// the approach are those of the other movies of the trick (CUpTricks). The press's walk is
	// at 1.65, and a frame of the slowdown later Mario is at 0.65 on a NUT spot. The fall's
	// first frame is a hover. Its second lands him back on the top, on a NUT spot. Its third
	// drops him again, and that frame is the departure. He dives on the fourth and is
	// squished after the seventh.
	constexpr CUpTrick CUpChain = { "bitfs-cup-nut-spot-trick-chain-jp.m64", 3595, 3618, 3620, 3623, 3627 };
}

// A landing on a NUT spot chained to the C-up NUT spot trick (the glossary; ROADMAP 4.55 and
// 4.56). The trick starts Mario's fall while the pyramid is still his platform. A hover and a
// landing on a NUT spot keep it his platform for more frames of that fall, so his falling
// speed builds while the pyramid still tilts toward him (the maintainer, 2026-12-16). The
// fall's search makes such a fall where the landings are asked for (moves.airNutSpot). One
// movie of it, a squish cancel an ending run found (CUpChain). The checks:
// - The stage accepts the movie: with its own inputs for the stage's moves, a frame each,
//   every frame passes the stage's validation, and the probe finds the squish cancel. Its
//   leave is the trick's, from the fall's landing. That landing comes before the departure,
//   so the solution's count of landings, which begins at the departure, is 0.
// - The trick, read from the game: the fall begins from a slowdown at 1 of speed or under on
//   the top, in first person, with no floor within 100 under Mario, and its first frame
//   ends with his vertical speed at -4.
// - The fall's frames before the departure. Its first ends in a hover, its second landed on
//   the top, its third in the air past the edge: the departure. Each takes a fall's 4 off
//   his vertical speed, the landing's frame among them, and the metric script carries the
//   trick's fall through all three. On each of the three the tilt along the squish edge
//   gains a step, and on the frame after the departure it loses one.
// - The air model beside the game on every frame of the fall, from its first frame on the
//   top, under the movie's own inputs and under the 32 sticks the fall's search plays.
// - The fall searched from the last frame before the trick's fall has the movie's own fall
//   among its catches: through a landing, with the movie's sticks. The falls the metric
//   script holds for that frame are that search's.
// One thread, deterministic.
TEST_CASE("sc-ending: a landing on a NUT spot chained to the C-up NUT spot trick keeps the pyramid tilting toward Mario while he falls, and the leave is the trick's")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	const fs::path movie = CUpTrickMovie(pipeline, CUpChain);
	REQUIRE_MESSAGE(fs::exists(movie), "the movie of a NUT spot chained to the C-up NUT spot trick is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	BitfsScEndingArgs args = CUpTrickArgs(CUpChain);
	args.weightAirNutSpot = 1;
	const float fallStep = BitfsScEndingMetrics::CUpNutFallYSpeed; // a fall's step: -4

	// The stage's own rules on the movie's frames, and its probe.
	auto solutions = RunEndingAs<ReplayedEnding>(resources[0], movie, CUpChain.crossing, args, std::numeric_limits<int64_t>::max(), 5, 1);
	REQUIRE(solutions.size() == 1);
	const BitfsScEndingSolution& solution = solutions[0].data;
	CHECK(solution.approach == int(BitfsScEndingMetrics::Approach::DIVE_RECOVER));
	CHECK(solution.leaveFirstPerson == 1);
	CHECK(solution.leaveAction == ACT_FREEFALL_LAND);
	CHECK(solution.departureFrame == CUpChain.departure);
	CHECK(solution.squishFrame == CUpChain.squish);
	CHECK(solution.nutLandings == 0);
	CHECK(solution.strainBackFrames == 0);

	M64 m64(movie);
	REQUIRE(m64.load());
	M64Diff recorded;
	for (int64_t frame = CUpChain.crossing; frame < CUpChain.squish; frame++)
		recorded.frames[uint64_t(frame)] = m64.frames.at(uint64_t(frame));
	const std::vector<M64Diff> diffs = { recorded };

	// The trick: the last frame before its fall, and the fall's first frame as the game ends it.
	auto pressed = TopLevelScriptBuilder<CUpTrace>::Build(m64).ImportResource(&resources[0]).ConfigureMetricScript(args).Run(diffs, CUpChain.crossing);
	REQUIRE(pressed.paths.size() == 1);
	const CUpPath& path = pressed.paths[0];
	CHECK(path.press == CUpChain.idle);
	REQUIRE(path.last == CUpChain.last);
	CHECK((path.lastAction == ACT_WALKING || path.lastAction == ACT_DECELERATING));
	CHECK(std::fabs(path.lastSpeed) <= BitfsScEndingMetrics::CUpNutSpeed);
	CHECK(path.lastOnPlatform);
	CHECK(path.lastCUpMode);
	CHECK(path.lastFallNext);
	CHECK(path.slowFrames > 0);
	CHECK(path.slowDiffer == 0);
	CHECK(path.fall.firstPerson);
	CHECK(path.fall.offFloor);
	CHECK(path.fall.ySpeed == fallStep);
	CHECK(path.fall.trickFall);
	CHECK(path.fall.hover);
	// The departure: from the fall's landing, by the drop from the NUT spot, with the speed of
	// three frames of a fall. The leave is the trick's.
	CHECK(path.departure == CUpChain.departure);
	CHECK(path.leaveAction == ACT_FREEFALL_LAND);
	CHECK(path.leaveFirstPerson);
	CHECK(path.offFloorAtLeave);
	CHECK(path.ySpeedAtLeave == 3.0f * fallStep);

	// The movie's fall replayed and read from the game, frame by frame.
	auto trace = TopLevelScriptBuilder<HoverTrace>::Build(m64)
		.ImportResource(&resources[0])
		.ConfigureMetricScript(args)
		.Run(CUpChain.crossing, diffs, args);
	REQUIRE(trace.falls.size() == 1);
	const HoverFlown& flown = trace.falls[0];
	REQUIRE(flown.trickLast == CUpChain.last);
	REQUIRE(flown.trickFrames.size() == 5);
	const HoverFlown::TrickFrame& onTop = flown.trickFrames[0];   // the last frame before the fall
	const HoverFlown::TrickFrame& hover = flown.trickFrames[1];   // after the fall's first frame
	const HoverFlown::TrickFrame& landed = flown.trickFrames[2];  // after its second
	const HoverFlown::TrickFrame& dropped = flown.trickFrames[3]; // after its third: the departure
	const HoverFlown::TrickFrame& later = flown.trickFrames[4];   // a frame on
	CHECK(onTop.onPlatform);
	CHECK(std::fabs(onTop.speed) <= BitfsScEndingMetrics::CUpNutSpeed);
	CHECK(hover.action == ACT_FREEFALL);
	CHECK(hover.onPlatform);
	CHECK(hover.ySpeed == fallStep);
	CHECK(hover.trickFall);
	CHECK(landed.action == ACT_FREEFALL_LAND);
	CHECK(landed.onPlatform);
	CHECK(landed.ySpeed == 2.0f * fallStep);
	CHECK(landed.trickFall);
	CHECK((dropped.action & ACT_FLAG_AIR) != 0);
	CHECK(!dropped.onPlatform);
	CHECK(dropped.ySpeed == 3.0f * fallStep);
	CHECK(dropped.trickFall);
	CHECK(!later.trickFall);
	// The tilt along the squish edge: a step gained on each frame of the fall that began
	// with the pyramid his platform, and a step lost on the first that did not.
	CHECK(hover.along - onTop.along > 0.005f);
	CHECK(landed.along - hover.along > 0.005f);
	CHECK(dropped.along - landed.along > 0.005f);
	CHECK(later.along - dropped.along < -0.005f);
	// After the departure the fall has no hover and no landing.
	CHECK(flown.hovers == 0);
	CHECK(flown.landings == 0);
	CHECK(flown.nutLandings == 0);
	CHECK(flown.airFrames == int(CUpChain.squish - CUpChain.departure));

	// The air model on the fall's frames, from its first frame on the top.
	CHECK(flown.modelFrames == int(CUpChain.squish - CUpChain.last));
	CHECK(flown.afterTrick == 1);
	CHECK(flown.afterHover == 1);
	CHECK(flown.afterLanding == 1);
	CHECK(flown.modelDiffer == 0);
	CHECK(flown.stickFrames > 0);
	CHECK(flown.stickAfterTrick > 0);
	CHECK(flown.stickAfterLanding > 0);
	CHECK(flown.stickDiffer == 0);

	// The fall searched from the last frame before the trick's fall has catches through a
	// landing, the movie's own among them. The falls the metric script holds there are the
	// search's.
	CHECK(flown.fallNextFrames > 0);
	CHECK(flown.fallNextCaught > 0);
	CHECK(flown.fallNextDiffer == 0);
	CHECK(flown.searchLanded > 0);
	CHECK(flown.searchOwn);

	char line[1200];
	std::snprintf(line, sizeof(line), "the press's walk at %.3f, the fall from %s at %.3f on frame %lld; its first frame a hover at %.0f of vertical speed, its second landed on a NUT spot at %.0f, "
		"its third the departure at %.0f; the tilt along the edge %+.3f, %+.3f and %+.3f on those three frames and %+.3f on the frame after; the dive on the fall's frame %d; "
		"the air model played %d of the fall's %d frames, 1 of them the trick's first frame and %d the drop, and differed from the game on %d; "
		"under the search's other sticks it played %d frames more, %d of them the trick's first frame, %d the drop and %d ending landed on the top, and differed on %d; "
		"the fall searched from the last frame before the trick's fall has %d catches, %d of them through a landing, the movie's own fall %s",
		double(path.walkSpeed), path.lastAction == ACT_WALKING ? "the walk" : "a slowdown", double(path.lastSpeed), static_cast<long long>(path.last),
		double(hover.ySpeed), double(landed.ySpeed), double(dropped.ySpeed),
		double(hover.along - onTop.along), double(landed.along - hover.along), double(dropped.along - landed.along), double(later.along - dropped.along), flown.diveFrame,
		flown.modelFrames, int(CUpChain.squish - CUpChain.last), flown.afterLanding, flown.modelDiffer,
		flown.stickFrames, flown.stickAfterTrick, flown.stickAfterLanding, flown.stickLanded, flown.stickDiffer,
		flown.searchCatches, flown.searchLanded, flown.searchOwn ? "among them" : "not among them");
	MESSAGE(line);
}

namespace
{
	// The fourth example's oscillations: its rest, and its fifth and sixth crossings as the dr
	// stage's metric script counts them, 30 frames apart. At the sixth Mario runs at 31.06.
	constexpr int64_t SouthwestRest = 4183;
	constexpr int64_t SouthwestFifthCrossing = 4326;
	constexpr int64_t SouthwestSixthCrossing = 4356;
	constexpr int SouthwestRunOutFrames = 10; // the example's run out from its fifth crossing

	// What the stage's metric script needs to count the example's crossings from its rest: the
	// leg's end at the turnaround's 16 of speed, a regime from the example's own tilt.
	NormalSpecsDto SouthwestOscillationSpecs()
	{
		NormalSpecsDto specs;
		specs.startXzSum = 0.70f;
		specs.minXzSum = 0.70f;
		specs.maxExitXzSum = 0.72f;
		specs.speedRule = SpeedRule::OFF;
		specs.minAxis = 0.05f;
		specs.restXzSum = 0.677f;
		specs.minMajor = 0.3f;
		return specs;
	}

	// The dr stage's search from the example's fifth crossing with the first half of the
	// oscillation in the example's order instead of drawn: the run out up the axis for the
	// example's ten frames, the turnaround ended facing down the slope, and two frames that
	// keep the facing. The rest of the way back is drawn as the stage draws it. The order
	// is read off the game's state, never counted, since the search replays a block's moves
	// from its seed (hard rule 3). Of the stage's rules only the death rule is kept: the
	// example's normal is off the 0.01 grid the rules conserve, so they would refuse every
	// frame.
	class ExampleOrderOscillation : public Scattershot_BitfsDr
	{
	public:
		ExampleOrderOscillation(Alias_Scattershot_BitfsDr& scattershot, NormalSpecsDto specs, BitfsDrMoveWeights moves)
			: Scattershot_BitfsDr(scattershot, 6, specs, 3, 84, true, 0.0f, moves) {}

		void SelectMovementOptions() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			const bool runOut = state.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL || state.phase == BitfsDrMetrics::Phase::TURN_UPHILL;
			if (runOut && int64_t(GetCurrentFrame()) - SouthwestFifthCrossing < SouthwestRunOutFrames)
				AddMovementOption(CustomMoves::RUN_UP_AXIS);
			else if (runOut)
				AddMovementOption(CustomMoves::TURN_AROUND); // the frames Mario slows on; the frame he stops on is the next move's
			else if (state.marioAction == ACT_TURNING_AROUND)
				AddMovementOption(CustomMoves::FACE_DOWN_SLOPE);
			else if (GetMetrics(GetCurrentFrame() - 1).marioAction == ACT_TURNING_AROUND || GetMetrics(GetCurrentFrame() - 2).marioAction == ACT_TURNING_AROUND)
				AddMovementOption(CustomMoves::KEEP_FACING); // the two frames after the stop
			else
				Scattershot_BitfsDr::SelectMovementOptions(); // the rest of the way back, drawn
		}

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		// The first crossing after the start ends the pellet.
		bool IsSolution() override
		{
			return GetMetrics(GetCurrentFrame()).currentCrossing > GetMetrics(uint64_t(SouthwestFifthCrossing)).currentCrossing;
		}
	};

	struct ExampleOrderCrossings
	{
		size_t found = 0;  // the crossings the search made
		int64_t frame = 0; // the fastest of them: its frame, Mario's speed and the tilt
		float speed = 0;
		float tilt = 0;
	};

	ExampleOrderCrossings RunExampleOrderOscillation(LibSm64& resource, int maxShots)
	{
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		pipeline.threads = 1;
		pipeline.outputDirectory = TestOutputDirectory();
		StageConfig stage = StageOfType(pipeline, "dr-oscillations");
		stage.m64 = SouthwestMovie(pipeline);
		stage.startFrame = SouthwestFifthCrossing;
		stage.visualize.reset();
		stage.scattershot["deterministic"] = true;
		stage.scattershot["csvSamplePeriod"] = -1;
		stage.scattershot["seed"] = 6;
		stage.scattershot["pelletsPerShot"] = 200;
		stage.scattershot["pelletMaxScripts"] = 40; // a pellet from the start plays the whole oscillation, a move a frame but for the turnaround
		stage.scattershot["pelletMaxFrameDistance"] = 50;
		stage.scattershot["maxConsecutiveFailedPellets"] = 10;
		stage.scattershot["maxShots"] = maxShots;
		stage.scattershot["maxSolutions"] = 100000;
		Configuration config = pipeline.ScattershotConfiguration(stage);

		const NormalSpecsDto specs = SouthwestOscillationSpecs();

		BitfsDrMoveWeights moves;
		moves.keepFacing = 0.4; // the drawn frames of the way back may keep the facing too

		auto solutions = Scattershot_BitfsDr::ConfigureScattershot(config)
			.ImportResourcePerThread([&](int) -> Sm64Resource* { return &resource; })
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, -0.357264161f, -0.207810417f, 84)
			.Run<ExampleOrderOscillation>(specs, moves);

		ExampleOrderCrossings crossings;
		for (const auto& solution : solutions)
		{
			if (solution.m64Diff.frames.empty())
				continue;
			crossings.found++;
			if (solution.data.fSpd <= crossings.speed)
				continue;
			crossings.frame = int64_t(solution.m64Diff.frames.rbegin()->first) + 1; // the frame after the last input written
			crossings.speed = solution.data.fSpd;
			crossings.tilt = solution.data.xzSum;
		}
		return crossings;
	}
}

// The example movies' three choices as the dr stage's moves (ROADMAP 4.12, 2026-11-21): the
// run out up the axis, the turnaround ended facing down the slope and the frames that keep
// the facing. With those in the example's order from its fifth crossing and the rest of the
// way back drawn, the search's fastest crossing comes where the example's does, within a
// frame, and within two of its speed (the moves the stage had before reached 27.3 from
// there in 2,000 shots; ROADMAP 4.12).
TEST_CASE("dr-oscillations: the run up the axis, the turnaround facing down the slope and the kept facing make the southwest example's oscillation")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 100;
	const ExampleOrderCrossings crossings = RunExampleOrderOscillation(resources[0], shots);
	REQUIRE(crossings.found > 0);
	CHECK(std::llabs((long long)(crossings.frame - SouthwestSixthCrossing)) <= 1);
	CHECK(crossings.speed >= 29.0f);

	char line[240];
	std::snprintf(line, sizeof(line), "the example crosses on frame %lld at 31.06; with the three moves in its order, %zu crossings in %d shots, the fastest on frame %lld at %.2f (tilt %.3f)",
		(long long)SouthwestSixthCrossing, crossings.found, shots, (long long)crossings.frame, double(crossings.speed), double(crossings.tilt));
	MESSAGE(line);
}

namespace
{
	constexpr int64_t SouthwestSeventhCrossing = 4389; // 33 frames after its sixth

	constexpr float SouthwestTargetNx = -0.357264161f, SouthwestTargetNz = -0.207810417f; // the normal the metric script measures the example's error against

	// The dr stage's search for one oscillation from the example's seventh crossing, with the
	// stage's own draw. Of the stage's rules the death rule is kept, since the example's
	// normal is off the 0.01 grid the others conserve. Two more are kept when asked for, each
	// as the stage's validation states it. With `turnaroundRule`, a state in a turnaround
	// that has not been uphill throughout is refused. With `windowRule`, a state is refused
	// when a frame of its oscillation broke the window rule.
	class OneOscillation : public Scattershot_BitfsDr
	{
	public:
		OneOscillation(Alias_Scattershot_BitfsDr& scattershot, NormalSpecsDto specs, BitfsDrMoveWeights moves, bool turnaroundRule, bool windowRule)
			: Scattershot_BitfsDr(scattershot, 8, specs, 3, 84, true, 0.0f, moves), _turnaroundRule(turnaroundRule), _windowRule(windowRule) {}

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			if (MarioDeath::IsDying(*marioState))
				return false;
			if (_windowRule && GetMetrics(GetCurrentFrame()).windowRuleBroken)
				return false;
			return !_turnaroundRule || marioState->action != ACT_TURNING_AROUND || GetMetrics(GetCurrentFrame()).turnaroundUphill;
		}

		// The first crossing after the start ends the pellet.
		bool IsSolution() override
		{
			return GetMetrics(GetCurrentFrame()).currentCrossing > GetMetrics(uint64_t(SouthwestSeventhCrossing)).currentCrossing;
		}

	private:
		bool _turnaroundRule;
		bool _windowRule;
	};

	// The search's settings: one thread, deterministic, from the example's seventh crossing.
	Configuration OneOscillationConfiguration(int maxShots)
	{
		PipelineConfig pipeline = PipelineConfig::Load(g_config);
		pipeline.threads = 1;
		pipeline.outputDirectory = TestOutputDirectory();
		StageConfig stage = StageOfType(pipeline, "dr-oscillations");
		stage.m64 = SouthwestMovie(pipeline);
		stage.startFrame = SouthwestSeventhCrossing;
		stage.visualize.reset();
		stage.scattershot["deterministic"] = true;
		stage.scattershot["csvSamplePeriod"] = -1;
		stage.scattershot["seed"] = 6;
		stage.scattershot["pelletsPerShot"] = 200;
		stage.scattershot["pelletMaxScripts"] = 20;
		stage.scattershot["pelletMaxFrameDistance"] = 50;
		stage.scattershot["maxConsecutiveFailedPellets"] = 10;
		stage.scattershot["maxShots"] = maxShots;
		stage.scattershot["maxSolutions"] = 100000;
		return pipeline.ScattershotConfiguration(stage);
	}

	// The search: the path of every crossing it made, as the inputs from the seventh crossing.
	std::vector<M64Diff> SearchOneOscillation(LibSm64& resource, const Configuration& config, const NormalSpecsDto& specs, bool turnaroundRule, bool windowRule)
	{
		// The weights the oscillation stage had before the example movies' moves (ROADMAP
		// 4.12), whose runs keep Mario's facing at the edge of the downhill half: the
		// turnarounds that come to face downhill are mostly theirs.
		BitfsDrMoveWeights moves;
		moves.leadRun = 18;
		moves.probeRun = 4;
		moves.turnUphill = 1;
		moves.turnAround = 1;

		auto solutions = Scattershot_BitfsDr::ConfigureScattershot(config)
			.ImportResourcePerThread([&](int) -> Sm64Resource* { return &resource; })
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84)
			.Run<OneOscillation>(specs, moves, turnaroundRule, windowRule);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}
		return diffs;
	}

	// What the turnaround in a crossing's path took, read from the game.
	struct TurnaroundTaken
	{
		int frames = 0;            // the frames Mario slowed on
		int downhillFrames = 0;    // of them, those that took under the turnaround's own 4 of speed: the slope gave some back
		bool metricAgrees = true;  // on each of them the metric's ranUphill says what the speed says
		bool metricUphill = false; // the metric's turnaroundUphill on the last of them
	};

	// Each crossing's path replayed (Apply) under the stage's metric script: for every frame
	// Mario slowed on, the speed the frame took and what the metric says of it.
	class TurnaroundTrace : public TopLevelScript<Sm64Resource, BitfsDrMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<TurnaroundTaken> turnarounds; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		TurnaroundTrace(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				TurnaroundTaken taken;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const float speedBefore = GetMetrics(frame - 1).fSpd;
							const auto& state = GetMetrics(frame);
							if (state.marioAction != ACT_TURNING_AROUND)
								continue;
							const bool tookMore = speedBefore - state.fSpd > 4.0f;
							taken.frames++;
							taken.downhillFrames += tookMore ? 0 : 1;
							taken.metricAgrees = taken.metricAgrees && state.ranUphill == tookMore;
							taken.metricUphill = state.turnaroundUphill;
						}
						return true;
					});
				CustomStatus.turnarounds.push_back(taken);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};

	// The search, then the turnaround of every crossing it made.
	std::vector<TurnaroundTaken> RunOneOscillation(LibSm64& resource, int maxShots, bool turnaroundRule)
	{
		const Configuration config = OneOscillationConfiguration(maxShots);
		const NormalSpecsDto specs = SouthwestOscillationSpecs();
		const std::vector<M64Diff> diffs = SearchOneOscillation(resource, config, specs, turnaroundRule, false);

		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<TurnaroundTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84)
			.Run(SouthwestSeventhCrossing, diffs);
		return trace.turnarounds;
	}

	// What the tilt did on a crossing's path, read from the game.
	struct TiltTaken
	{
		int frames = 0;            // the frames of the oscillation, from the crossing it started at to its own
		int brokenFrames = 0;      // of them, those the window rule refuses, each against the frame before it
		bool metricBroken = false; // the metric's windowRuleBroken on the path's last frame, its crossing
		float startTilt = 0;       // the tilt at the crossing the oscillation started at
		float lowestTilt = 0;      // the lowest tilt on the path
	};

	// Each crossing's path replayed (Apply) under the stage's metric script: every frame's
	// tilt against the frame before it and the window floor, and what the metric carried to
	// the path's end.
	class TiltTrace : public TopLevelScript<Sm64Resource, BitfsDrMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<TiltTaken> paths; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		TiltTrace(int64_t startFrame, const std::vector<M64Diff>& diffs, float windowFloor) : _startFrame(startFrame), _diffs(diffs), _windowFloor(windowFloor) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				TiltTaken taken;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						taken.startTilt = GetMetrics(_startFrame).xzSum;
						taken.lowestTilt = taken.startTilt;
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const float before = GetMetrics(frame - 1).xzSum;
							const float tilt = GetMetrics(frame).xzSum;
							taken.frames++;
							taken.brokenFrames += BitfsDrMetrics::TiltStepAllowed(before, tilt, _windowFloor) ? 0 : 1;
							taken.lowestTilt = std::min(taken.lowestTilt, tilt);
						}
						taken.metricBroken = GetMetrics(end).windowRuleBroken;
						return true;
					});
				CustomStatus.paths.push_back(taken);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
		float _windowFloor;
	};

	// The search with the window floor at a tilt, then the tilt on every crossing's path.
	std::vector<TiltTaken> RunOneOscillationTilt(LibSm64& resource, int maxShots, float windowFloor, bool windowRule)
	{
		const Configuration config = OneOscillationConfiguration(maxShots);
		NormalSpecsDto specs = SouthwestOscillationSpecs();
		specs.startXzSum = windowFloor;
		specs.minXzSum = windowFloor;
		const std::vector<M64Diff> diffs = SearchOneOscillation(resource, config, specs, false, windowRule);

		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<TiltTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84)
			.Run(SouthwestSeventhCrossing, diffs, windowFloor);
		return trace.paths;
	}
}

// ROADMAP 4.26: a turnaround of the oscillations after the first is uphill throughout, so
// that it takes speed as fast as the game allows: 4.9 a frame while the slope takes speed,
// 3.1 while it gives some back. Mario's facing is fixed while he slows and the pyramid keeps
// tilting under him, so a turnaround that begins uphill can come to face downhill; the
// stage's metric script carries that from frame to frame (turnaroundUphill) and the stage's
// validation refuses a state it is false on. The stage's search from the southwest example's
// seventh crossing, where 7 of its 20 turnarounds had such frames before the rule saw them,
// run without the rule and with it: without, some crossings come from a turnaround with a
// frame that took under 4 of speed, and the metric marks every one of them; with it, none
// does. On every frame Mario slows on, the metric's reading of the slope is what the speed
// shows. One thread, deterministic.
TEST_CASE("dr-oscillations: a turnaround is uphill on every frame Mario slows on")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 100;
	const std::vector<TurnaroundTaken> free = RunOneOscillation(resources[0], shots, false);
	const std::vector<TurnaroundTaken> ruled = RunOneOscillation(resources[0], shots, true);
	REQUIRE(!free.empty());
	REQUIRE(!ruled.empty());

	size_t freeDownhill = 0, ruledDownhill = 0;
	for (const TurnaroundTaken& taken : free)
	{
		CHECK(taken.metricAgrees);
		if (taken.downhillFrames > 0)
		{
			freeDownhill++;
			CHECK(!taken.metricUphill);
		}
	}
	for (const TurnaroundTaken& taken : ruled)
	{
		CHECK(taken.metricAgrees);
		CHECK(taken.metricUphill);
		ruledDownhill += taken.downhillFrames > 0 ? 1 : 0;
	}
	CHECK(freeDownhill > 0);
	CHECK(ruledDownhill == 0);

	char line[240];
	std::snprintf(line, sizeof(line), "without the rule %zu of %zu crossings in %d shots came from a turnaround with a downhill frame; with it %zu of %zu",
		freeDownhill, free.size(), shots, ruledDownhill, ruled.size());
	MESSAGE(line);
}

// The window rule (the maintainer, 2026-12-01; ROADMAP 4.35), the final oscillation stage's
// rule for the tilt: on every frame of an oscillation
// a tilt below the window floor may not go down, and a tilt at or above it may not go below
// it. A state is checked only where a move ends and a move can play several frames, so the
// stage's metric script judges each frame and carries the answer (windowRuleBroken), and the
// stage's validation refuses a state it is true on. The stage's search for one oscillation
// from the southwest example's seventh crossing, run without the rule and with it, with the
// window floor under that crossing's tilt and then over it. Every crossing's path is then
// replayed and each of its frames judged by the rule itself. Without the rule some paths
// have a frame that breaks it, and the metric marks exactly those. With it, no path does.
// One thread, deterministic.
TEST_CASE("dr-oscillations: the window rule holds on every frame of an oscillation")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 100;
	for (const float windowFloor : { 0.70f, 0.80f })
	{
		const std::vector<TiltTaken> free = RunOneOscillationTilt(resources[0], shots, windowFloor, false);
		const std::vector<TiltTaken> ruled = RunOneOscillationTilt(resources[0], shots, windowFloor, true);
		REQUIRE(!free.empty());
		REQUIRE(!ruled.empty());

		size_t freeBroken = 0;
		float freeLowest = free[0].lowestTilt, ruledLowest = ruled[0].lowestTilt;
		for (const TiltTaken& taken : free)
		{
			CHECK(taken.metricBroken == (taken.brokenFrames > 0));
			freeBroken += taken.brokenFrames > 0 ? 1 : 0;
			freeLowest = std::min(freeLowest, taken.lowestTilt);
		}
		for (const TiltTaken& taken : ruled)
		{
			CHECK(taken.brokenFrames == 0);
			CHECK(!taken.metricBroken);
			ruledLowest = std::min(ruledLowest, taken.lowestTilt);
		}
		CHECK(freeBroken > 0);

		char line[300];
		std::snprintf(line, sizeof(line), "window floor %.2f, the oscillation starting at a tilt of %.3f: without the rule %zu of %zu crossings in %d shots had a frame that breaks it, the lowest tilt %.3f; with it 0 of %zu, the lowest tilt %.3f",
			double(windowFloor), double(free[0].startTilt), freeBroken, free.size(), shots, double(freeLowest), ruled.size(), double(ruledLowest));
		MESSAGE(line);
	}
}

namespace
{
	// What one frame of a stick held back and one frame of a stick that is not did, read
	// from the game: a turnaround broken off into a walk after its first frame.
	struct BrokenOffTurnaround
	{
		bool found = false;      // the run came to the state the stage draws the loop from
		uint32_t brakeAction = 0;
		uint32_t walkAction = 0;
		float speedBefore = 0;   // Mario's speed before the two frames
		float brakeSpeed = 0;    // after the frame with the stick held back
		float walkSpeed = 0;     // after the frame with the stick a quarter of that from the facing
		int turned = 0;          // how far the second frame turned his facing, in the game's angle units
		BitfsDrMetrics::Phase phase = BitfsDrMetrics::Phase::INITIAL; // the metric's phase after the second frame
	};

	// From the example's seventh crossing Mario runs on with his facing kept, until the stage's
	// metric script has him in the uphill-turn phase after a frame that ran uphill, at over 16
	// of speed: the state the stage draws the running loop from. Then one frame with the stick
	// straight back and one with it 45 degrees from the facing.
	class BrokenOffTurnaroundTrace : public TopLevelScript<Sm64Resource, BitfsDrMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			BrokenOffTurnaround taken;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		BrokenOffTurnaroundTrace(int64_t startFrame) : _startFrame(startFrame) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			Camera* camera = *(Camera**)(ReadState("gCamera"));
			auto stickAt = [&](int16_t yaw)
			{
				auto stick = Inputs::GetClosestInputByYawHau(yaw, 32, camera->yaw);
				return Inputs(0, stick.first, stick.second);
			};

			BrokenOffTurnaround& taken = CustomStatus.taken;
			for (int i = 0; i < 20 && !taken.found; i++)
			{
				const auto state = GetMetrics(GetCurrentFrame());
				taken.found = state.phase == BitfsDrMetrics::Phase::TURN_UPHILL && state.ranUphill
					&& marioState->action == ACT_WALKING && marioState->forwardVel > 16.0f;
				if (!taken.found)
					AdvanceFrameWrite(stickAt(marioState->faceAngle[1]));
			}
			if (!taken.found)
				return true;

			const int16_t facing = marioState->faceAngle[1];
			taken.speedBefore = marioState->forwardVel;
			AdvanceFrameWrite(stickAt(int16_t(facing + 0x8000)));
			taken.brakeAction = marioState->action;
			taken.brakeSpeed = marioState->forwardVel;
			AdvanceFrameWrite(stickAt(int16_t(facing + 0x2000)));
			taken.walkAction = marioState->action;
			taken.walkSpeed = marioState->forwardVel;
			taken.turned = int(int16_t(marioState->faceAngle[1] - facing));
			taken.phase = GetMetrics(GetCurrentFrame()).phase;
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
	};

	// The two frames, with the metric script told that the stage draws the loop or not.
	BrokenOffTurnaround RunBrokenOffTurnaround(LibSm64& resource, bool drawsLoop)
	{
		const Configuration config = OneOscillationConfiguration(1);
		const NormalSpecsDto specs = SouthwestOscillationSpecs();
		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<BrokenOffTurnaroundTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84, drawsLoop)
			.Run(SouthwestSeventhCrossing);
		return trace.taken;
	}

	// The search for the running loop's own frames: from the example's seventh crossing the
	// run out goes up the axis, and from a frame that ran uphill the loop is drawn beside it,
	// as the stage draws it. A walking Mario in the way back's phase ends the pellet: in this
	// search only a finished loop gets there. Of the stage's rules the death rule is kept, as
	// in the cases above.
	class LoopFromRunOut : public Scattershot_BitfsDr
	{
	public:
		LoopFromRunOut(Alias_Scattershot_BitfsDr& scattershot, NormalSpecsDto specs)
			: Scattershot_BitfsDr(scattershot, 8, specs, 3, 84, true, 0.0f, BitfsDrMoveWeights()) {}

		void SelectMovementOptions() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			const auto state = GetMetrics(GetCurrentFrame());
			const bool canLoop = state.phase == BitfsDrMetrics::Phase::TURN_UPHILL && state.marioAction == ACT_WALKING
				&& state.ranUphill && marioState->forwardVel > 16.0f;
			AddRandomMovementOption(
				{
					{CustomMoves::RUN_UP_AXIS, 2},
					{CustomMoves::RUNNING_LOOP, canLoop ? 1 : 0}
				});
		}

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING && state.marioAction == ACT_WALKING;
		}
	};

	// What a finished loop's frames did, read from the game.
	struct LoopTaken
	{
		int brakeFrames = 0;      // the frames Mario slowed on, the turnaround's
		int climbFrames = 0;      // the frames after them up the slope, before the loop
		int loopFrames = 0;       // the loop's frames, the last of the path: each a turn of 2048, all the same way
		bool brakeTook = true;    // each brake frame took 4 to 6 of speed, a turnaround's uphill
		bool walked = true;       // on every frame after the brake Mario walks
		bool wayBack = true;      // and the metric's phase is the way back's
		bool turnedAtMost = true; // no frame after the brake turned his facing by more than 2048
		float speedIn = 0;        // his speed after the brake
		float speedOut = 0;       // and at the loop's end
	};

	// Each finished loop's path replayed (Apply) under the stage's metric script.
	class LoopTrace : public TopLevelScript<Sm64Resource, BitfsDrMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<LoopTaken> loops; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		LoopTrace(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			for (const M64Diff& diff : _diffs)
			{
				LoopTaken taken;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						taken.speedOut = marioState->forwardVel;
						int64_t lastBrake = -1;
						for (int64_t frame = _startFrame + 1; frame <= end; frame++)
						{
							const auto& state = GetMetrics(frame);
							if (state.marioAction == ACT_TURNING_AROUND)
							{
								const float took = GetMetrics(frame - 1).fSpd - state.fSpd;
								taken.brakeFrames++;
								taken.brakeTook = taken.brakeTook && took > 4.0f && took < 6.0f;
								lastBrake = frame;
							}
							else if (lastBrake >= 0)
							{
								taken.walked = taken.walked && state.marioAction == ACT_WALKING;
								taken.wayBack = taken.wayBack && state.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING;
							}
						}
						if (lastBrake < 0)
							return true;
						taken.speedIn = GetMetrics(lastBrake).fSpd;

						// Mario's facing on the brake's last frame and on every frame after it.
						// The loop's frames are the last of the path: each turns 2048, all the
						// same way. The frames between the brake and them are the climb's, which
						// turn him the other way, toward uphill.
						std::vector<int16_t> facings;
						for (int64_t frame = lastBrake; frame <= end; frame++)
						{
							Load(uint64_t(frame));
							facings.push_back(marioState->faceAngle[1]);
						}
						const int afterBrake = int(facings.size()) - 1;
						int loopTurn = 0;
						for (int i = afterBrake; i >= 1; i--)
						{
							const int turn = int(int16_t(facings[i] - facings[i - 1]));
							taken.turnedAtMost = taken.turnedAtMost && std::abs(turn) <= 2048;
							const bool loopFrame = std::abs(turn) == 2048 && (loopTurn == 0 || turn == loopTurn);
							if (loopFrame && taken.loopFrames == afterBrake - i)
							{
								loopTurn = turn;
								taken.loopFrames++;
							}
						}
						taken.climbFrames = afterBrake - taken.loopFrames;
						return true;
					});
				CustomStatus.loops.push_back(taken);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};

	// The search, then the frames of every loop it finished.
	std::vector<LoopTaken> RunLoops(LibSm64& resource, int maxShots)
	{
		const Configuration config = OneOscillationConfiguration(maxShots);
		const NormalSpecsDto specs = SouthwestOscillationSpecs();
		auto solutions = Scattershot_BitfsDr::ConfigureScattershot(config)
			.ImportResourcePerThread([&](int) -> Sm64Resource* { return &resource; })
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84, true)
			.Run<LoopFromRunOut>(specs);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}

		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		auto trace = TopLevelScriptBuilder<LoopTrace>::Build(m64)
			.ImportResource(&resource)
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84, true)
			.Run(SouthwestSeventhCrossing, diffs);
		return trace.loops;
	}
}

// The running loop (the maintainer, 2026-12-02; ROADMAP 4.38): Mario reverses at the end of
// the run out by running a loop, in the turnaround's place. The move rests on two things the
// game does. A stick held back from a run is a turnaround, which takes 4.9 of speed a frame
// up the slope. A stick that is not held back, on any frame of it, ends the turnaround: Mario
// walks again on that same frame, at the speed he has left, and a walk turns 2048 a frame
// toward the stick. The first part plays those two frames from the southwest example's
// seventh crossing and reads them from the game. It also holds the metric script's rule:
// with the loop drawn, the way back begins on the first walking frame after a turnaround of
// one frame; without it, the phase is as it was. The second part runs the stage's move
// itself, from the example's run out, and reads every loop it finished: one to three frames
// that each took a turnaround's speed, then walking frames only, all of them in the way
// back's phase. The first of those may be the climb's, up to six frames up the slope, which
// turn Mario toward uphill. The rest are the loop's: each a turn of 2048, all the same way.
// One thread, deterministic.
TEST_CASE("dr-oscillations: the running loop slows on a turnaround's frames, then walks and turns 2048 a frame, in the way back's phase")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	for (const bool drawsLoop : { true, false })
	{
		const BrokenOffTurnaround taken = RunBrokenOffTurnaround(resources[0], drawsLoop);
		REQUIRE(taken.found);
		CHECK(taken.brakeAction == ACT_TURNING_AROUND);
		CHECK(taken.speedBefore - taken.brakeSpeed > 4.0f);
		CHECK(taken.speedBefore - taken.brakeSpeed < 6.0f);
		CHECK(taken.walkAction == ACT_WALKING);
		CHECK(std::fabs(taken.walkSpeed - taken.brakeSpeed) < 1.5f);
		CHECK(taken.turned == 2048);
		CHECK(taken.phase == (drawsLoop ? BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING : BitfsDrMetrics::Phase::TURN_AROUND));

		if (drawsLoop)
		{
			char line[240];
			std::snprintf(line, sizeof(line), "from %.2f a frame with the stick held back leaves %.2f; the next, with the stick 45 degrees from the facing, is a walk at %.2f that turned %d",
				double(taken.speedBefore), double(taken.brakeSpeed), double(taken.walkSpeed), taken.turned);
			MESSAGE(line);
		}
	}

	const int shots = 100;
	const std::vector<LoopTaken> loops = RunLoops(resources[0], shots);
	REQUIRE(!loops.empty());

	size_t byBrake[4] = { 0, 0, 0, 0 };
	size_t climbed = 0;
	const LoopTaken* longest = &loops[0];
	for (const LoopTaken& taken : loops)
	{
		CHECK(taken.brakeFrames >= 1);
		CHECK(taken.brakeFrames <= 3);
		CHECK(taken.brakeTook);
		CHECK(taken.climbFrames <= 6); // the move draws up to six frames of climb after the brake
		CHECK(taken.loopFrames >= 1);
		CHECK(taken.walked);
		CHECK(taken.wayBack);
		CHECK(taken.turnedAtMost);
		if (taken.brakeFrames >= 1 && taken.brakeFrames <= 3)
			byBrake[taken.brakeFrames]++;
		climbed += taken.climbFrames > 0 ? 1 : 0;
		if (taken.loopFrames > longest->loopFrames)
			longest = &taken;
	}
	// A loop of ten frames or more faces downhill on most of them, and comes out faster
	// than it went in.
	if (longest->loopFrames >= 10)
		CHECK(longest->speedOut > longest->speedIn);

	char line[300];
	std::snprintf(line, sizeof(line), "%zu loops finished in %d shots: %zu, %zu and %zu after a brake of 1, 2 and 3 frames, %zu with a climb after the brake; the longest loop %d frames, in at %.2f and out at %.2f",
		loops.size(), shots, byBrake[1], byBrake[2], byBrake[3], climbed, longest->loopFrames, double(longest->speedIn), double(longest->speedOut));
	MESSAGE(line);
}

namespace
{
	// The search for the dive recover turn's own frames: from the example's sixth crossing,
	// which he makes at 31 of speed, Mario runs on with his facing kept, and from a walking
	// frame at the dive's speed the turn is drawn beside that run. A walking Mario in the way back's phase ends the pellet:
	// in this search only a finished dive recover turn gets there. Of the stage's rules the
	// death rule is kept, as in the cases above.
	class DiveFromRunOut : public Scattershot_BitfsDr
	{
	public:
		DiveFromRunOut(Alias_Scattershot_BitfsDr& scattershot, NormalSpecsDto specs)
			: Scattershot_BitfsDr(scattershot, 7, specs, 3, 84, true, 0.0f, BitfsDrMoveWeights()) {}

		void SelectMovementOptions() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			const auto state = GetMetrics(GetCurrentFrame());
			const bool running = (state.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL || state.phase == BitfsDrMetrics::Phase::TURN_UPHILL)
				&& state.marioAction == ACT_WALKING;
			AddRandomMovementOption(
				{
					{CustomMoves::KEEP_FACING, running ? 1 : 0},
					{CustomMoves::DIVE_RECOVER, running && marioState->forwardVel >= 29.0f ? 2 : 0}
				});
		}

		bool ValidateState() override
		{
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			return !MarioDeath::IsDying(*marioState);
		}

		bool IsSolution() override
		{
			const auto state = GetMetrics(GetCurrentFrame());
			return state.phase == BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING && state.marioAction == ACT_WALKING;
		}
	};

	// What a finished dive recover turn's frames did, read from the game.
	struct DiveTaken
	{
		bool dived = false;    // a frame ended on the dive's slide, 10 or more faster than the frame before
		bool paused = false;   // on the three frames after it nothing in the level moved
		int airFrames = 0;     // the rollout's frames in the air
		int tiltSteps = 0;     // how far the tilt fell from the dive to the landing, in steps of 0.02
		bool stopped = false;  // the landing stop had its speed for one frame and none on the next
		bool crept = false;    // then one walking frame at under 1 of speed
		int idleFrames = 0;    // then idle frames
		bool left = false;     // then one walking frame at 7.5 to 10.5 of speed, the path's last
		bool phases = true;    // the metric's phases: the dive recover's to the last frame in the air, the quickturn's to the creeping frame, the way back's from the first idle frame
		float diveFrom = 0;    // his speed before the dive
		float diveSpeed = 0;   // and on the dive's frame
		float travelled = 0;   // from where he dived to where he landed
		BitfsDrMetrics::Phase idlePhase = BitfsDrMetrics::Phase::INITIAL; // the phase on the first idle frame
	};

	// Each finished turn's path replayed (Apply) under the stage's metric script.
	class DiveTrace : public TopLevelScript<Sm64Resource, BitfsDrMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<DiveTaken> dives; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		DiveTrace(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				DiveTaken taken;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						const int64_t end = int64_t(GetCurrentFrame());
						auto at = [&](int64_t frame) { return GetMetrics(uint64_t(frame)); };
						using Phase = BitfsDrMetrics::Phase;

						// The dive's frame: the first that ends on the slide.
						int64_t frame = _startFrame + 1;
						while (frame <= end && at(frame).marioAction != ACT_DIVE_SLIDE)
							frame++;
						if (frame + 3 > end)
							return true;
						const auto dive = at(frame);
						const auto before = at(frame - 1);
						taken.diveFrom = before.fSpd;
						taken.diveSpeed = dive.fSpd;
						taken.dived = dive.fSpd - taken.diveFrom > 10.0f;
						taken.phases = taken.phases && dive.phase == Phase::ATTEMPT_DR;

						// The pause: three frames on which Mario and the pyramid are where they were.
						taken.paused = true;
						for (int i = 1; i <= 3; i++)
						{
							const auto state = at(frame + i);
							taken.paused = taken.paused && state.marioX == dive.marioX && state.marioZ == dive.marioZ && state.fSpd == dive.fSpd
								&& state.pyraNormX == dive.pyraNormX && state.pyraNormZ == dive.pyraNormZ;
							taken.phases = taken.phases && state.phase == Phase::ATTEMPT_DR;
						}
						frame += 4;

						// The rollout's frames in the air, then the landing stop's two frames.
						while (frame <= end && at(frame).marioAction == ACT_FORWARD_ROLLOUT)
						{
							taken.phases = taken.phases && at(frame).phase == Phase::ATTEMPT_DR;
							taken.airFrames++;
							frame++;
						}
						if (frame + 1 > end)
							return true;
						const auto landing = at(frame);
						const auto stop = at(frame + 1);
						taken.stopped = landing.marioAction == ACT_FREEFALL_LAND_STOP && landing.fSpd > 0.0f
							&& stop.marioAction == ACT_FREEFALL_LAND_STOP && stop.fSpd == 0.0f;
						taken.phases = taken.phases && landing.phase == Phase::QUICKTURN && stop.phase == Phase::QUICKTURN;
						taken.tiltSteps = int(std::lround((dive.xzSum - landing.xzSum) / 0.02f));
						taken.travelled = std::sqrt((landing.marioX - before.marioX) * (landing.marioX - before.marioX) + (landing.marioZ - before.marioZ) * (landing.marioZ - before.marioZ));
						frame += 2;

						// The quickturn: a creeping frame, then idle frames, then the leave.
						if (frame > end)
							return true;
						taken.crept = at(frame).marioAction == ACT_WALKING && at(frame).fSpd < 1.0f;
						taken.phases = taken.phases && at(frame).phase == Phase::QUICKTURN;
						frame++;
						if (frame <= end)
							taken.idlePhase = at(frame).phase;
						while (frame <= end && at(frame).marioAction == ACT_IDLE)
						{
							taken.phases = taken.phases && at(frame).phase == Phase::RUN_DOWNHILL_PRE_CROSSING;
							taken.idleFrames++;
							frame++;
						}
						taken.left = frame == end && at(frame).marioAction == ACT_WALKING && at(frame).fSpd >= 7.5f && at(frame).fSpd <= 10.5f;
						taken.phases = taken.phases && frame == end && at(frame).phase == Phase::RUN_DOWNHILL_PRE_CROSSING;
						return true;
					});
				CustomStatus.dives.push_back(taken);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};

	// The search: the path of every turn it finished, as the inputs from the sixth crossing.
	std::vector<M64Diff> SearchDives(LibSm64& resource, const Configuration& config, const NormalSpecsDto& specs)
	{
		auto solutions = Scattershot_BitfsDr::ConfigureScattershot(config)
			.ImportResourcePerThread([&](int) -> Sm64Resource* { return &resource; })
			.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84, false, true)
			.Run<DiveFromRunOut>(specs);

		std::vector<M64Diff> diffs;
		for (const auto& solution : solutions)
		{
			if (!solution.m64Diff.frames.empty())
				diffs.push_back(solution.m64Diff);
		}
		return diffs;
	}

	// The search, then the frames of every turn it finished, read under a metric script
	// that is told the stage draws the move and under one that is not.
	std::vector<DiveTaken> RunDives(LibSm64& resource, int maxShots, std::vector<DiveTaken>& undrawn)
	{
		Configuration config = OneOscillationConfiguration(maxShots);
		config.StartFrame = SouthwestSixthCrossing;
		const NormalSpecsDto specs = SouthwestOscillationSpecs();
		const std::vector<M64Diff> diffs = SearchDives(resource, config, specs);

		M64 m64(config.M64Path);
		REQUIRE(m64.load());
		std::vector<DiveTaken> drawn;
		for (const bool drawsDive : { true, false })
		{
			auto trace = TopLevelScriptBuilder<DiveTrace>::Build(m64)
				.ImportResource(&resource)
				.ConfigureMetricScript(SouthwestRest, 3, specs, 15, SouthwestTargetNx, SouthwestTargetNz, 84, false, drawsDive)
				.Run(SouthwestSixthCrossing, diffs);
			(drawsDive ? drawn : undrawn) = trace.dives;
		}
		return drawn;
	}
}

// The dive recover turn (the maintainer, 2026-12-02; ROADMAP 4.39): Mario reverses on the run
// out with a pause-buffered dive recover up the slope and a quickturn, in the turnaround's
// place. The case runs the stage's move from the southwest example's sixth crossing, where
// the example's Mario is just fast enough to dive after the turn uphill, and reads every turn
// it finished from the game: a dive that lands on its own frame, 15 faster; three frames on
// which the level does not run; the rollout's flight; a landing stop that has the landing's
// speed for one frame and none on the next; one frame at under 1 of speed; idle frames; and
// a walk at about 9 that faces where the stick points. It also holds the metric script's
// rule: with the move drawn the way back begins on the first idle frame, and without it that
// frame is not the way back's. One thread, deterministic.
TEST_CASE("dr-oscillations: the dive recover turn dives up the slope with the pause buffer, stops on its landing, and leaves from idle in the way back's phase")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 300;
	std::vector<DiveTaken> undrawn;
	const std::vector<DiveTaken> dives = RunDives(resources[0], shots, undrawn);
	REQUIRE(!dives.empty());
	REQUIRE(undrawn.size() == dives.size());

	int leastAir = 99, mostAir = 0, leastTilt = 99, mostTilt = 0, mostIdle = 0;
	float leastTravel = 1e9f, mostTravel = 0.0f;
	for (const DiveTaken& taken : dives)
	{
		CHECK(taken.dived);
		CHECK(taken.diveFrom >= 29.0f);
		CHECK(taken.paused);
		CHECK(taken.airFrames >= 1);
		CHECK(taken.airFrames <= 9); // the press's frame and up to eight more
		CHECK(taken.tiltSteps >= 0);
		CHECK(taken.stopped);
		CHECK(taken.crept);
		CHECK(taken.idleFrames >= 1);
		CHECK(taken.idleFrames <= 11); // the idle frame and up to ten of the wait
		CHECK(taken.left);
		CHECK(taken.phases);
		CHECK(taken.idlePhase == BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING);
		leastAir = std::min(leastAir, taken.airFrames);
		mostAir = std::max(mostAir, taken.airFrames);
		leastTilt = std::min(leastTilt, taken.tiltSteps);
		mostTilt = std::max(mostTilt, taken.tiltSteps);
		mostIdle = std::max(mostIdle, taken.idleFrames);
		leastTravel = std::min(leastTravel, taken.travelled);
		mostTravel = std::max(mostTravel, taken.travelled);
	}
	for (const DiveTaken& taken : undrawn)
		CHECK(taken.idlePhase != BitfsDrMetrics::Phase::RUN_DOWNHILL_PRE_CROSSING);

	char line[320];
	std::snprintf(line, sizeof(line), "%zu dive recover turns finished in %d shots: the dive from %.2f to %.2f, %d to %d frames in the air over %.0f to %.0f units, the tilt down %d to %d steps of 0.02, up to %d idle frames",
		dives.size(), shots, double(dives[0].diveFrom), double(dives[0].diveSpeed), leastAir, mostAir, double(leastTravel), double(mostTravel), leastTilt, mostTilt, mostIdle);
	MESSAGE(line);
}

namespace
{
	// How the ending's metric script reads a finished dive recover turn and the run after it.
	struct TurnReadByEnding
	{
		bool departedBefore = false; // the script read a departure before the dive: the turn is not judged
		bool leftPlatform = false;   // Mario walked off the platform after the turn, before he was running
		bool dived = false;    // the dive's frame is in the dive's phase, the approach the dive recover's
		bool landed = false;   // the landing stop's two frames are in the edge's phase, the approach still the dive recover's
		bool walked = true;    // every frame after them stays there until the walk is a run
		bool ranAgain = false; // the first walking frame over the run off's 16 that gained speed: the run's phase, no approach, no quickturn
		bool stayed = true;    // and every frame after it is in the run's phase
		float runSpeed = 0;    // his speed on that frame
	};

	// Each finished turn's path replayed (Apply) under the ending's metric script, then a run
	// down the slope until Mario is well over the run off's speed.
	class TurnUnderEnding : public TopLevelScript<Sm64Resource, BitfsScEndingMetrics>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::vector<TurnReadByEnding> turns; // one per diff
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		TurnUnderEnding(int64_t startFrame, const std::vector<M64Diff>& diffs) : _startFrame(startFrame), _diffs(diffs) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			for (const M64Diff& diff : _diffs)
			{
				TurnReadByEnding read;
				ExecuteAdhoc([&]()
					{
						Apply(diff);
						MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
						Camera* camera = *(Camera**)(ReadState("gCamera"));
						for (int i = 0; i < 10 && marioState->forwardVel <= BitfsScEndingMetrics::RunOffSpeed + 4.0f; i++)
						{
							const auto downhill = Inputs::GetClosestInputByYawHau(marioState->floorAngle, 32, camera->yaw);
							AdvanceFrameWrite(Inputs(0, downhill.first, downhill.second));
						}
						const int64_t end = int64_t(GetCurrentFrame());
						auto at = [&](int64_t frame) { return GetMetrics(uint64_t(frame)); };
						using Phase = BitfsScEndingMetrics::Phase;
						using Approach = BitfsScEndingMetrics::Approach;

						// The dive's frame: the first that ends on the slide.
						int64_t frame = _startFrame + 1;
						while (frame <= end && (!at(frame).initialized || at(frame).marioAction != ACT_DIVE_SLIDE))
							frame++;
						if (frame > end)
							return true;
						// A departure before the dive is not this case's subject: the turn is skipped.
						if (at(frame).departed && at(frame).departureFrame < frame)
						{
							read.departedBefore = true;
							return true;
						}
						read.dived = at(frame).phase == Phase::DIVE && at(frame).approach == Approach::DIVE_RECOVER;

						// The landing stop's two frames.
						while (frame <= end && at(frame).marioAction != ACT_FREEFALL_LAND_STOP)
							frame++;
						if (frame + 1 > end)
							return true;
						read.landed = true;
						for (int i = 0; i < 2; i++)
							read.landed = read.landed && at(frame + i).phase == Phase::EDGE && at(frame + i).approach == Approach::DIVE_RECOVER;
						frame += 2;

						// The quickturn, the idle frames, the leave and the run after it.
						bool running = false;
						for (; frame <= end; frame++)
						{
							const auto state = at(frame);
							// A turn that left its landing facing the edge beside it walks off the
							// platform before it is running: a departure, and nothing more to judge.
							if (state.departed)
							{
								read.leftPlatform = !running;
								break;
							}
							const bool run = state.marioAction == ACT_WALKING && state.fSpd > BitfsScEndingMetrics::RunOffSpeed && state.fSpd > at(frame - 1).fSpd;
							if (!running && run)
							{
								running = true;
								read.ranAgain = state.phase == Phase::SWING && state.approach == Approach::NONE && !state.quickturn;
								read.runSpeed = state.fSpd;
							}
							else if (!running)
								read.walked = read.walked && state.phase == Phase::EDGE && state.approach == Approach::DIVE_RECOVER;
							else
								read.stayed = read.stayed && state.phase == Phase::SWING;
						}
						return true;
					});
				CustomStatus.turns.push_back(read);
			}
			return true;
		}
		bool assertion() override { return true; }

	private:
		int64_t _startFrame;
		const std::vector<M64Diff>& _diffs;
	};
}

// The ending's metric script reads every frame from the fixer's hand-over on, the oscillations
// among them. A dive recover turn of an oscillation has the frames of the ending's own dive
// recover approach: a dive with the pause buffer, a rollout and a landing stop. Until
// 2026-12-02 the script then held that Mario stood at the squish edge for good, so a hand-over
// that had turned this way was offered only the ending's moves for leaving, and gave no squish
// cancel (ROADMAP 4.39). The case replays every turn the search of the case above finishes,
// runs Mario down the slope after it, and holds what the script reads: the dive's phase on the
// dive, the edge's phase with the dive recover for the approach from the landing stop on, and
// the run's phase with no approach from the first walking frame over the run off's 16 that is
// still gaining speed. A turn that walks off the platform before it is running is judged up
// to there. One thread, deterministic.
TEST_CASE("sc-ending: a dive recover turn in the oscillations is not the ending's approach once Mario runs again")
{
	PipelineConfig pipeline = PipelineConfig::Load(g_config);
	REQUIRE_MESSAGE(fs::exists(SouthwestMovie(pipeline)), "the fourth example movie is not beside the config's movie");
	std::vector<LibSm64> resources;
	OneResource(pipeline, resources);

	const int shots = 300;
	Configuration config = OneOscillationConfiguration(shots);
	config.StartFrame = SouthwestSixthCrossing;
	const std::vector<M64Diff> diffs = SearchDives(resources[0], config, SouthwestOscillationSpecs());
	REQUIRE(!diffs.empty());

	// The script starts two frames after the crossing. Mario is 0.17 above the lava at the
	// crossing, and the search's first frame from it can take him a step further down, where
	// the lava is his floor for that one frame and the pyramid is not his platform. The script
	// reads such a frame as the departure, as it would in the ending.
	BitfsScEndingArgs args = SouthwestArgs();
	args.initialFrame = SouthwestSixthCrossing + 2;
	M64 m64(config.M64Path);
	REQUIRE(m64.load());
	auto trace = TopLevelScriptBuilder<TurnUnderEnding>::Build(m64)
		.ImportResource(&resources[0])
		.ConfigureMetricScript(args)
		.Run(SouthwestSixthCrossing, diffs);
	REQUIRE(trace.turns.size() == diffs.size());

	float slowest = 1e9f, fastest = 0.0f;
	size_t ran = 0;
	for (const TurnReadByEnding& read : trace.turns)
	{
		if (read.departedBefore)
			continue;
		CHECK(read.dived);
		CHECK(read.landed);
		CHECK(read.walked);
		if (read.leftPlatform)
			continue;
		ran++;
		CHECK(read.ranAgain);
		CHECK(read.stayed);
		slowest = std::min(slowest, read.runSpeed);
		fastest = std::max(fastest, read.runSpeed);
	}

	// Most of the turns run again on the platform. The others left the pyramid for a frame
	// before the dive, or left the landing facing the edge beside it and walked off.
	CHECK(ran * 2 > trace.turns.size());

	char line[240];
	std::snprintf(line, sizeof(line), "%zu of %zu dive recover turns run again under the ending's metric script: the run's phase from the walking frame at %.2f to %.2f of speed",
		ran, trace.turns.size(), double(slowest), double(fastest));
	MESSAGE(line);
}
