#include "Stages.hpp"
#include "ExportSolutions.hpp"
#include "StageArgs.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <exception>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <cstdio>
#include <map>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

#include <tasfw/Inputs.hpp>
#include <tasfw/Script.hpp>
#include <sm64/Camera.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/Types.hpp>

#include <BitFSPyramidOscillation.hpp>
#include <BitFsAreFixer.hpp>
#include <BitFsObjects.hpp>
#include <BitFsScApproach.hpp>
#include <Scattershot_BitfsDr.hpp>
#include <Scattershot_BitfsScEnding.hpp>
#include "TiltTargetShot.hpp"

using nlohmann::json;
namespace fs = std::filesystem;

namespace
{
	// --- Solution data as named numbers ---------------------------------------------------

	// A solution's per-axis values (std::array<float, 3> or std::array<int, 3>) as prefix0..2.
	template <class Values>
	void PutVector(std::map<std::string, double>& metrics, const char* prefix, const Values& values)
	{
		for (size_t i = 0; i < values.size(); i++)
			metrics[prefix + std::to_string(i)] = values[i];
	}

	std::map<std::string, double> Metrics(const TiltTargetShotSolution& data)
	{
		std::map<std::string, double> metrics {
			{ "pyraNormX", data.pyraNormX }, { "pyraNormY", data.pyraNormY }, { "pyraNormZ", data.pyraNormZ },
			{ "equilibriumFrame", double(data.equilibriumFrame) }
		};
		PutVector(metrics, "error", data.error);
		PutVector(metrics, "remainderError", data.remainderError);
		PutVector(metrics, "adjustedRemainderError", data.adjustedRemainderError);
		PutVector(metrics, "incrementFrames", data.incrementFrames);
		return metrics;
	}

	// The normal's names as a tilt-target solution's, so the oscillation stage reads either; the
	// frame it starts from is the fixer's hand-over ("input:handoverFrame").
	std::map<std::string, double> Metrics(const ScriptStatus<BitFsAreFixer>& data)
	{
		std::map<std::string, double> metrics {
			{ "pyraNormX", data.normal[0] }, { "pyraNormY", data.normal[1] }, { "pyraNormZ", data.normal[2] },
			{ "handoverFrame", double(data.handoverFrame) }, { "handoverX", data.handoverPos[0] }, { "handoverZ", data.handoverPos[2] },
			{ "restFrame", double(data.restFrame) }, { "restX", data.restPos[0] }, { "restZ", data.restPos[2] },
			{ "restNormX", data.restNormal[0] }, { "restNormZ", data.restNormal[2] }, { "restErrorX", double(data.restErrorX) },
			{ "rounds", double(data.rounds) }, { "turnRounds", double(data.turnRounds) }, { "framesAfterRest", double(data.framesAfterRest) }
		};
		PutVector(metrics, "adjustedRemainderError", data.adjustedRemainderError);
		PutVector(metrics, "incrementFrames", data.incrementFrames);
		return metrics;
	}

	std::map<std::string, double> Metrics(const Scattershot_BitfsDr_Solution& data)
	{
		std::map<std::string, double> metrics {
			{ "fSpd", data.fSpd }, { "downhillPeak", data.downhillPeak }, { "pyraNormX", data.pyraNormX }, { "pyraNormY", data.pyraNormY }, { "pyraNormZ", data.pyraNormZ },
			{ "xzSum", data.xzSum }, { "currentOscillation", double(data.currentOscillation) },
			{ "roughTargetAngle", double(data.roughTargetAngle) }
		};
		PutVector(metrics, "incrementFrames", data.incrementFrames);
		return metrics;
	}

	// The ending's solution: what the leave and the squish probe were, so the set of ways
	// through can be read from the solutions file (README.md, "The stages").
	std::map<std::string, double> Metrics(const BitfsScEndingSolution& data)
	{
		std::map<std::string, double> metrics {
			{ "fSpd", data.fSpd }, { "pyraNormX", data.pyraNormX }, { "pyraNormY", data.pyraNormY }, { "pyraNormZ", data.pyraNormZ },
			{ "xzSum", data.xzSum },
			{ "approach", double(data.approach) }, { "boosted", double(data.boosted) },
			{ "leaveAction", double(data.leaveAction) }, { "leaveSpeed", data.leaveSpeed },
			{ "leaveYaw", double(data.leaveYaw) }, { "leaveFirstPerson", double(data.leaveFirstPerson) }, { "quickturn", double(data.quickturn) },
			{ "leaveEdgeDistance", data.leaveEdgeDistance }, { "strainBackFrames", double(data.strainBackFrames) },
			{ "nutLandings", double(data.nutLandings) }, { "departureFrame", double(data.departureFrame) },
			{ "squishFrame", double(data.squishFrame) }, { "probeIndex", double(data.probeIndex) },
			{ "probeDx", data.probeDx }, { "probeDz", data.probeDz }, { "probeSpeed", data.probeSpeed }, { "probeHeight", data.probeHeight },
			{ "probeNormX", data.probeNormalX }, { "probeNormZ", data.probeNormalZ },
			// Mario on the frame before the squish, for the coverage report (scripts/ending_coverage.py).
			{ "marioX", data.marioX }, { "marioY", data.marioY }, { "marioZ", data.marioZ },
			{ "faceYaw", double(data.faceYaw) }, { "ySpeed", data.ySpeed }, { "squishAction", double(data.squishAction) },
			// His velocity over the ground there: its x and z, its speed and its direction (MarioXzVelocity.hpp).
			{ "xSpeed", data.xSpeed }, { "zSpeed", data.zSpeed }, { "xzSpeed", data.xzSpeed }, { "xzYaw", double(data.xzYaw) },
			{ "edgeAlong", data.edgeAlong }, { "edgeOutside", data.edgeOutside },
			{ "heightAboveLava", data.heightAboveLava }, { "edgeFacing", double(data.edgeFacing) },
			{ "framesToSpare", double(data.framesToSpare) }, { "ceilingStop", double(data.ceilingStop) }
		};
		// The track platform's index and whether Mario touched it, each left out where the
		// run could not say (BitfsScEndingSolution): a solution then has no such metric, and
		// the solutions database an empty value.
		if (data.trackPlatformIndex >= 0)
			metrics["trackPlatformIndex"] = double(data.trackPlatformIndex);
		if (data.trackPlatformContact >= 0)
			metrics["trackPlatformContact"] = double(data.trackPlatformContact);
		return metrics;
	}

	// Solutions cross stage boundaries as input diffs only, as main.cpp always did; the data
	// of the new stage's type starts out default.
	template <class TData>
	std::vector<ScattershotSolution<TData>> PipeIn(const SolutionSet* input)
	{
		std::vector<ScattershotSolution<TData>> solutions;
		if (input)
		{
			solutions.reserve(input->solutions.size());
			for (const SolutionRecord& record : input->solutions)
				solutions.emplace_back(TData(), record.m64Diff);
		}
		return solutions;
	}

	template <class TData>
	SolutionSet ToSet(const StageContext& context, const std::vector<ScattershotSolution<TData>>& solutions)
	{
		SolutionSet set;
		set.stage = context.stage.name;
		set.type = context.stage.type;
		set.startFrame = context.stage.startFrame;
		set.solutions.reserve(solutions.size());
		for (const ScattershotSolution<TData>& solution : solutions)
			set.solutions.push_back(SolutionRecord { solution.m64Diff, Metrics(solution.data) });
		return set;
	}

	std::string ArgsWhere(const StageContext& context)
	{
		return "stages[" + context.stage.name + "].args";
	}

	// The "platform" argument: the gObjectPool slot of the tilting pyramid a stage works on, one
	// of the two the level spawns (BitFsObjects.hpp, which the run verifies at start-up); 84,
	// the one the movie's dive lands on, when absent.
	int PyramidSlot(const json& a, const StageContext& context, const std::string& where)
	{
		int platform = int(ArgNumber(a, "platform", context.input, 84, where));
		for (const ExpectedObject& object : BitFsExpectedObjects)
		{
			if (object.slot == platform && std::string_view(object.behavior) == "bhvBitfsTiltingInvertedPyramid")
				return platform;
		}
		ConfigError("\"platform\" in " + where + " must be the slot of a tilting pyramid (BitFsObjects.hpp: 84 or 83), not " + std::to_string(platform));
	}

	// The "bully" argument: the gObjectPool slot of the bully the ending's squish probe moves,
	// one the layout check verifies (BitFsObjects.hpp: 27, the lowest of the level's four, the
	// maintainer's choice); -1 asks for no probe, so no solution is ever found.
	int BullySlot(const json& a, const StageContext& context, const std::string& where)
	{
		int bully = int(ArgNumber(a, "bully", context.input, 27, where));
		if (bully < 0)
			return -1;
		for (const ExpectedObject& object : BitFsExpectedObjects)
		{
			if (object.slot == bully && std::string_view(object.behavior) == "bhvSmallBully")
				return bully;
		}
		ConfigError("\"bully\" in " + where + " must be the slot of a bully the layout check verifies (BitFsObjects.hpp: 27), not " + std::to_string(bully));
	}

	M64 LoadMovie(const Configuration& config)
	{
		M64 m64(config.M64Path);
		if (!m64.load())
			throw std::runtime_error("cannot load movie " + config.M64Path.string());
		return m64;
	}

	// --- the corner: its import from the game, and the replay check of its solutions ----------

	// Plays the game to the frame and exports the corner's level (once; the pointer passed
	// in is reused) and a state for it with the objects named: the one way a script hands
	// out what it reads (ExportSave).
	class CornerImport : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			std::shared_ptr<const BitfsCornerLevel> level;
			std::optional<ImportedSave<Sm64Mem>> state;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		CornerImport(int64_t frame, BitfsCornerObjects objects, std::shared_ptr<const BitfsCornerLevel> level)
			: _frame(frame), _objects(objects), _level(std::move(level)) { }
		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_frame);
			if (!_level)
				_level = std::make_shared<const BitfsCornerLevel>(ExportSave<BitfsCornerLevel>().state);
			CustomStatus.level = _level;
			CustomStatus.state = ExportSave<Sm64Mem>(*_level, _objects);
			return true;
		}
		bool assertion() override { return CustomStatus.state.has_value(); }

	private:
		int64_t _frame;
		BitfsCornerObjects _objects;
		std::shared_ptr<const BitfsCornerLevel> _level;
	};

	// Replays the solutions from the start frame and reads, at the end of each, what the stages
	// read: the same on either resource, so the two readings can be compared.
	//
	// The solutions of a run share most of their inputs: they are the search's lineages, which
	// part from each other a segment at a time. So the replay plays them as a tree (Tree below):
	// a frame that several solutions play alike is played once, and the replay goes back, by a
	// load, only to where they part. Replaying each solution from the start frame instead
	// played 83 times the frames on 37,928 squish cancels of one run (ROADMAP 4.23).
	class ReplayProbe : public TopLevelScript<Sm64Resource>
	{
	public:
		struct Probe
		{
			int64_t frame = 0;
			float pos[3] = {};
			float vel[3] = {};
			float forwardVel = 0;
			uint32_t action = 0;
			int16_t faceYaw = 0;
			float floorHeight = 0;
			float normal[3] = {};
			bool operator==(const Probe&) const = default;
		};

		// The solutions' inputs as a tree. Each node is one frame's input. Its children are the
		// inputs played on the next frame by the solutions that have played alike up to that
		// node. Node 0 stands for the start frame itself and has no input. Built once, then
		// walked on each resource.
		struct Tree
		{
			struct Node
			{
				Inputs inputs;
				uint32_t firstChild = 0;  // 0 for none: node 0 is never a child
				uint32_t nextSibling = 0; // 0 for none
				uint32_t firstEnd = 0;    // a solution whose inputs end on this node, plus 1; 0 for none
				uint32_t solutions = 0;   // the solutions that play this node's input
			};

			int64_t startFrame = 0;
			std::vector<Node> nodes;
			std::vector<uint32_t> nextEnd; // for each solution: the next solution that ends on the same node, plus 1

			// A solution plays its own input on every frame its diff has, and the movie's on the
			// others, from the start frame to its diff's last frame, as Script::Apply plays it.
			// The walk starts at the set's start frame, or at the first frame of a diff that
			// begins before it.
			Tree(const std::vector<SolutionRecord>& solutions, int64_t setStartFrame, const M64& m64)
			{
				startFrame = setStartFrame;
				for (const SolutionRecord& solution : solutions)
				{
					if (!solution.m64Diff.frames.empty())
						startFrame = std::min(startFrame, int64_t(solution.m64Diff.frames.begin()->first));
				}
				nodes.emplace_back();
				nodes[0].solutions = uint32_t(solutions.size());
				nextEnd.assign(solutions.size(), 0);
				for (size_t i = 0; i < solutions.size(); i++)
				{
					const auto& frames = solutions[i].m64Diff.frames;
					const int64_t end = frames.empty() ? setStartFrame : int64_t(frames.rbegin()->first) + 1;
					auto own = frames.begin();
					uint32_t node = 0;
					for (int64_t frame = startFrame; frame < end; frame++)
					{
						Inputs inputs;
						if (own != frames.end() && int64_t(own->first) == frame)
							inputs = (own++)->second;
						else
						{
							auto movie = m64.frames.find(uint64_t(frame));
							inputs = movie != m64.frames.end() ? movie->second : Inputs(0, 0, 0); // TopLevelScript's default past the movie
						}
						uint32_t child = nodes[node].firstChild;
						while (child != 0 && !(nodes[child].inputs == inputs))
							child = nodes[child].nextSibling;
						if (child == 0)
						{
							child = uint32_t(nodes.size());
							Node added;
							added.inputs = inputs;
							added.nextSibling = nodes[node].firstChild;
							nodes.push_back(added);
							nodes[node].firstChild = child;
						}
						nodes[child].solutions++;
						node = child;
					}
					nextEnd[i] = nodes[node].firstEnd;
					nodes[node].firstEnd = uint32_t(i + 1);
				}
			}
		};

		class CustomScriptStatus
		{
		public:
			std::vector<Probe> probes; // by the solution's index
			size_t read = 0;           // the solutions read
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		ReplayProbe(const Tree& tree) : _tree(tree) { }
		bool validation() override { return true; }
		bool execution() override
		{
			_marioState = (MarioState*)(ReadState("gMarioStates"));
			Object* objectPool = (Object*)(ReadState("gObjectPool"));
			_pyramid = &objectPool[84]; // level-specific index; AGENTS.md, known problems
			CustomStatus.probes.resize(_tree.nextEnd.size());
			LongLoad(_tree.startFrame);
			Walk(0);
			return true;
		}
		bool assertion() override { return CustomStatus.read == _tree.nextEnd.size(); }

	private:
		const Tree& _tree;
		MarioState* _marioState = nullptr;
		Object* _pyramid = nullptr;

		// Plays the tree on from `node`, whose input is the last one played. The solutions that
		// end there are read; then each of its children is played once. Where it has several,
		// every child but the one most solutions take is played in a sandbox, which returns to
		// this frame by a load of the save made here; the most taken one goes on in place. A
		// child played in a sandbox then has at most half its parent's solutions, so sandboxes
		// inside sandboxes go at most log2(solutions) levels deep, however long the solutions are.
		void Walk(uint32_t node)
		{
			while (true)
			{
				for (uint32_t end = _tree.nodes[node].firstEnd; end != 0; end = _tree.nextEnd[end - 1])
					Read(end - 1);

				uint32_t most = 0;
				uint32_t children = 0;
				for (uint32_t child = _tree.nodes[node].firstChild; child != 0; child = _tree.nodes[child].nextSibling)
				{
					children++;
					if (most == 0 || _tree.nodes[child].solutions > _tree.nodes[most].solutions)
						most = child;
				}
				if (children == 0)
					return;
				if (children > 1)
				{
					Save(); // the children part here: each sandbox below returns here by a load of it
					for (uint32_t child = _tree.nodes[node].firstChild; child != 0; child = _tree.nodes[child].nextSibling)
					{
						if (child == most)
							continue;
						ExecuteAdhoc([&, child]()
							{
								AdvanceFrameWrite(_tree.nodes[child].inputs);
								Walk(child);
								return true;
							});
					}
				}
				AdvanceFrameWrite(_tree.nodes[most].inputs);
				node = most;
			}
		}

		// What the stages read, at the end of solution `index`.
		void Read(size_t index)
		{
			Probe& probe = CustomStatus.probes[index];
			probe.frame = GetCurrentFrame();
			std::copy(_marioState->pos, _marioState->pos + 3, probe.pos);
			std::copy(_marioState->vel, _marioState->vel + 3, probe.vel);
			probe.forwardVel = _marioState->forwardVel;
			probe.action = _marioState->action;
			probe.faceYaw = _marioState->faceAngle[1];
			probe.floorHeight = _marioState->floorHeight;
			probe.normal[0] = _pyramid->oTiltingPyramidNormalX;
			probe.normal[1] = _pyramid->oTiltingPyramidNormalY;
			probe.normal[2] = _pyramid->oTiltingPyramidNormalZ;
			CustomStatus.read++;
		}
	};

	// --- tilt-target: TiltTargetShot, one pass ----------------------------------------------

	SolutionSet RunTiltTarget(StageContext& context)
	{
		const std::string where = ArgsWhere(context);
		const json& a = context.stage.args;
		RejectUnknownKeys(a,
			{ "initialFrame", "targetNx", "targetNz", "neighborhood", "errorType", "targetDimension", "fixNonTargetDimensionARE",
				"fixTargetDimensionARE", "targetARE", "minNx", "maxNx", "minNz", "maxNz" },
			where);

		TiltTargetShotArgs args;
		args.InitialFrame = int64_t(ArgNumber(a, "initialFrame", context.input, double(context.stage.startFrame), where));
		args.TargetNx = float(ArgNumberOrTopLevel(a, "targetNx", context.input, context.pipeline.targetNx, where)); // the stage's own, or the setup's at the config's top level
		args.TargetNz = float(ArgNumberOrTopLevel(a, "targetNz", context.input, context.pipeline.targetNz, where));
		args.Neighborhood = int(ArgNumber(a, "neighborhood", context.input, 100, where));

		std::string errorType = ArgString(a, "errorType", "adjusted", where);
		if (errorType == "adjusted")
			args.ErrorType = int(TiltTargetShot::ErrorType::ADJUSTED);
		else if (errorType == "absolute")
			args.ErrorType = int(TiltTargetShot::ErrorType::ABSOLUTE_ERROR);
		else
			ConfigError("\"errorType\" in " + where + " must be \"adjusted\" or \"absolute\"");

		std::string dimension = ArgString(a, "targetDimension", "x", where);
		if (dimension != "x" && dimension != "z")
			ConfigError("\"targetDimension\" in " + where + " must be \"x\" or \"z\"");
		args.TargetXDimension = dimension == "x";

		args.FixNonTargetDimensionARE = ArgBool(a, "fixNonTargetDimensionARE", false, where);
		args.FixTargetDimensionARE = ArgBool(a, "fixTargetDimensionARE", false, where);
		args.TargetARE = int(ArgNumber(a, "targetARE", context.input, 0, where));
		args.minNx = float(ArgNumber(a, "minNx", context.input, 0, where));
		args.maxNx = float(ArgNumber(a, "maxNx", context.input, 0, where));
		args.minNz = float(ArgNumber(a, "minNz", context.input, 0, where));
		args.maxNz = float(ArgNumber(a, "maxNz", context.input, 0, where));

		Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
		auto input = PipeIn<TiltTargetShotSolution>(context.input);
		auto solutions = TiltTargetShot::ConfigureScattershot(config)
			.ImportResourcePerThread([&](auto threadId) { return context.resources[threadId]; })
			.PipeFrom(input)
			.ConfigureMetricScript(args)
			.Visualize(context.stage.visualize)
			.Run<TiltTargetShot>(args);
		return ToSet(context, solutions);
	}

	// --- dr-oscillations: Scattershot_BitfsDr once per target oscillation ----------------------

	SolutionSet RunDrOscillations(StageContext& context)
	{
		const std::string where = ArgsWhere(context);
		const json& a = context.stage.args;
		RejectUnknownKeys(a,
			{ "equilibriumFrame", "quadrant", "platform", "minOscillationFrames", "targetNx", "targetNz", "maxOscillations", "minOscillations",
				"firstShots", "shots", "lastShots", "lastMaxSolutions", "keepTop", "lastKeepTop", "passRetries", "handOverFallback", "requireIncrementParity", "minFirstCrossingSpeed", "firstCrossingDirection", "lastCrossingDirection", "normalSpecs", "moves" },
			where);

		int64_t equilibriumFrame = int64_t(ArgNumber(a, "equilibriumFrame", context.input, where));
		int quadrant = int(ArgNumber(a, "quadrant", context.input, 4, where));
		if (quadrant < 1 || quadrant > 4)
			ConfigError("\"quadrant\" in " + where + " must be 1 to 4 (the corner: 1 is +x +z, 2 is +x -z, 3 is -x -z, 4 is -x +z)");
		int platform = PyramidSlot(a, context, where);
		int minOscillationFrames = int(ArgNumber(a, "minOscillationFrames", context.input, 15, where));
		// The setup's target normal, the one the adjusted remainder error conserved is measured
		// against: the stage's own "targetNx" and "targetNz", or the config's top-level ones
		// (the maintainer, 2026-12-01: stated once for the fixer and the oscillation stages).
		float targetNx = float(ArgNumberOrTopLevel(a, "targetNx", context.input, context.pipeline.targetNx, where));
		float targetNz = float(ArgNumberOrTopLevel(a, "targetNz", context.input, context.pipeline.targetNz, where));
		int maxOscillations = int(ArgNumber(a, "maxOscillations", context.input, 5, where));
		// The oscillation the tilt regime begins at (the maintainer, 2026-10-17): the
		// oscillations before it are outside the regime whatever the tilt, so the regime's
		// floor, its speed comparisons and its bins begin there (NormalSpecsDto::minOscillations).
		// The window rule does not go by it. 0 asks none. In a stage that continues another's
		// it counts the oscillations this stage adds, as maxOscillations does.
		int minOscillations = int(ArgNumber(a, "minOscillations", context.input, 0, where));
		if (minOscillations < 0)
			ConfigError("\"minOscillations\" in " + where + " must be at least 0");
		long long firstShots = (long long)ArgNumber(a, "firstShots", context.input, 50000, where);
		long long shots = (long long)ArgNumber(a, "shots", context.input, 30000, where);
		long long lastShots = (long long)ArgNumber(a, "lastShots", context.input, 30000, where);
		int lastMaxSolutions = int(ArgNumber(a, "lastMaxSolutions", context.input, 1000000, where));
		// The last pass hands on all of its solutions unless lastKeepTop says how many, the
		// fastest (the maintainer, 2026-10-13: the final oscillation stage's hand-over to the
		// ending trimmed as a pass's to the next is); 0 is all. The rewind's hand-over too.
		size_t lastKeepTop = size_t(ArgNumber(a, "lastKeepTop", context.input, 0, where));
		size_t keepTop = size_t(ArgNumber(a, "keepTop", context.input, 10, where));
		int passRetries = int(ArgNumber(a, "passRetries", context.input, 0, where));
		bool requireIncrementParity = ArgBool(a, "requireIncrementParity", true, where);
		bool handOverFallback = ArgBool(a, "handOverFallback", true, where);
		// Which way the last pass's solutions leave their crossing (the maintainer's two-stage
		// lineup, 2026-10-13; ROADMAP 4.12): "far", Mario running toward the far end of the
		// chord, the squish edge's corner, which the ending stage needs; "near", the other way,
		// for a stage whose oscillations a second oscillation stage continues with one more,
		// which then ends far. A crossing's roughTargetAngle is the end the normal steps toward,
		// the one Mario came from. Which end the squish edge's corner is at follows from the
		// setup's target edge, the config's top-level "targetEdge" (FarCrossingAngle; the
		// maintainer, 2026-11-24: the edge is one setting and the same stages serve either).
		std::string lastCrossingDirection = ArgString(a, "lastCrossingDirection", "far", where);
		if (lastCrossingDirection != "far" && lastCrossingDirection != "near")
			ConfigError("\"lastCrossingDirection\" in " + where + " must be \"far\" or \"near\", not \"" + lastCrossingDirection + "\"");
		const bool farIsA = FarCrossingAngle(context.pipeline, quadrant) == BitfsDrMetrics::RoughTargetAngleA(quadrant);
		const bool wantFinalA = (lastCrossingDirection == "far") == farIsA;
		// The corner Mario runs toward as he leaves a crossing with this roughTargetAngle, for
		// the stage's log: his heading is the opposite chord end.
		auto cornerToward = [](int16_t roughTargetAngle)
		{
			const bool towardX = gSineTable[uint16_t(roughTargetAngle) >> 4] < 0;
			const bool towardZ = gCosineTable[uint16_t(roughTargetAngle) >> 4] < 0;
			return towardX ? (towardZ ? 1 : 2) : (towardZ ? 4 : 3);
		};
		// The first crossing's direction, which the leg's own fixes from the rest's normal
		// (Scattershot_BitfsDr::FirstCrossingAngle; the maintainer, 2026-10-17: one direction
		// per oscillation, settled at the stage's start, every pass holding to it, the script
		// refusing a crossing the other way). The config may state it, "far" or "near" as
		// above, and is refused when the leg cannot give it; the stage prints it either way.
		std::string firstCrossingDirection = ArgString(a, "firstCrossingDirection", "", where);
		if (!firstCrossingDirection.empty() && firstCrossingDirection != "far" && firstCrossingDirection != "near")
			ConfigError("\"firstCrossingDirection\" in " + where + " must be \"far\" or \"near\", not \"" + firstCrossingDirection + "\"");
		// Whether the last pass crosses at the angle A, given the angle a pass crosses at and
		// which pass it is: the passes alternate. One oscillation more where the last would
		// cross the other way.
		auto settleLastPass = [&](int knownPass, bool knownPassA)
		{
			const int finalPass = maxOscillations - 1;
			const bool finalA = (finalPass - knownPass) % 2 == 0 ? knownPassA : !knownPassA;
			if (finalA != wantFinalA)
				maxOscillations++;
		};
		float minFirstCrossingSpeed = float(ArgNumber(a, "minFirstCrossingSpeed", context.input, 0.0, where)); // 0: no floor
		// The swing's moves after a crossing, by weight (BitfsDrMoveWeights; the maintainer,
		// 2026-10-19): the lead run, the probe's run, the uphill turn and the turnaround; the
		// oscillation aimed at the window's crossing point (2026-10-21); and the example
		// movies' three choices as one-frame moves (2026-11-21): the run out up the axis, the
		// turnaround that ends facing down the slope, and the way back's frame that keeps the
		// facing, the last two weighed against the way back's two moves at 1 each.
		BitfsDrMoveWeights moves;
		if (a.contains("moves"))
		{
			const json& movesJson = RequireObject(a, "moves", where);
			const std::string movesWhere = where + ".moves";
			RejectUnknownKeys(movesJson, { "leadRun", "probeRun", "turnUphill", "turnAround", "targetCrossing", "runUpAxis", "faceDownSlope", "keepFacing", "runningLoop", "diveRecover" }, movesWhere);
			moves.leadRun = int(ArgNumber(movesJson, "leadRun", context.input, moves.leadRun, movesWhere));
			moves.probeRun = int(ArgNumber(movesJson, "probeRun", context.input, moves.probeRun, movesWhere));
			moves.turnUphill = int(ArgNumber(movesJson, "turnUphill", context.input, moves.turnUphill, movesWhere));
			moves.turnAround = int(ArgNumber(movesJson, "turnAround", context.input, moves.turnAround, movesWhere));
			moves.targetCrossing = int(ArgNumber(movesJson, "targetCrossing", context.input, moves.targetCrossing, movesWhere));
			moves.runUpAxis = int(ArgNumber(movesJson, "runUpAxis", context.input, moves.runUpAxis, movesWhere));
			moves.faceDownSlope = ArgNumber(movesJson, "faceDownSlope", context.input, moves.faceDownSlope, movesWhere);
			moves.keepFacing = ArgNumber(movesJson, "keepFacing", context.input, moves.keepFacing, movesWhere);
			// The running loop (the maintainer, 2026-12-02): the reversal at the run out's end
			// as a loop Mario runs, drawn beside the turnaround at this weight. 0, the default,
			// leaves it out.
			moves.runningLoop = ArgNumber(movesJson, "runningLoop", context.input, moves.runningLoop, movesWhere);
			// The dive recover turn (the maintainer, 2026-12-02): the reversal as a pause-buffered
			// dive recover up the slope and a quickturn, drawn beside the run out's moves at this
			// weight. 0, the default, leaves it out.
			moves.diveRecover = ArgNumber(movesJson, "diveRecover", context.input, moves.diveRecover, movesWhere);
			if (moves.leadRun < 0 || moves.probeRun < 0 || moves.turnUphill < 0 || moves.turnAround < 0 || moves.targetCrossing < 0
				|| moves.runUpAxis < 0 || moves.faceDownSlope < 0 || moves.keepFacing < 0 || moves.runningLoop < 0 || moves.diveRecover < 0)
				ConfigError("\"moves\" in " + where + " must not be negative");
		}

		const json& specsJson = RequireObject(a, "normalSpecs", where);
		const std::string specsWhere = where + ".normalSpecs";
		RejectUnknownKeys(specsJson,
			{ "startXzSum", "minXzSum", "maxDropBelowRest", "tiltRule", "legExitSpeed", "legMinClearance", "maxXzSum", "maxExitXzSum", "minEndClearance", "minCrossingAxisDiff", "oneCell", "speedRule", "speedGates", "minAxis", "minLavaClearance", "maxRetreat", "handoverXzSum", "minMajor" }, specsWhere);
		NormalSpecsDto specs;
		specs.minXzSum = float(ArgNumber(specsJson, "minXzSum", context.input, specsWhere));
		specs.startXzSum = float(ArgNumber(specsJson, "startXzSum", context.input, double(specs.minXzSum), specsWhere));
		if (specs.startXzSum > specs.minXzSum)
			ConfigError("\"startXzSum\" in " + specsWhere + " must not exceed \"minXzSum\"");
		// Which rule holds the tilt (the maintainer, 2026-12-01 and 02): "floors", the three
		// floors, which a stage without the setting has; or "window", the window rule, for a
		// stage that continues another's oscillations (TiltRule).
		const std::string tiltRule = ArgString(specsJson, "tiltRule", "floors", specsWhere);
		if (tiltRule == "floors")
			specs.tiltRule = TiltRule::FLOORS;
		else if (tiltRule == "window")
			specs.tiltRule = TiltRule::WINDOW;
		else
			ConfigError("\"tiltRule\" in " + specsWhere + " must be \"floors\" or \"window\", not \"" + tiltRule + "\"");
		// The floors' drop below the rest's own tilt (0.05 when absent, the rule's fixed
		// number until 2026-12-01); where startXzSum is lower than the rest's tilt less this,
		// the floor is startXzSum (Scattershot_BitfsDr::TiltFloor). The window rule does not
		// read it.
		specs.maxDropBelowRest = float(ArgNumber(specsJson, "maxDropBelowRest", context.input, double(specs.maxDropBelowRest), specsWhere));
		if (specs.maxDropBelowRest < 0.0f)
			ConfigError("\"maxDropBelowRest\" in " + specsWhere + " must be 0 or more");
		// The old lineup's handover (0: none), against the rest's own tilt from the input's
		// solution: above it, the initial phase runs the tilt up to it first.
		specs.handoverXzSum = float(ArgNumber(specsJson, "handoverXzSum", context.input, 0.0, specsWhere));
		std::optional<double> restNx = context.input ? context.input->Metric("pyraNormX") : std::nullopt;
		std::optional<double> restNz = context.input ? context.input->Metric("pyraNormZ") : std::nullopt;
		specs.restXzSum = restNx && restNz ? float(std::fabs(*restNx) + std::fabs(*restNz)) : 2.0f;
		specs.legExitSpeed = float(ArgNumber(specsJson, "legExitSpeed", context.input, 16.0, specsWhere));
		specs.legMinClearance = float(ArgNumber(specsJson, "legMinClearance", context.input, 0.0, specsWhere));
		specs.maxXzSum = float(ArgNumber(specsJson, "maxXzSum", context.input, 2.0, specsWhere));
		if (specs.maxXzSum < specs.minXzSum)
			ConfigError("\"maxXzSum\" in " + specsWhere + " must not be below \"minXzSum\"");
		specs.maxExitXzSum = float(ArgNumber(specsJson, "maxExitXzSum", context.input, 2.0, specsWhere));
		if (specs.maxExitXzSum < specs.minXzSum)
			ConfigError("\"maxExitXzSum\" in " + specsWhere + " must not be below \"minXzSum\"");
		specs.minEndClearance = float(ArgNumber(specsJson, "minEndClearance", context.input, 0.0, specsWhere));
		specs.minCrossingAxisDiff = float(ArgNumber(specsJson, "minCrossingAxisDiff", context.input, 0.0, specsWhere));
		// The hand-overs held to one cell of the normal (the maintainer, 2026-11-23): the first
		// at or above minCrossingAxisDiff, at the tilt the exit window holds.
		specs.oneCell = ArgBool(specsJson, "oneCell", false, specsWhere);
		if (specs.oneCell && specs.minCrossingAxisDiff <= 0.0f)
			ConfigError("\"oneCell\" in " + specsWhere + " needs \"minCrossingAxisDiff\", the difference between the normal's axes the cell starts at");
		// Where the "gain speed each crossing" rule compares a crossing with the one two before
		// it (the maintainer, 2026-10-19): "regime" (both in the regime), "everywhere" (both
		// below it or both in it, never across its edge) or "off".
		const std::string speedRule = ArgString(specsJson, "speedRule", "regime", specsWhere);
		if (speedRule == "regime")
			specs.speedRule = SpeedRule::REGIME;
		else if (speedRule == "everywhere")
			specs.speedRule = SpeedRule::EVERYWHERE;
		else if (speedRule == "off")
			specs.speedRule = SpeedRule::OFF;
		else
			ConfigError("\"speedRule\" in " + specsWhere + " must be \"regime\", \"everywhere\" or \"off\", not \"" + speedRule + "\"");
		// Which of the rule's two comparisons apply (the maintainer, 2026-10-19): "both", "run"
		// (the probed downhill run's peak only) or "crossing" (the crossing's speed only).
		const std::string speedGates = ArgString(specsJson, "speedGates", "both", specsWhere);
		if (speedGates == "both")
			specs.speedGates = SpeedGates::BOTH;
		else if (speedGates == "run")
			specs.speedGates = SpeedGates::RUN;
		else if (speedGates == "crossing")
			specs.speedGates = SpeedGates::CROSSING;
		else
			ConfigError("\"speedGates\" in " + specsWhere + " must be \"both\", \"run\" or \"crossing\", not \"" + speedGates + "\"");
		specs.minAxis = float(ArgNumber(specsJson, "minAxis", context.input, 0.0, specsWhere));
		specs.minLavaClearance = float(ArgNumber(specsJson, "minLavaClearance", context.input, 0.0, specsWhere));
		specs.maxRetreat = float(ArgNumber(specsJson, "maxRetreat", context.input, double(INFINITY), specsWhere));
		specs.minMajor = float(ArgNumber(specsJson, "minMajor", context.input, specsWhere));

		Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
		using Solution = ScattershotSolution<Scattershot_BitfsDr_Solution>;

		auto run = [&](int targetOscillation, const std::vector<Solution>& input, bool finalPass, int attempt)
		{
			std::optional<Visualization> visualize = context.stage.visualize; // one viewer tab per pass, and per retry
			if (visualize)
				visualize->title += " (oscillation " + std::to_string(targetOscillation) + (attempt > 0 ? ", retry " + std::to_string(attempt) : "") + ")";
			return Scattershot_BitfsDr::ConfigureScattershot(config)
				.ImportResourcePerThread([&](auto threadId) { return context.resources[threadId]; })
				.PipeFrom(input)
				.ConfigureMetricScript(equilibriumFrame, quadrant, specs, minOscillationFrames, targetNx, targetNz, platform, moves.runningLoop > 0, moves.diveRecover > 0)
				.Visualize(visualize)
				.Run<Scattershot_BitfsDr>(targetOscillation, specs, quadrant, platform, finalPass, minFirstCrossingSpeed, moves);
		};

		// The first pass is the swing's first leg from the rest, until Mario can turn around,
		// its solutions the roots of the first oscillation's pass. (Searching for the first
		// oscillation straight from the rest was tried and is worse: the shots go to the
		// lineup's early blocks, whose pellets mostly die, and end after ten failures.)
		// A pass that yields too few roots for the next (fewer than keepTop; for the last pass,
		// none) runs again from the same roots under a seed derived from the run's, up to
		// passRetries times, its solutions pooled. The first oscillation comes about one run in
		// two whatever the rules (ROADMAP 4.6); the retry bounds the stage's failure at those
		// odds to the power of the attempts, and a deterministic run stays one.
		auto runWithRetries = [&](int targetOscillation, const std::vector<Solution>& input, bool finalPass)
		{
			std::vector<Solution> pooled;
			const int seed = config.Seed;
			const std::size_t enough = finalPass ? 1 : keepTop;
			for (int attempt = 0; attempt <= passRetries; attempt++)
			{
				if (attempt > 0)
				{
					config.Seed = seed + attempt * 7919;
					std::printf("dr-oscillations: oscillation %d has %llu solution(s), retrying (%d of %d) under seed %d\n",
						targetOscillation, (unsigned long long)pooled.size(), attempt, passRetries, config.Seed);
				}
				std::vector<Solution> found = run(targetOscillation, input, finalPass, attempt);
				pooled.insert(pooled.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
				if (pooled.size() >= enough)
					break;
			}
			config.Seed = seed;
			return pooled;
		};

		// Each pass's carried roots go to a file beside the stage's solutions (PassFile), so a
		// run can start at any oscillation from them ("start": "<stage>:<n>"; ROADMAP 4.2).
		std::vector<int64_t> passSolutions; // each pass's yield, for the set
		std::map<int, SolutionSet> carriedSets; // what each pass carried, by pass, as written: for the rewind below
		auto cachePass = [&](int targetOscillation, const std::vector<Solution>& carried)
		{
			SolutionSet set = ToSet(context, carried);
			set.passSolutions = passSolutions;
			for (SolutionRecord& record : set.solutions)
				record.metrics["equilibriumFrame"] = double(equilibriumFrame);
			fs::path file = context.pipeline.PassFile(context.stage.name, targetOscillation);
			fs::create_directories(file.parent_path());
			set.Save(file);
			carriedSets[targetOscillation] = std::move(set);
		};
		// The last pass's exit rules, which a solution must meet to leave the stage: the regime's
		// tilt (minXzSum, and no more than maxExitXzSum), with oneCell the one cell of the normal,
		// and the step parity. The rewind below hands on only such solutions.
		auto meetsExitRules = [&](const SolutionRecord& record)
		{
			auto metric = [&](const char* name)
			{
				auto found = record.metrics.find(name);
				return found == record.metrics.end() ? 0.0 : found->second;
			};
			return metric("xzSum") >= double(specs.minXzSum)
				&& metric("xzSum") <= double(specs.maxExitXzSum)
				&& (!specs.oneCell || BitfsDrMetrics::InFirstCell(float(metric("pyraNormX")), float(metric("pyraNormZ")), specs.minCrossingAxisDiff))
				&& (!requireIncrementParity || std::fmod(std::fabs(metric("incrementFrames0")), 2.0) == std::fmod(std::fabs(metric("incrementFrames2")), 2.0));
		};
		// Each pass's whole pool, before the hand-over trims it, kept by pass and written beside
		// the pass file (<stage>.oscillation<n>.pool.json) so a run started at a later oscillation
		// reads it too: where the rewind takes its solutions, filtered by the exit rules of the run
		// that rewinds, not of the run that wrote the file (the maintainer, 2026-10-12, ROADMAP
		// 4.21: eligibility is the solution's, by the exit tilt; the direction is the pass's).
		std::map<int, SolutionSet> poolSets;
		auto poolFile = [&](int pass) { return context.pipeline.PassFile(context.stage.name, pass).replace_extension(".pool.json"); };
		auto recordPool = [&](int targetOscillation, const std::vector<Solution>& pool)
		{
			SolutionSet set = ToSet(context, pool);
			set.passSolutions = passSolutions;
			for (SolutionRecord& record : set.solutions)
				record.metrics["equilibriumFrame"] = double(equilibriumFrame);
			fs::path file = poolFile(targetOscillation);
			fs::create_directories(file.parent_path());
			set.Save(file);
			poolSets[targetOscillation] = std::move(set);
		};
		// A pass's solutions that meet the exit rules: from its pool, this run's or the file a
		// resumed run's earlier pass wrote, else (a run from before the pool files) from what
		// that pass carried.
		auto exitSet = [&](int pass)
		{
			SolutionSet pool;
			if (auto found = poolSets.find(pass); found != poolSets.end())
				pool = found->second;
			else if (fs::path file = poolFile(pass); fs::exists(file))
				pool = SolutionSet::Load(file);
			else if (auto found = carriedSets.find(pass); found != carriedSets.end())
				pool = found->second;
			else if (fs::path file = context.pipeline.PassFile(context.stage.name, pass); fs::exists(file))
				pool = SolutionSet::Load(file);
			std::erase_if(pool.solutions, [&](const SolutionRecord& record) { return !meetsExitRules(record); });
			return pool;
		};
		// The hand-over, for the run's log: what a pass found and what the next one starts from,
		// by 0.01 by 0.01 cell of the pyramid's normal (one lattice point, the normal stepping
		// 0.01 an axis): how many, their fastest and slowest.
		auto cell = [](const Solution& s) { return std::pair<int, int>(int(std::lround(s.data.pyraNormX * 100.0f)), int(std::lround(s.data.pyraNormZ * 100.0f))); };
		auto logHandOver = [&](int targetOscillation, std::size_t found, const std::vector<Solution>& carried)
		{
			std::map<std::pair<int, int>, std::vector<std::pair<float, float>>> cells; // the crossing's speed and its probed run, per solution
			for (const Solution& s : carried)
				cells[cell(s)].push_back({ s.data.fSpd, s.data.downhillPeak });
			std::printf("dr-oscillations: oscillation %d found %llu solution(s), carrying %llu in %llu cell(s) of the normal (direction %d):",
				targetOscillation, (unsigned long long)found, (unsigned long long)carried.size(), (unsigned long long)cells.size(),
				carried.empty() ? 0 : int(carried[0].data.roughTargetAngle));
			for (const auto& [key, speeds] : cells)
			{
				auto bySpeed = [](const std::pair<float, float>& x, const std::pair<float, float>& y) { return x.first < y.first; };
				auto byRun = [](const std::pair<float, float>& x, const std::pair<float, float>& y) { return x.second < y.second; };
				std::printf(" [n (%.2f, %.2f) x%llu spd %.2f..%.2f run %.2f..%.2f]", key.first / 100.0, key.second / 100.0, (unsigned long long)speeds.size(),
					std::max_element(speeds.begin(), speeds.end(), bySpeed)->first, std::min_element(speeds.begin(), speeds.end(), bySpeed)->first,
					std::max_element(speeds.begin(), speeds.end(), byRun)->second, std::min_element(speeds.begin(), speeds.end(), byRun)->second);
			}
			std::printf("\n");
		};

		// The roots a pass hands to the next: the keepTop fastest of its solutions (the
		// maintainer, 2026-10-07; the fastest of each 0.01 cell of the normal was tried on
		// 2026-10-06 and carried the pass's every tilt without a faster crossing, ROADMAP 4.6),
		// fastest by the run the crossing can make, probed there (downhillPeak; the crossing's
		// own speed where no run was probed): the speed peaks a few frames after the crossing,
		// and the crossing is what is persisted (the maintainer's design, 2026-10-19).
		auto rank = [](const Solution& s) { return std::max(s.data.downhillPeak, s.data.fSpd); };
		auto keepFastest = [&](std::vector<Solution>& found, std::size_t count)
		{
			std::stable_sort(found.begin(), found.end(), [&](const Solution& x, const Solution& y) { return rank(x) > rank(y); });
			if (found.size() > count)
				found.resize(count);
		};
		auto keepFastestRecords = [&](SolutionSet& set, std::size_t count)
		{
			auto speed = [](const SolutionRecord& record)
			{
				auto metric = [&](const char* name)
				{
					auto found = record.metrics.find(name);
					return found == record.metrics.end() ? 0.0 : found->second;
				};
				return std::max(metric("downhillPeak"), metric("fSpd"));
			};
			std::stable_sort(set.solutions.begin(), set.solutions.end(), [&](const SolutionRecord& x, const SolutionRecord& y) { return speed(x) > speed(y); });
			if (set.solutions.size() > count)
				set.solutions.resize(count);
		};

		// An input that is itself an oscillation stage's output continues its lineages: this
		// stage begins at the oscillation after the input's, the input's solutions the roots
		// the pass before carried, and its maxOscillations counts the oscillations it adds (the
		// maintainer's two-stage lineup, 2026-10-13: a first stage at a lower tilt, where the
		// swings keep their speed, ending the near way, and a final oscillation that raises the
		// tilt to the ending's).
		const bool continuesInput = context.input != nullptr && context.input->type == "dr-oscillations" && context.pipeline.startStage != context.stage.name;
		int startOscillation = context.pipeline.startStage == context.stage.name ? context.pipeline.startPass : 0;
		int inputOscillation = -1; // the input's latest oscillation, whose solutions are this stage's roots
		if (continuesInput)
		{
			// The input's latest oscillation: a rewind hands on several passes' pools (6, 4 and
			// 2 when 7 fails), and this stage continues one oscillation at a time from the
			// latest; the earlier pools are not its roots (the maintainer, 2026-10-18: a pass
			// that took them swung their lineages through every oscillation between, both ways).
			for (const SolutionRecord& record : context.input->solutions)
			{
				auto found = record.metrics.find("currentOscillation");
				if (found != record.metrics.end())
					inputOscillation = std::max(inputOscillation, int(found->second));
			}
			if (inputOscillation < 0)
				ConfigError("stage \"" + context.stage.name + "\": its input is an oscillation stage's output without a currentOscillation metric");
			startOscillation = inputOscillation + 1;
			maxOscillations += inputOscillation + 1;
			minOscillations += inputOscillation;
		}
		specs.minOscillations = minOscillations; // counted from the rest, as the metric script counts
		// The first crossing's direction from the rest's normal, for a run from the leg or from
		// the first oscillation's roots (a later start reads the direction its roots crossed in).
		auto settleFromRest = [&]()
		{
			if (!restNx || !restNz)
				ConfigError("stage \"" + context.stage.name + "\": its input's solution has no pyraNormX and pyraNormZ, the rest's normal the first crossing's direction is read from");
			const int16_t firstAngle = Scattershot_BitfsDr::FirstCrossingAngle(float(*restNx), float(*restNz), quadrant);
			const bool firstA = firstAngle == BitfsDrMetrics::RoughTargetAngleA(quadrant);
			const bool firstFar = firstA == farIsA;
			char normal[64];
			std::snprintf(normal, sizeof normal, "(%.4f, %.4f)", *restNx, *restNz);
			if (!firstCrossingDirection.empty() && (firstCrossingDirection == "far") != firstFar)
				ConfigError("\"firstCrossingDirection\" in " + where + " asks \"" + firstCrossingDirection + "\" but the leg from the rest's normal " + normal
					+ " crosses " + (firstFar ? "far" : "near") + " first (it runs along the rest's steeper axis, away from the lower edge)");
			settleLastPass(1, firstA);
			std::printf("dr-oscillations: the first crossing heads %s, toward corner %d (roughTargetAngle %d after it; the leg from the rest's normal %s), the last pass at %d, toward corner %d\n",
				firstFar ? "far" : "near", cornerToward(firstAngle), int(firstAngle), normal, maxOscillations - 1,
				cornerToward(wantFinalA ? BitfsDrMetrics::RoughTargetAngleA(quadrant) : BitfsDrMetrics::RoughTargetAngleB(quadrant)));
		};
		std::vector<Solution> solutions;
		if (startOscillation == 0)
		{
			settleFromRest();
			config.MaxShots = firstShots;
			auto initial = PipeIn<Scattershot_BitfsDr_Solution>(context.input);
			solutions = runWithRetries(0, initial, maxOscillations <= 1);
			passSolutions.push_back(int64_t(solutions.size()));
			{
				// The leg's hand-over, for the run's log: how many roots the first oscillation
				// starts from and their spread. The leg hands on its whole pool, up to the
				// scattershot's maxSolutions; keepTop trims the oscillation passes' output only
				// (the maintainer, 2026-10-12: held to its keepTop fastest, which are one end of the
				// chord, the leg gives the first oscillation nothing, on master's code as on this;
				// docs/performance-changelog.md).
				auto speeds = solutions | std::views::transform([](const Solution& s) { return s.data.fSpd; });
				auto tilts = solutions | std::views::transform([](const Solution& s) { return s.data.xzSum; });
				std::printf("dr-oscillations: the leg found %llu solution(s)", (unsigned long long)solutions.size());
				if (!solutions.empty())
					std::printf(", speed %.2f to %.2f, tilt %.3f to %.3f", std::ranges::min(speeds), std::ranges::max(speeds), std::ranges::min(tilts), std::ranges::max(tilts));
				// The first oscillation's deadline, where the leg runs from the rest (not the old
				// lineup): the frames the axis the leg runs against can still step toward flat
				// before the script refuses it. The turnaround and the way back have to fit in
				// them, so a first oscillation that finds nothing is read against this number
				// first (Scattershot_BitfsDr::FirstOscillationFramesLeft; README.md, "The first
				// oscillation's deadline"). The most over the leg's solutions: the pass keeps
				// states past the leg's end too, and the earliest end has the most left.
				if (!solutions.empty() && !(specs.handoverXzSum > specs.restXzSum + 0.005f))
				{
					auto left = solutions | std::views::transform([&](const Solution& s)
						{ return Scattershot_BitfsDr::FirstOscillationFramesLeft(s.data.pyraNormX, s.data.pyraNormZ, float(*restNx), float(*restNz), specs.minAxis); });
					std::printf("; the first oscillation has %d frames left where the leg ends soonest (the normal's %s above minAxis %.2f)",
						std::ranges::max(left), std::fabs(*restNz) >= std::fabs(*restNx) ? "z" : "x", specs.minAxis);
				}
				std::printf("\n");
			}
			cachePass(0, solutions);
			recordPool(0, solutions);
		}
		else
		{
			// From the cache, or from the input stage: the roots the pass before carried and the
			// yields so far. The direction that pass crossed in is on every root it carried, and
			// the last pass's direction follows from it (settleLastPass).
			SolutionSet cached;
			std::string source;
			if (continuesInput)
			{
				// The roots (the maintainer, 2026-10-20): every solution at the input's latest
				// oscillation, and when those are fewer than keepTop, the fastest of the pool
				// two oscillations before, then four before, until keepTop is reached. A rewind
				// hands on several pools of one parity (8, 6, 4 and 2 when 9 fails); a root from
				// an earlier pool crosses once in the pass like the rest, to its own next
				// oscillation (Scattershot_BitfsDr::PassCrossing), so no lineage swings through
				// the oscillations between (the maintainer, 2026-10-18). A pool of the other
				// parity would be taken for lineages that had crossed already; none is handed
				// on, and one is refused.
				cached = *context.input;
				std::map<int, SolutionSet> pools; // the input's solutions by oscillation
				for (SolutionRecord& record : cached.solutions)
				{
					auto found = record.metrics.find("currentOscillation");
					const int oscillation = found == record.metrics.end() ? -1 : int(found->second);
					if (oscillation < 0 || (inputOscillation - oscillation) % 2 != 0)
						ConfigError("stage \"" + context.stage.name + "\": its input holds a solution at oscillation " + std::to_string(oscillation)
							+ ", not aligned with its latest, " + std::to_string(inputOscillation));
					pools[oscillation].solutions.push_back(std::move(record));
				}
				cached.solutions.clear();
				std::string taken, left;
				for (auto it = pools.rbegin(); it != pools.rend(); ++it)
				{
					const std::size_t have = cached.solutions.size();
					const std::size_t all = it->second.solutions.size();
					if (it->first != inputOscillation && have >= keepTop)
					{
						left += (left.empty() ? "" : ", ") + std::to_string(it->first) + " (" + std::to_string(all) + ")";
						continue;
					}
					if (it->first != inputOscillation)
						keepFastestRecords(it->second, keepTop - have);
					const std::size_t took = it->second.solutions.size();
					taken += (taken.empty() ? "" : ", ") + std::to_string(took) + (took < all ? " of " + std::to_string(all) : "") + " at " + std::to_string(it->first);
					cached.solutions.insert(cached.solutions.end(), std::make_move_iterator(it->second.solutions.begin()), std::make_move_iterator(it->second.solutions.end()));
				}
				if (pools.size() > 1)
					std::printf("dr-oscillations: roots from the input's aligned oscillations, every solution at the latest and the fastest of the earlier up to keepTop %llu: %s%s%s\n",
						(unsigned long long)keepTop, taken.c_str(), left.empty() ? "" : "; left: ", left.c_str());
				source = "stage \"" + cached.stage + "\"";
			}
			else
			{
				fs::path file = context.pipeline.PassFile(context.stage.name, startOscillation - 1);
				if (!fs::exists(file))
					ConfigError("\"start\" asks stage \"" + context.stage.name + "\" to begin at oscillation " + std::to_string(startOscillation)
						+ " but " + file.string() + " does not exist; run the stage from an earlier oscillation first");
				cached = SolutionSet::Load(file);
				source = file.string();
			}
			if (cached.solutions.empty())
				ConfigError(source + " holds no roots to start from");
			solutions = PipeIn<Scattershot_BitfsDr_Solution>(&cached);
			carriedSets[startOscillation - 1] = cached;
			passSolutions = cached.passSolutions;
			if (startOscillation >= 2)
			{
				std::optional<double> direction = cached.Metric("roughTargetAngle");
				if (direction)
					settleLastPass(startOscillation - 1, int16_t(*direction) == BitfsDrMetrics::RoughTargetAngleA(quadrant));
			}
			else
				settleFromRest();
			if (startOscillation >= maxOscillations)
				ConfigError("\"start\" asks stage \"" + context.stage.name + "\" to begin at oscillation " + std::to_string(startOscillation)
					+ ", past its last pass (maxOscillations " + std::to_string(maxOscillations) + ", the first oscillation's direction counted)");
			std::printf("dr-oscillations: starting at oscillation %d from the %llu root(s) in %s, the last pass at %d\n",
				startOscillation, (unsigned long long)solutions.size(), source.c_str(), maxOscillations - 1);
		}

		// A regime that begins past the last pass never begins in this stage: its passes run
		// outside the regime throughout, a choice the config may make for a first stage, so it
		// is said rather than refused.
		if (minOscillations > maxOscillations - 1)
			std::printf("dr-oscillations: the regime begins at oscillation %d, past this stage's last pass at %d, so no pass of this stage is in it\n",
				minOscillations, maxOscillations - 1);

		config.MaxShots = shots;
		for (int targetOscillation = std::max(1, startOscillation); targetOscillation < maxOscillations; targetOscillation++)
		{
			bool finalPass = targetOscillation == maxOscillations - 1;
			if (finalPass)
			{
				config.MaxSolutions = lastMaxSolutions;
				config.MaxShots = lastShots;
			}

			solutions = runWithRetries(targetOscillation, solutions, finalPass);
			passSolutions.push_back(int64_t(solutions.size()));
			if (solutions.empty())
			{
				// The rewind (the maintainer, 2026-10-06, kept on 2026-10-10 over the free oscillations
				// tried between, ROADMAP 4.12; widened on 2026-10-12, ROADMAP 4.21): a pass that yields
				// nothing hands on every earlier solution that meets the last pass's rules, the
				// regime's tilt and the step parity, from the passes whose crossing heads toward the
				// squish-cancel quadrant (the final pass's parity, the passes alternating), each pass's
				// whole pool, not only the roots it carried. Eligibility is the solution's, the
				// direction the pass's, so a set that mixes regime and sub-regime tilts hands on its
				// regime part. A failing middle pass thus ends the stage early instead of ending the
				// run; none at all is the failure it was. The solutions are handed on as the pass
				// wrote them, records with their metrics (a pipe-in keeps only the inputs, and the
				// next stage reads the metrics: the direction, the hand-over frame), from this run
				// or from the pool files of the run a start at a later oscillation resumed.
				// Only this stage's own passes are read. A stage that continues another's
				// oscillations begins after the input's latest, so a pool file under its name
				// from before that was left by an earlier run, under whatever config that run
				// had (2026-12-01: dr-final, having found nothing at oscillation 12, handed the
				// ending the 46 hand-overs a run two hours older had left at oscillation 10).
				const int firstOwnPass = continuesInput ? inputOscillation + 1 : 0;
				SolutionSet fallback;
				std::string fallbackPasses;
				for (int pass = targetOscillation - 1; handOverFallback && pass >= firstOwnPass; pass--)
				{
					if ((maxOscillations - 1 - pass) % 2 != 0)
						continue;
					SolutionSet candidate = exitSet(pass);
					if (candidate.solutions.empty())
						continue;
					if (fallback.solutions.empty())
					{
						fallback.stage = candidate.stage;
						fallback.type = candidate.type;
						fallback.startFrame = candidate.startFrame;
					}
					fallbackPasses += (fallbackPasses.empty() ? "" : ", ") + std::to_string(pass) + " (" + std::to_string(candidate.solutions.size()) + ")";
					fallback.solutions.insert(fallback.solutions.end(),
						std::make_move_iterator(candidate.solutions.begin()), std::make_move_iterator(candidate.solutions.end()));
				}
				if (fallback.solutions.empty())
				{
					std::printf("dr-oscillations: no solutions at target oscillation %d\n", targetOscillation);
					SolutionSet none = ToSet(context, solutions);
					none.passSolutions = passSolutions;
					return none;
				}
				std::printf("dr-oscillations: no solutions at target oscillation %d; handing on the %llu solution(s) at the exit tilt from oscillation(s) %s, the passes whose crossing heads the last pass's way\n",
					targetOscillation, (unsigned long long)fallback.solutions.size(), fallbackPasses.c_str());
				fallback.passSolutions = passSolutions;
				if (lastKeepTop > 0)
					keepFastestRecords(fallback, lastKeepTop);
				return fallback;
			}
			std::size_t found = solutions.size();

			recordPool(targetOscillation, solutions);

			// The roots the next pass starts from: the keepTop fastest. The last pass hands on
			// all of its solutions, or the lastKeepTop fastest.
			if (targetOscillation < maxOscillations - 1)
				keepFastest(solutions, keepTop);
			else if (lastKeepTop > 0)
				keepFastest(solutions, lastKeepTop);

			logHandOver(targetOscillation, found, solutions);
			cachePass(targetOscillation, solutions);
		}

		if (requireIncrementParity)
		{
			std::erase_if(solutions, [](const Solution& s)
				{ return std::abs(s.data.incrementFrames[0]) % 2 != std::abs(s.data.incrementFrames[2]) % 2; });
		}

		SolutionSet set = ToSet(context, solutions);
		set.passSolutions = passSolutions;
		for (SolutionRecord& record : set.solutions)
			record.metrics["equilibriumFrame"] = double(equilibriumFrame); // for "input:equilibriumFrame" downstream
		return set;
	}

	// --- sc-ending: Scattershot_BitfsScEnding (the final run, the approach, the leave, the squish test) ---

	// The ending's arguments, read from its stage's as its search has them. Without the
	// stage's own "targetQuadrant" the target corner follows from the corner the oscillations
	// ran in: the input's, or without an input `setup`'s, the corner an ending's solutions
	// file states (a row's push is played with no hand-overs). `report` prints the corners
	// and the squish edge.
	BitfsScEndingArgs ScEndingArgs(const StageContext& context, const SolutionSetup* setup, bool report)
	{
		const std::string where = ArgsWhere(context);
		const json& a = context.stage.args;
		RejectUnknownKeys(a, { "initialFrame", "targetQuadrant", "targetEdge", "platform", "targetNx", "targetNz", "edgeSide", "maxLeaveSpeed",
			"bully", "bullySpeed", "probeFrames", "probeWindow", "squishMinSpeed", "squishMinClearance", "pauseBuffer", "landingTargeted", "landingBand", "moves" }, where);

		BitfsScEndingArgs args;
		args.initialFrame = int64_t(ArgNumber(a, "initialFrame", context.input, double(context.stage.startFrame), where));
		args.targetQuadrant = int(ArgNumber(a, "targetQuadrant", context.input, args.targetQuadrant, where));
		args.platform = PyramidSlot(a, context, where);
		// The target normal, or none (the maintainer, 2026-10-06): without targetNx and targetNz
		// the ending conserves the hand-over's own lattice and a squish cancel at any normal on
		// it counts, the solution recording which (probeNormX, probeNormZ).
		args.targetGiven = a.contains("targetNx") || a.contains("targetNz");
		if (args.targetGiven)
		{
			args.targetNx = float(ArgNumber(a, "targetNx", context.input, where));
			args.targetNz = float(ArgNumber(a, "targetNz", context.input, where));
		}
		args.edgeSide = float(ArgNumber(a, "edgeSide", context.input, args.edgeSide, where));
		args.maxLeaveSpeed = float(ArgNumber(a, "maxLeaveSpeed", context.input, args.maxLeaveSpeed, where));

		// The target edge (the maintainer, 2026-10-06): the axis the squish ledge runs along, "x"
		// or "z" (uscx, uscz; AGENTS.md's glossary), of the target corner's two edges. The squish
		// edge's outward side is then the corner's sign on the other axis, and the oscillation
		// corner is the one across the corner's other edge, the run's; the piped-in solutions must
		// be oriented toward the squish edge, their last crossing's run heading at it.
		{
			// The edge is the stage's own "targetEdge", or the setup's, the config's top-level
			// one, stated once for every stage (the maintainer, 2026-11-24), or "z".
			std::string edge = ArgString(a, "targetEdge", context.pipeline.targetEdge ? *context.pipeline.targetEdge : std::string("z"), where);
			// The target corner is the stage's own "targetQuadrant", or it follows from the
			// edge and the corner the oscillations ran in, which the input's solutions carry
			// as the signs of their normal: the other sign on z for an x-aligned squish edge,
			// on x for a z-aligned one. An input without the normal has 0 here, which no
			// corner has. The values are taken at once: GCC 14.2 reports a std::optional tested
			// and read in one condition as a read of an uninitialized value (docs/compilers.md).
			const double inputNx = context.input ? context.input->Metric("pyraNormX").value_or(0.0)
				: setup ? double(BitfsScEndingMetrics::CornerSignX(setup->corner)) : 0.0;
			const double inputNz = context.input ? context.input->Metric("pyraNormZ").value_or(0.0)
				: setup ? double(BitfsScEndingMetrics::CornerSignZ(setup->corner)) : 0.0;
			if (setup && setup->edge != edge)
				ConfigError("stage \"" + context.stage.name + "\" squishes off the " + edge + "-aligned edge, and the solutions' setup says the " + setup->edge + "-aligned one");
			if (!a.contains("targetQuadrant") && inputNx != 0.0 && inputNz != 0.0 && (edge == "x" || edge == "z"))
			{
				const int targetSignX = (inputNx > 0.0 ? 1 : -1) * (edge == "z" ? -1 : 1);
				const int targetSignZ = (inputNz > 0.0 ? 1 : -1) * (edge == "x" ? -1 : 1);
				args.targetQuadrant = targetSignX > 0 ? (targetSignZ > 0 ? 1 : 2) : (targetSignZ > 0 ? 4 : 3);
			}
			const int target = args.targetQuadrant;
			if (target < 1 || target > 4)
				ConfigError("\"targetQuadrant\" in " + where + " must be 1 to 4 (the corner: 1 is +x +z, 2 is +x -z, 3 is -x -z, 4 is -x +z)");
			const int signX = BitfsScEndingMetrics::CornerSignX(target);
			const int signZ = BitfsScEndingMetrics::CornerSignZ(target);
			int oscSignX = signX;
			int oscSignZ = signZ;
			if (edge == "z") { args.squishEdgeX = signX; args.squishEdgeZ = 0; oscSignX = -signX; } // the z-aligned edge faces along x
			else if (edge == "x") { args.squishEdgeX = 0; args.squishEdgeZ = signZ; oscSignZ = -signZ; }
			else
				ConfigError("\"targetEdge\" in " + where + " must be \"x\" or \"z\", the axis the squish ledge runs along (uscx, uscz), not \"" + edge + "\"");
			args.oscQuadrant = oscSignX > 0 ? (oscSignZ > 0 ? 1 : 2) : (oscSignZ > 0 ? 4 : 3);
			edge = std::string(args.squishEdgeX + args.squishEdgeZ > 0 ? "+" : "-") + (args.squishEdgeX != 0 ? "x" : "z") + " (the " + edge + "-aligned edge)";
			if (report)
				std::printf("sc-ending: the final run goes from corner %d toward corner %d, the squish edge %s\n", args.oscQuadrant, args.targetQuadrant, edge.c_str());
			// The oscillation solutions end at a crossing, Mario running toward one chord end while
			// the normal, caught up, steps toward the other: their roughTargetAngle is that other end,
			// so his heading is its opposite (the ends differ by a half turn). Measured on the
			// committed run's hand-off: roughTargetAngle -24576, Mario at yaw 6699 toward +x and +z.
			std::optional<double> direction = context.input ? context.input->Metric("roughTargetAngle") : std::nullopt;
			if (direction)
			{
				const int16_t heading = int16_t(int16_t(*direction) + 0x8000);
				const float runX = gSineTable[uint16_t(heading) >> 4];
				const float runZ = gCosineTable[uint16_t(heading) >> 4];
				if (runX * float(args.squishEdgeX) + runZ * float(args.squishEdgeZ) < 0.5f)
					ConfigError("stage \"" + context.stage.name + "\": the input's solutions leave their last crossing heading toward yaw " + std::to_string(int(heading))
						+ ", away from the squish edge " + edge + "; the oscillation stage's last pass must cross with Mario running toward that edge's corner");
			}
		}
		args.bully = BullySlot(a, context, where);
		args.bullySpeed = float(ArgNumber(a, "bullySpeed", context.input, args.bullySpeed, where));
		args.probeFrames = int(ArgNumber(a, "probeFrames", context.input, args.probeFrames, where));
		args.probeWindow = int(ArgNumber(a, "probeWindow", context.input, args.probeWindow, where));
		args.squishMinSpeed = float(ArgNumber(a, "squishMinSpeed", context.input, args.squishMinSpeed, where));
		args.squishMinClearance = float(ArgNumber(a, "squishMinClearance", context.input, args.squishMinClearance, where));
		args.pauseBuffer = ArgBool(a, "pauseBuffer", args.pauseBuffer, where);
		args.landingTargeted = ArgNumber(a, "landingTargeted", context.input, args.landingTargeted, where);
		if (args.landingTargeted < 0.0 || args.landingTargeted > 1.0)
			ConfigError("\"landingTargeted\" in " + where + " must be between 0 and 1, the share of dive recovers steered to a drawn landing spot");
		// A true or false until 2026-12-15: a config from before that day is told what to write.
		if (a.contains("landingBand") && a.at("landingBand").is_boolean())
			ConfigError("\"landingBand\" in " + where + " is a number from 0 to 1 now, the share of dive recovers that must keep the band: write 0 for false, 1 for true");
		args.landingBand = ArgNumber(a, "landingBand", context.input, args.landingBand, where);
		if (args.landingBand < 0.0 || args.landingBand > 1.0)
			ConfigError("\"landingBand\" in " + where + " must be between 0 and 1, the share of dive recovers that must keep the band");
		if (a.contains("moves"))
		{
			const json& moves = RequireObject(a, "moves", where);
			const std::string movesWhere = where + ".moves";
			RejectUnknownKeys(moves, { "dive", "brake", "walkOff", "parallel", "quickturn", "cUp", "wait", "strainBack", "nutStop", "nutLand", "punchCancel", "airDive", "airNutSpot", "fallToCatch", "leaveSlow", "diveSlide", "boost", "crouchSlide", "secondDive", "runOff", "snake" }, movesWhere);
			args.weightDive = ArgNumber(moves, "dive", context.input, args.weightDive, movesWhere);
			args.weightBrake = ArgNumber(moves, "brake", context.input, args.weightBrake, movesWhere);
			args.weightWalkOff = ArgNumber(moves, "walkOff", context.input, args.weightWalkOff, movesWhere);
			args.weightParallel = ArgNumber(moves, "parallel", context.input, args.weightParallel, movesWhere);
			args.weightQuickturn = ArgNumber(moves, "quickturn", context.input, args.weightQuickturn, movesWhere);
			args.weightCUp = ArgNumber(moves, "cUp", context.input, args.weightCUp, movesWhere);
			args.weightWait = ArgNumber(moves, "wait", context.input, args.weightWait, movesWhere);
			args.weightStrainBack = ArgNumber(moves, "strainBack", context.input, args.weightStrainBack, movesWhere);
			args.weightNutStop = ArgNumber(moves, "nutStop", context.input, args.weightNutStop, movesWhere);
			args.weightNutLand = ArgNumber(moves, "nutLand", context.input, args.weightNutLand, movesWhere);
			args.weightPunchCancel = ArgNumber(moves, "punchCancel", context.input, args.weightPunchCancel, movesWhere);
			args.weightAirDive = ArgNumber(moves, "airDive", context.input, args.weightAirDive, movesWhere);
			args.weightAirNutSpot = ArgNumber(moves, "airNutSpot", context.input, args.weightAirNutSpot, movesWhere);
			args.weightFallToCatch = ArgNumber(moves, "fallToCatch", context.input, args.weightFallToCatch, movesWhere);
			args.weightLeaveSlow = ArgNumber(moves, "leaveSlow", context.input, args.weightLeaveSlow, movesWhere);
			args.weightDiveSlide = ArgNumber(moves, "diveSlide", context.input, args.weightDiveSlide, movesWhere);
			args.weightBoost = ArgNumber(moves, "boost", context.input, args.weightBoost, movesWhere);
			args.weightCrouchSlide = ArgNumber(moves, "crouchSlide", context.input, args.weightCrouchSlide, movesWhere);
			args.weightSecondDive = ArgNumber(moves, "secondDive", context.input, args.weightSecondDive, movesWhere);
			args.weightRunOff = ArgNumber(moves, "runOff", context.input, args.weightRunOff, movesWhere);
			args.weightSnake = ArgNumber(moves, "snake", context.input, args.weightSnake, movesWhere);
		}
		if (args.probeFrames < 1 || args.probeWindow < 0)
			ConfigError("\"probeFrames\" in " + where + " must be at least 1 and \"probeWindow\" at least 0");
		try
		{
			BitfsScEndingMetrics::RoughTargetAngle(args.oscQuadrant, args.targetQuadrant);
		}
		catch (const std::runtime_error&)
		{
			ConfigError("\"targetQuadrant\" in " + where + " must name a corner adjacent to \"oscQuadrant\"");
		}
		return args;
	}

	// Whether the stage's resources record Mario's contacts with the track platform: a corner
	// with the platform among its objects does, the game does not (BitfsScEndingArgs,
	// trackPlatformContacts). It is the stage's resources' to say, so it is set where a
	// script runs on them, the search and the pushes worked out after it, and not in
	// ScEndingArgs: a row's push is played on the game with the same stage's arguments.
	bool RecordsTrackPlatformContacts(const StageConfig& stage)
	{
		return stage.OnCorner() && stage.objects.trackPlatform;
	}

	SolutionSet RunScEnding(StageContext& context)
	{
		BitfsScEndingArgs args = ScEndingArgs(context, nullptr, true);
		args.trackPlatformContacts = RecordsTrackPlatformContacts(context.stage);
		Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
		auto input = PipeIn<BitfsScEndingSolution>(context.input);
		auto solutions = Scattershot_BitfsScEnding::ConfigureScattershot(config)
			.ImportResourcePerThread([&](auto threadId) { return context.resources[threadId]; })
			.PipeFrom(input)
			.ConfigureMetricScript(args)
			.Visualize(context.stage.visualize)
			.Run<Scattershot_BitfsScEnding>(args);
		SolutionSet set = ToSet(context, solutions);
		set.setup = SolutionSetup { args.platform, args.oscQuadrant, args.squishEdgeX != 0 ? "z" : "x" }; // a z-aligned edge faces along x
		return set;
	}

	// --- pyramid-osc-approach: the original single-threaded experiment ---------------------------

	class PyramidOscApproach : public TopLevelScript<Sm64Resource>
	{
	public:
		struct Args
		{
			int64_t startFrame = 0;
			int16_t stickYaw = -16384;
			float stickMagnitude = 32;
			float targetXzSum = 0.69f;
			int quadrant = 3;
			bool alwaysBrake = false;
			int16_t roughTargetAngle = 0;
			int maxIdleWait = 1000;
		};

		// What the scripted oscillation built, for the stage's summary line.
		class CustomScriptStatus
		{
		public:
			bool oscillated = false;
			int oscillations = 0;
			float initialXzSum = 0;
			float finalXzSum[2] = { 0, 0 };
			float maxSpeed[2] = { 0, 0 };
			float normal[3] = { 0, 0, 0 };
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		explicit PyramidOscApproach(Args args) : _args(args) {}

		bool validation() override { return true; }

		bool execution() override
		{
			LongLoad(_args.startFrame);

			Camera* camera = *(Camera**)(ReadState("gCamera"));
			MarioState* marioState = *(MarioState**)(ReadState("gMarioState"));
			auto stick = Inputs::GetClosestInputByYawExact(_args.stickYaw, _args.stickMagnitude, camera->yaw);
			AdvanceFrameWrite(Inputs(0, stick.first, stick.second));

			int waited = 0;
			while (marioState->action != ACT_IDLE)
			{
				if (++waited > _args.maxIdleWait)
					return false;
				AdvanceFrameWrite(Inputs(0, 0, 0));
			}

			auto oscillation = Modify<BitFsPyramidOscillation>(_args.targetXzSum, _args.quadrant, _args.alwaysBrake);
			CustomStatus.oscillated = oscillation.asserted;
			CustomStatus.oscillations = int(oscillation.oscillationMinMaxFrames.size());
			CustomStatus.initialXzSum = oscillation.initialXzSum;
			for (int i = 0; i < 2; i++)
			{
				CustomStatus.finalXzSum[i] = oscillation.finalXzSum[i];
				CustomStatus.maxSpeed[i] = oscillation.maxSpeed[i];
			}
			Object* pyramid = marioState->floor != nullptr ? marioState->floor->object : nullptr;
			if (pyramid != nullptr)
			{
				CustomStatus.normal[0] = pyramid->oTiltingPyramidNormalX;
				CustomStatus.normal[1] = pyramid->oTiltingPyramidNormalY;
				CustomStatus.normal[2] = pyramid->oTiltingPyramidNormalZ;
			}
			Modify<BitFsScApproach>(_args.roughTargetAngle, _args.quadrant, _args.targetXzSum, oscillation);
			return true;
		}

		bool assertion() override { return true; }

	private:
		Args _args;
	};

	SolutionSet RunPyramidOscApproach(StageContext& context)
	{
		const std::string where = ArgsWhere(context);
		const json& a = context.stage.args;
		RejectUnknownKeys(a, { "stickYaw", "stickMagnitude", "targetXzSum", "quadrant", "alwaysBrake", "roughTargetAngle", "maxIdleWait" }, where);

		PyramidOscApproach::Args args;
		args.startFrame = context.stage.startFrame;
		args.stickYaw = int16_t(ArgNumber(a, "stickYaw", context.input, args.stickYaw, where));
		args.stickMagnitude = float(ArgNumber(a, "stickMagnitude", context.input, args.stickMagnitude, where));
		args.targetXzSum = float(ArgNumber(a, "targetXzSum", context.input, args.targetXzSum, where));
		args.quadrant = int(ArgNumber(a, "quadrant", context.input, args.quadrant, where));
		args.alwaysBrake = ArgBool(a, "alwaysBrake", args.alwaysBrake, where);
		args.roughTargetAngle = int16_t(ArgNumber(a, "roughTargetAngle", context.input, args.roughTargetAngle, where));
		args.maxIdleWait = int(ArgNumber(a, "maxIdleWait", context.input, args.maxIdleWait, where));

		Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
		M64 m64 = LoadMovie(config);
		auto status = TopLevelScriptBuilder<PyramidOscApproach>::Build(m64).ImportResource(context.resources[0]).Run(args);
		std::printf("pyramid-osc-approach: oscillation %s, %d oscillations, xz sum %.3f at the start, %.3f and %.3f at the two ends, "
			"max speed %.1f and %.1f, normal at the end (%.9g, %.9g, %.9g); %llu frame advances\n",
			status.oscillated ? "asserted" : "not asserted", status.oscillations, status.initialXzSum, status.finalXzSum[0], status.finalXzSum[1],
			status.maxSpeed[0], status.maxSpeed[1], status.normal[0], status.normal[1], status.normal[2], (unsigned long long)status.nFrameAdvances);

		SolutionSet set;
		set.stage = context.stage.name;
		set.type = context.stage.type;
		set.startFrame = context.stage.startFrame;
		if (status.asserted && !status.m64Diff.frames.empty())
			set.solutions.push_back(SolutionRecord { status.m64Diff, {} });
		return set;
	}

	// --- are-fixer: BitFsAreFixer, one rest with the wanted ARE, on the first resource ---------

	class AreFixerRoot : public TopLevelScript<Sm64Resource>
	{
	public:
		class CustomScriptStatus
		{
		public:
			ScriptStatus<BitFsAreFixer> fixer;
		};
		CustomScriptStatus CustomStatus = CustomScriptStatus();

		AreFixerRoot(int64_t startFrame, const BitFsAreFixer::Args& args) : _startFrame(startFrame), _args(args) {}

		bool validation() override { return true; }
		bool execution() override
		{
			LongLoad(_startFrame);
			CustomStatus.fixer = Modify<BitFsAreFixer>(_args);
			return true;
		}
		bool assertion() override { return CustomStatus.fixer.asserted; }

	private:
		int64_t _startFrame;
		BitFsAreFixer::Args _args;
	};

	SolutionSet RunAreFixer(StageContext& context)
	{
		const std::string where = ArgsWhere(context);
		const json& a = context.stage.args;
		RejectUnknownKeys(a,
			{ "targetNx", "targetNz", "tolerance", "minNormal", "maxNormal", "farNormal", "quadrant", "minXzSum", "restX", "restZ", "fineFrames", "sticksPerFrame",
				"verifyPerRound", "maxRounds" },
			where);

		BitFsAreFixer::Args args;
		// The setup's target normal: the stage's own, or the config's top-level one.
		args.targetNx = float(ArgNumberOrTopLevel(a, "targetNx", context.input, context.pipeline.targetNx, where));
		args.targetNz = float(ArgNumberOrTopLevel(a, "targetNz", context.input, context.pipeline.targetNz, where));
		args.tolerance = int(ArgNumber(a, "tolerance", context.input, args.tolerance, where));
		args.minNormal = float(ArgNumber(a, "minNormal", context.input, args.minNormal, where));
		args.maxNormal = float(ArgNumber(a, "maxNormal", context.input, args.maxNormal, where));
		args.farNormal = float(ArgNumber(a, "farNormal", context.input, args.farNormal, where));
		args.quadrant = int(ArgNumber(a, "quadrant", context.input, 0, where)); // 0: the target's corner
		if (args.quadrant < 0 || args.quadrant > 4)
			ConfigError("\"quadrant\" in " + where + " must be 1 to 4 (the corner: 1 is +x +z, 2 is +x -z, 3 is -x -z, 4 is -x +z) or absent for the target's");
		args.minXzSum = float(ArgNumber(a, "minXzSum", context.input, where)); // stated, never derived (the maintainer, 2026-09-23)
		args.restX = float(ArgNumber(a, "restX", context.input, 0.0, where)); // both 0: the corner's diagonal at the tilt floor's radius
		args.restZ = float(ArgNumber(a, "restZ", context.input, 0.0, where));
		args.fineFrames = int(ArgNumber(a, "fineFrames", context.input, args.fineFrames, where));
		args.sticksPerFrame = int(ArgNumber(a, "sticksPerFrame", context.input, args.sticksPerFrame, where));
		args.verifyPerRound = int(ArgNumber(a, "verifyPerRound", context.input, args.verifyPerRound, where));
		args.maxRounds = int(ArgNumber(a, "maxRounds", context.input, args.maxRounds, where));

		Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
		M64 m64 = LoadMovie(config);
		auto status = TopLevelScriptBuilder<AreFixerRoot>::Build(m64).ImportResource(context.resources[0]).Run(context.stage.startFrame, args);
		const ScriptStatus<BitFsAreFixer>& fixer = status.fixer;
		std::printf("are-fixer: %s in %d landing and %d turn rounds; hand-over frame %lld at (%.9g, %.9g), normal (%.9g, %.9g, %.9g), "
			"ARE (%.0f, %.0f), steps (%d, %d), %d frames after the rest at frame %lld, (%.9g, %.9g), normal (%.9g, %.9g), x error %.0f; "
			"way: %d run frames, dive yaw %d, air %s, %d slide frames, of %d ways, walk %d frame(s) at %d; "
			"%llu frame advances, %llu saves, %llu loads\n",
			fixer.solved ? "solved" : "not solved", fixer.rounds, fixer.turnRounds, (long long)fixer.handoverFrame, fixer.handoverPos[0], fixer.handoverPos[2],
			fixer.normal[0], fixer.normal[1], fixer.normal[2], fixer.adjustedRemainderError[0], fixer.adjustedRemainderError[2],
			fixer.incrementFrames[0], fixer.incrementFrames[2], fixer.framesAfterRest, (long long)fixer.restFrame, fixer.restPos[0], fixer.restPos[2],
			fixer.restNormal[0], fixer.restNormal[2], fixer.restErrorX, fixer.runFrames, int(fixer.diveYaw),
			fixer.diveAir == 0 ? "back" : fixer.diveAir == 1 ? "neutral" : "at the yaw", fixer.slideFrames, fixer.ways, fixer.walkFrames, int(fixer.walkYaw),
			(unsigned long long)fixer.nFrameAdvances, (unsigned long long)fixer.nSaves, (unsigned long long)fixer.nLoads);
		if (!fixer.validated)
			std::printf("are-fixer: not run: %s; the least errors the target admits that step reversibly over the range: %d on x, %d on z (-1: none within %d ULPs)\n",
				fixer.refusal != nullptr ? fixer.refusal : "validation refused", fixer.leastError[0], fixer.leastError[2], BitFsAreFixer::MaxLeastError);

		SolutionSet set;
		set.stage = context.stage.name;
		set.type = context.stage.type;
		set.startFrame = context.stage.startFrame;
		if (status.asserted && !status.m64Diff.frames.empty())
			set.solutions.push_back(SolutionRecord { status.m64Diff, Metrics(fixer) });
		return set;
	}

	const std::vector<StageType> g_stageTypes {
		{ "tilt-target", "TiltTargetShot: reach a target pyramid normal (one pass; chain passes through input)", RunTiltTarget },
		{ "are-fixer", "BitFsAreFixer: from a dive onto the platform, a dive recover whose rest sets the x axis of the pyramid's normal to the target's ARE, then a run and turn that set z, handing Mario over running", RunAreFixer },
		{ "dr-oscillations", "Scattershot_BitfsDr once per target oscillation, filtering between oscillations", RunDrOscillations },
		{ "sc-ending", "Scattershot_BitfsScEnding: the ending from the oscillations' last crossing: the final run, the approach (dive recover, slide to the edge or brake), the leave (walk off, parallel, quickturn, C-up, wait) and the squish test", RunScEnding },
		{ "pyramid-osc-approach", "single-threaded BitFsPyramidOscillation + BitFsScApproach from the start frame", RunPyramidOscApproach },
	};
}

const std::vector<StageType>& StageTypes()
{
	return g_stageTypes;
}

const StageType* FindStageType(const std::string& name)
{
	for (const StageType& type : g_stageTypes)
	{
		if (name == type.name)
			return &type;
	}
	return nullptr;
}

SolutionSet RunStage(StageContext& context)
{
	const StageType* type = FindStageType(context.stage.type);
	if (!type)
		ConfigError("stage \"" + context.stage.name + "\": unknown type \"" + context.stage.type + "\"");
	return type->run(context);
}

int16_t FarCrossingAngle(const PipelineConfig& pipeline, int quadrant)
{
	return pipeline.targetEdge
		? Scattershot_BitfsDr::SquishCornerCrossingAngle(quadrant, *pipeline.targetEdge == "x")
		: BitfsDrMetrics::RoughTargetAngleA(quadrant);
}

ImportedCorner ImportCorner(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, std::shared_ptr<const BitfsCornerLevel> level)
{
	Configuration config = pipeline.ScattershotConfiguration(stage);
	M64 m64 = LoadMovie(config);
	auto status = TopLevelScriptBuilder<CornerImport>::Build(m64).ImportResource(&game).Run(stage.ImportFrame(), stage.objects, std::move(level));
	if (!status.asserted)
		throw std::runtime_error("stage \"" + stage.name + "\": the corner could not be imported from the game at frame " + std::to_string(stage.ImportFrame()));
	return ImportedCorner { status.level, *status.state };
}

size_t VerifyOnGame(const StageContext& context, SolutionSet& set)
{
	if (set.solutions.empty())
		return 0;
	Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
	M64 m64 = LoadMovie(config);
	const ReplayProbe::Tree tree(set.solutions, set.startFrame, m64);
	auto onGame = TopLevelScriptBuilder<ReplayProbe>::Build(m64).ImportResource(&context.game).Run(tree);
	auto onCorner = TopLevelScriptBuilder<ReplayProbe>::Build(m64).ImportResource(context.resources[0]).Run(tree);
	if (!onGame.asserted || !onCorner.asserted)
		throw std::runtime_error("stage \"" + context.stage.name + "\": the replay check read " + std::to_string(onGame.read) + " solution(s) on the game and "
			+ std::to_string(onCorner.read) + " on the corner, of " + std::to_string(set.solutions.size()));

	size_t dropped = 0;
	std::vector<SolutionRecord> kept;
	kept.reserve(set.solutions.size());
	for (size_t i = 0; i < set.solutions.size(); i++)
	{
		const ReplayProbe::Probe& g = onGame.probes[i];
		const ReplayProbe::Probe& c = onCorner.probes[i];
		if (g == c)
		{
			kept.push_back(std::move(set.solutions[i]));
			continue;
		}
		dropped++;
		std::printf("    solution %zu differs on the game at frame %lld: the corner has Mario at (%g, %g, %g), speed %g, action 0x%X, facing %d, the normal (%g, %g, %g); "
					"the game has (%g, %g, %g), speed %g, action 0x%X, facing %d, (%g, %g, %g)\n",
			i, (long long)g.frame, c.pos[0], c.pos[1], c.pos[2], c.forwardVel, c.action, c.faceYaw, c.normal[0], c.normal[1], c.normal[2],
			g.pos[0], g.pos[1], g.pos[2], g.forwardVel, g.action, g.faceYaw, g.normal[0], g.normal[1], g.normal[2]);
	}
	set.solutions = std::move(kept);
	return dropped;
}

void WorkOutPushes(const StageContext& context, SolutionSet& set)
{
	if (set.solutions.empty() || context.resources.empty())
		return;
	BitfsScEndingArgs args = ScEndingArgs(context, nullptr, false); // the search's own
	args.trackPlatformContacts = RecordsTrackPlatformContacts(context.stage);
	const auto start = std::chrono::steady_clock::now();

	// The solutions split among the stage's resources, taking them in turn, each resource's
	// replayed by a thread of its own, as in the search.
	const size_t threads = std::min(context.resources.size(), set.solutions.size());
	std::vector<std::vector<const M64Diff*>> diffs(threads);
	for (size_t i = 0; i < set.solutions.size(); i++)
		diffs[i % threads].push_back(&set.solutions[i].m64Diff);
	std::vector<std::vector<ExportPushes::Solution>> found(threads);
	std::vector<std::exception_ptr> failures(threads);
	const Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
	{
		std::vector<std::thread> workers;
		workers.reserve(threads);
		for (size_t t = 0; t < threads; t++)
		{
			workers.emplace_back([&, t]()
				{
					try
					{
						M64 m64 = LoadMovie(config); // each thread its own, as each of the search's has
						auto status = TopLevelScriptBuilder<ExportPushes>::Build(m64).ImportResource(context.resources[t]).ConfigureMetricScript(args).Run(set.startFrame, diffs[t]);
						if (!status.asserted)
							throw std::runtime_error("the pushes were read for " + std::to_string(status.solutions.size()) + " of " + std::to_string(diffs[t].size()) + " solution(s)");
						found[t] = std::move(status.solutions);
					}
					catch (...)
					{
						failures[t] = std::current_exception();
					}
				});
		}
		for (std::thread& worker : workers)
			worker.join();
	}
	for (const std::exception_ptr& failure : failures)
	{
		if (failure)
			std::rethrow_exception(failure);
	}

	// Each squish as the replay cancels it, against the search's record: on the frame the
	// search found it, with the pyramid not Mario's platform, the first push that cancels it
	// the search's, and Mario's speed and height after that push the search's, bit for bit;
	// and, where the resources record it, whether Mario has touched the track platform by
	// the end of that push's frame. The replay plays the kind of resource the search ran on,
	// so a squish it cancels another way is a desync, which stops the run (AGENTS.md, hard
	// rule 1).
	size_t pushes = 0;
	size_t played = 0;
	size_t shared = 0; // pushes of a squish that fell on the number another push of it has
	size_t touched = 0;           // squish cancels in which Mario touched the track platform
	size_t touchedByPushOnly = 0; // of those, the ones that touch it only on the squish's frame, under a push other than the search's
	for (size_t i = 0; i < set.solutions.size(); i++)
	{
		SolutionRecord& record = set.solutions[i];
		const ExportPushes::Solution& solution = found[i % threads][i / threads];
		const auto metric = [&](const char* name)
		{
			auto it = record.metrics.find(name);
			return it != record.metrics.end() ? it->second : std::numeric_limits<double>::quiet_NaN();
		};
		const auto same = [](float replayed, double recorded) { return std::bit_cast<uint32_t>(replayed) == std::bit_cast<uint32_t>(float(recorded)); };
		// Whether Mario has touched the track platform by the end of a push's frame, the
		// squish's own: the resource's record after it, which holds every frame before it too.
		const auto touches = [](const BitfsScEndingPushes::Push& push) { return push.trackPlatformContact >= BitFsTrackPlatformContactFrom; };
		char problem[320] = "";
		if (double(solution.frame) != metric("squishFrame"))
			std::snprintf(problem, sizeof(problem), "its inputs end at frame %lld, and it records its squish from frame %.17g", (long long)solution.frame, metric("squishFrame"));
		else if (solution.onPlatform)
			std::snprintf(problem, sizeof(problem), "the pyramid is Mario's platform on the frame before the squish");
		else if (double(solution.firstCancel) != metric("probeIndex"))
			std::snprintf(problem, sizeof(problem), "the first push that cancels the squish is placement %d of %d in the replay, and %.17g in the search",
				solution.firstCancel, solution.placementsPlayed, metric("probeIndex"));
		else if (!same(solution.cancels.front().speed, metric("probeSpeed")) || !same(solution.cancels.front().height, metric("probeHeight")))
			std::snprintf(problem, sizeof(problem), "after the first push that cancels the squish the replay has Mario at speed %.9g and height %.9g, the search at %.9g and %.9g",
				double(solution.cancels.front().speed), double(solution.cancels.front().height), metric("probeSpeed"), metric("probeHeight"));
		else if (args.trackPlatformContacts && double(touches(solution.cancels.front())) != metric("trackPlatformContact"))
			std::snprintf(problem, sizeof(problem), "up to the first push that cancels the squish Mario's last contact with the track platform is at its index %d in the replay, and the search recorded %s",
				int(solution.cancels.front().trackPlatformContact), metric("trackPlatformContact") != 0.0 ? "a contact" : "none");
		if (problem[0] != '\0')
			throw std::runtime_error("stage \"" + context.stage.name + "\": solution " + std::to_string(i) + " plays another way in the replay than in the search, a desync: " + problem);

		std::vector<int32_t> numbers;
		numbers.reserve(solution.cancels.size());
		float shortest = solution.cancels.front().distance;
		float longest = shortest;
		bool pushTouches = false;
		for (const BitfsScEndingPushes::Push& push : solution.cancels)
		{
			numbers.push_back(push.number);
			shortest = std::min(shortest, push.distance);
			longest = std::max(longest, push.distance);
			pushTouches = pushTouches || touches(push);
		}
		// The search knows the squish's frame only under its first push. Mario touching the
		// track platform on that frame under any other push the row lists counts as well, so
		// that a row without a contact has none under any of its pushes.
		if (args.trackPlatformContacts && pushTouches && metric("trackPlatformContact") == 0.0)
		{
			record.metrics["trackPlatformContact"] = 1.0;
			touchedByPushOnly++;
		}
		touched += args.trackPlatformContacts && metric("trackPlatformContact") != 0.0;
		std::sort(numbers.begin(), numbers.end());
		const size_t before = numbers.size();
		numbers.erase(std::unique(numbers.begin(), numbers.end()), numbers.end());
		shared += before - numbers.size();
		pushes += numbers.size();
		played += size_t(solution.placementsPlayed);
		record.metrics["pushCount"] = double(numbers.size());
		record.metrics["pushShortest"] = shortest;
		record.metrics["pushLongest"] = longest;
		record.metrics["placementsPlayed"] = solution.placementsPlayed;
		record.pushes = std::move(numbers);
	}

	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
	const size_t count = set.solutions.size();
	std::printf("    bully pushes: %zu squish cancel(s), %zu push(es) that cancel them (%.1f each) of %zu placements played (%.1f each), in %.1f s on %zu thread(s)\n",
		count, pushes, double(pushes) / double(count), played, double(played) / double(count), seconds, threads);
	if (shared > 0)
		std::printf("    %zu push(es) fell on the number of another push of the same squish, and are listed once\n", shared);
	if (args.trackPlatformContacts)
		std::printf("    track platform: Mario touches it in %zu of the %zu squish cancel(s), in %zu of them only on the squish's frame, under a push other than the search's\n",
			touched, count, touchedByPushOnly);
}

std::vector<BitfsScEndingPushes::Push> RowPushes(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, const fs::path& movie, const SolutionSet& row, const SolutionSet* input)
{
	if (stage.type != "sc-ending")
		ConfigError("a push is a squish cancel's, and stage \"" + stage.name + "\" is a " + stage.type + " stage");
	if (row.solutions.size() != 1 || row.startFrame < 0 || !row.setup)
		throw std::runtime_error("a row's file holds one solution, the frame its inputs start at (\"startFrame\") and its setup");
	std::vector<Sm64Resource*> none;
	const StageContext context { pipeline, stage, none, game, input };
	const BitfsScEndingArgs args = ScEndingArgs(context, &*row.setup, false);

	M64 m64(movie);
	if (!m64.load())
		throw std::runtime_error("cannot load movie " + movie.string());
	const std::vector<const M64Diff*> diffs { &row.solutions[0].m64Diff };
	auto status = TopLevelScriptBuilder<ExportPushes>::Build(m64).ImportResource(&game).ConfigureMetricScript(args).Run(row.startFrame, diffs);
	if (!status.asserted)
		throw std::runtime_error("the row's pushes could not be read");
	return status.solutions[0].cancels;
}

std::vector<std::string> ExportRowMovie(LibSm64& game, const fs::path& movie, const SolutionSet& row, const fs::path& out)
{
	if (row.solutions.size() != 1)
		throw std::runtime_error("a row's file holds one solution, not " + std::to_string(row.solutions.size()));
	if (row.startFrame < 0)
		throw std::runtime_error("a row's file needs the frame its inputs start at (\"startFrame\")");
	const int pyramid = row.setup ? row.setup->pyramid : 84;
	bool isPyramid = false;
	for (const ExpectedObject& object : BitFsExpectedObjects)
		isPyramid = isPyramid || (object.slot == pyramid && std::string_view(object.behavior) == "bhvBitfsTiltingInvertedPyramid");
	if (!isPyramid)
		throw std::runtime_error("a row's pyramid must be the slot of a tilting pyramid (BitFsObjects.hpp: 84 or 83), not " + std::to_string(pyramid));

	M64 m64(movie);
	if (!m64.load())
		throw std::runtime_error("cannot load movie " + movie.string());
	return TopLevelScriptBuilder<ExportRow>::Build(m64).ImportResource(&game).Run(row.startFrame, row.solutions[0], pyramid, out).problems;
}

std::vector<std::string> ExportSolutionMovie(LibSm64& game, const fs::path& movie, const SolutionSet& set, size_t ordinal, const fs::path& out)
{
	if (ordinal >= set.solutions.size())
		return { "the stage kept " + std::to_string(set.solutions.size()) + " solution(s), so it has no solution " + std::to_string(ordinal) };
	SolutionSet row;
	row.stage = set.stage;
	row.type = set.type;
	row.startFrame = set.startFrame;
	row.setup = set.setup;
	row.solutions.push_back(set.solutions[ordinal]);
	return ExportRowMovie(game, movie, row, out);
}
