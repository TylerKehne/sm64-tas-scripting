// bitfs-turn: runs the BitFS squish-cancel pipeline described by config.json, all stages in
// order, from a chosen stage on, or a single one (ROADMAP 1.4). See README.md
// ("Configuration") for the file format and Stages.cpp for what each stage type does.
//
//   bitfs-turn [--config <file>] [--stage <name>] [--start <stage[:n]>] [--list] [--dry-run] [--test [doctest args]]
//   bitfs-turn [--config <file>] --export-row <file> --out <m64> [--movie <m64>] [--stage <name> --push <n>]
//   bitfs-turn [--config <file>] --stage <name> --export-solution <n> --out <m64>
//
// Without --config the file is config.json next to the executable. Every stage writes its
// solutions to <outputDirectory>/solutions/<stage>.json, and beside them the run's manifest,
// <stage>.run.json: what the solutions database needs to publish the run (docs/solutions-
// database.md, "Publishing"). An ending stage's solutions carry the bully pushes that cancel
// each squish, worked out after the search on the stage's own resources (WorkOutPushes,
// Stages.hpp). A stage run alone, or the first stage of a run started later ("start" in the config, or --start),
// reads its input from the file its input stage wrote last time. --test runs the
// executable's own optional tests on the config's game (Tests.cpp) and hands the arguments
// after it to doctest. --export-row makes a squish cancel's movie from its row in the
// database, and --export-solution by a rerun of its stage (scripts/sc_db.py m64); --push
// then prints one of the row's pushes, played on the game. A run says whether this is the
// official build, which CI makes and which alone publishes, or a local one (README.md, "The
// official build"). When the config names scripts/sc_db.py as "publish", the official build
// publishes each ending stage's run as soon as the stage ends (README.md, "Publishing from
// the pipeline").
//
// With an enabled "sweep" in the config (README.md, "Sweeps"), bitfs-turn with no stage
// option makes the sweep: a run of the whole pipeline for each tilt the sweep asks for, one
// after another. Each run is bitfs-turn started again on a config of the run's own, in the
// run's own folder under <outputDirectory>/sweeps/<sweep>/, with what it prints in its log
// there (RunSweep below; Sweep.hpp works out the runs and their configs).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include <BitFsObjects.hpp>
#include <BitfsCorner.hpp>
#include <LibSm64.hpp>
#include <Sm64ActionNames.hpp>
#include <VerifyLayout.hpp>

#include "PipelineConfig.hpp"
#include "ProcessCycles.hpp"
#include "SelfPath.hpp"
#include "Sha256.hpp"
#include "SolutionSet.hpp"
#include "StageArgs.hpp"
#include "Stages.hpp"
#include "Sweep.hpp"
#include "Tests.hpp"

#if !defined(_WIN32)
#include <sys/wait.h> // the exit code of a sweep's run (RunLogged)
#endif

using nlohmann::json;
namespace fs = std::filesystem;

namespace
{
	struct Options
	{
		fs::path config;
		std::string stage;
		std::string start; // "<stage>" or "<stage>:<n>"; overrides the config's "start"
		bool list = false;
		bool dryRun = false;
		bool help = false;
		bool test = false;
		int testArguments = 0; // index of the first argument after --test
		fs::path exportRow;    // --export-row: a row's file, with --out and optionally --movie
		fs::path out;
		fs::path movie;
		std::optional<size_t> exportSolution; // --export-solution: the solution's number in its stage's file, with --stage and --out
		std::optional<int32_t> push;          // --push: a push's number in the table of pushes, with --export-row and --stage
	};

	// The commit and the branch CI built this binary from, the official build's; empty in a
	// local build (CMakeLists.txt).
	constexpr std::string_view BuildCommit = TASFW_COMMIT;
	constexpr std::string_view BuildBranch = TASFW_BRANCH;

	void PrintBuild()
	{
		if constexpr (BuildCommit.empty())
			std::printf("build: a local build; scripts/sc_db.py publish refuses its runs and takes the official build's (README.md, \"The official build\")\n");
		else
			std::printf("build: the official build of commit %.*s on %.*s\n", int(BuildCommit.size()), BuildCommit.data(), int(BuildBranch.size()), BuildBranch.data());
	}

	void PrintUsage()
	{
		std::printf(
			"usage: bitfs-turn [--config <file>] [--stage <name>] [--start <stage[:n]>] [--list] [--dry-run] [--test [doctest args]]\n"
			"       bitfs-turn [--config <file>] --export-row <file> --out <m64> [--movie <m64>] [--stage <name> --push <n>]\n"
			"       bitfs-turn [--config <file>] --stage <name> --export-solution <n> --out <m64>\n"
			"  --config <file>  pipeline config (default: config.json next to the executable)\n"
			"  --stage <name>   run only this stage, reading its input from the solutions file\n"
			"                   its input stage wrote earlier\n"
			"  --start <stage[:n]>  run every stage from this one on, its input from that file;\n"
			"                   <stage>:<n> starts the dr stage at oscillation n, from the roots\n"
			"                   its pass n-1 wrote (solutions/<stage>.oscillation<n-1>.json)\n"
			"  --list           print the stage types and the configured stages, then exit\n"
			"  --dry-run        resolve paths, check the files exist, load one DLL and print its\n"
			"                   layout report, then exit without searching\n"
			"  --test           run the executable's own optional tests on the config's game;\n"
			"                   everything after it goes to doctest (e.g. -tc=*are-fixer*)\n"
			"  --export-row <file>  a squish cancel's row back to its movie: the one solution in\n"
			"                   <file> played on the game from its start frame, the state at its\n"
			"                   end compared bit for bit with the one it records, and the movie\n"
			"                   written to --out <m64> when they are the same; --movie <m64> is the\n"
			"                   source movie (default: the config's). scripts/sc_db.py m64 runs it\n"
			"  --push <n>       with --export-row and --stage, the ending stage the row comes from:\n"
			"                   once the movie is written, every placement of the bully is played\n"
			"                   on the row's last frame, as the stage's export does, and the push\n"
			"                   numbered <n> in the table of pushes is printed: where the bully\n"
			"                   was and Mario a frame later. An error when push <n> does not\n"
			"                   cancel the row's squish (scripts/sc_db.py m64 --push runs it)\n"
			"  --export-solution <n>  with --stage, an ending stage whose search is deterministic:\n"
			"                   the stage runs as --stage runs it, then its solution <n> (from 0, in\n"
			"                   the order of its solutions file) is played on the game, checked as\n"
			"                   --export-row checks a row, and written to --out <m64>; a rerun of a\n"
			"                   published run (scripts/sc_db.py m64)\n"
			"  A config whose \"sweep\" is enabled makes a sweep when no stage option is given: a\n"
			"  run of the whole pipeline for each tilt the sweep asks for, each in a folder of its\n"
			"  own under <outputDirectory>/sweeps/, with its own config and log. --list and\n"
			"  --dry-run print the sweep's runs and make none (README.md, \"Sweeps\")\n");
	}

	bool ParseOptions(int argc, char** argv, Options& options)
	{
		for (int i = 1; i < argc; i++)
		{
			std::string arg = argv[i];
			auto value = [&]() -> const char*
			{
				if (i + 1 >= argc)
					return nullptr;
				return argv[++i];
			};

			if (arg == "--config")
			{
				const char* v = value();
				if (!v)
					return false;
				options.config = v;
			}
			else if (arg == "--stage")
			{
				const char* v = value();
				if (!v)
					return false;
				options.stage = v;
			}
			else if (arg == "--start")
			{
				const char* v = value();
				if (!v)
					return false;
				options.start = v;
			}
			else if (arg == "--export-row" || arg == "--out" || arg == "--movie")
			{
				const char* v = value();
				if (!v)
					return false;
				(arg == "--export-row" ? options.exportRow : arg == "--out" ? options.out : options.movie) = v;
			}
			else if (arg == "--export-solution")
			{
				const char* v = value();
				if (!v || !*v || std::string_view(v).size() > 9 || std::string_view(v).find_first_not_of("0123456789") != std::string_view::npos)
					return false;
				options.exportSolution = size_t(std::stoull(v));
			}
			else if (arg == "--push")
			{
				const char* v = value();
				if (!v || !*v || std::string_view(v).size() > 9 || std::string_view(v).find_first_not_of("0123456789") != std::string_view::npos)
					return false;
				options.push = int32_t(std::stol(v));
			}
			else if (arg == "--list")
				options.list = true;
			else if (arg == "--dry-run")
				options.dryRun = true;
			else if (arg == "--help" || arg == "-h")
				options.help = true;
			else if (arg == "--test")
			{
				options.test = true;
				options.testArguments = i + 1;
				break;
			}
			else
				return false;
		}
		if (options.push && options.exportRow.empty())
			return false; // a push is played on a row
		return !(options.exportSolution && !options.exportRow.empty()); // two ways to a movie, one at a time
	}

	void CheckInputsExist(const PipelineConfig& pipeline)
	{
		if (!fs::exists(pipeline.m64))
			ConfigError("movie not found: " + pipeline.m64.string());
		for (const StageConfig& stage : pipeline.stages)
		{
			if (stage.m64 && !fs::exists(*stage.m64))
				ConfigError("movie not found: " + stage.m64->string() + " (stage \"" + stage.name + "\")");
			if (!FindStageType(stage.type))
				ConfigError("stage \"" + stage.name + "\": unknown type \"" + stage.type + "\" (see --list)");
		}
		for (const fs::path& dll : pipeline.DllPaths())
		{
			if (!fs::exists(dll))
				ConfigError("DLL not found: " + dll.string() + " (one copy per thread; docs/libsm64.md)");
		}
	}

	struct ResourceCounters
	{
		// The resources' own counters (ResourceWork, tasfw/Resource.hpp) summed over threads;
		// its two maxima are the largest any thread reached.
		ResourceWork work;
		// Dirty save mode only (docs/libsm64.md, "Savestates"): first-write faults summed over
		// threads, and the largest dirty set and baseline index any thread reached, which say
		// what a save or load was copying by the end of the stage.
		bool dirty = false;
		unsigned long long faults = 0;
		size_t dirtyPagesMax = 0;
		int baselinesMax = 0;

		ResourceCounters operator-(const ResourceCounters& other) const
		{
			ResourceCounters d = *this;
			d.work = work - other.work;
			d.faults -= other.faults;
			return d;
		}
	};

	ResourceCounters CountResourceWork(const std::vector<Sm64Resource*>& resources)
	{
		ResourceCounters total;
		for (const Sm64Resource* resource : resources)
		{
			const ResourceWork& w = resource->work;
			total.work.frameAdvances += w.frameAdvances;
			total.work.saves += w.saves;
			total.work.loads += w.loads;
			total.work.advanceCycles += w.advanceCycles;
			total.work.saveCycles += w.saveCycles;
			total.work.loadCycles += w.loadCycles;
			total.work.poolReuses += w.poolReuses;
			total.work.evictions += w.evictions;
			total.work.slotsLiveMax = std::max(total.work.slotsLiveMax, w.slotsLiveMax);
			total.work.slotBytesMax = std::max(total.work.slotBytesMax, w.slotBytesMax);
			const LibSm64* game = dynamic_cast<const LibSm64*>(resource); // the dirty pages are the game's; once per stage, not a hot path
			if (const LibSm64DirtyPages* d = game ? game->dirtyPages() : nullptr)
			{
				total.dirty = true;
				total.faults += d->faults;
				total.dirtyPagesMax = std::max(total.dirtyPagesMax, d->WrittenCount());
				total.baselinesMax = std::max(total.baselinesMax, d->baseline);
			}
		}
		return total;
	}

	// The game: `count` DLL copies. `cornerThreads` is how many corners a stage on the corner
	// will build beside them, each taking its own limit from the same budget.
	std::vector<LibSm64> BuildResources(const PipelineConfig& pipeline, int count, int cornerThreads)
	{
		// The process cap on savestate memory is the config's total, and the threads' resources
		// share it equally, less what the corners take.
		int64_t cap = pipeline.savestateBudgetMB * 1024 * 1024;
		int64_t corners = int64_t(cornerThreads) * BitfsCorner::SavestateBudgetBytes;
		int64_t share = (cap - corners) / pipeline.threads;
		if (share <= 0)
			ConfigError("\"savestateBudgetMB\" " + std::to_string(pipeline.savestateBudgetMB) + " leaves no savestate memory per thread for "
				+ std::to_string(pipeline.threads) + " thread(s)" + (cornerThreads > 0 ? " beyond the " + std::to_string(BitfsCorner::SavestateBudgetBytes / (1024 * 1024)) + " MB each corner takes" : ""));
		SlotBudget::Set(cap);

		std::vector<fs::path> paths = pipeline.DllPaths();
		std::vector<LibSm64> resources;
		resources.reserve(size_t(count));
		for (int i = 0; i < count; i++)
		{
			LibSm64Config config;
			config.dllPath = paths[size_t(i)];
			config.saveMode = pipeline.saveMode;
			config.savestateBudgetBytes = share;
			// A DLL is the game its name says (sm64_jp, sm64_us); one whose name says nothing is
			// taken for the movie's game, which is what {version} in dllPattern resolves to anyway.
			// VerifyGame then checks the movie against it, so a literal pattern naming the other
			// game fails before any stage.
			if (!LibSm64::VersionFromPath(config.dllPath, config.countryCode))
				config.countryCode = pipeline.countryCode;
			resources.emplace_back(config);
			resources.back().useCostModel = pipeline.costModel;
		}
		return resources;
	}

	// The game the DLL runs must be what the copied structs and the scripts describe (ROADMAP
	// 1.1, 2.4): VerifyLayout at the stage's start frame, on one resource, before any stage
	// runs. Every DLL copy is the same file, so one check covers every thread. Prints the
	// report; false on a failed check.
	bool VerifyGame(LibSm64& resource, const PipelineConfig& pipeline, const StageConfig& stage)
	{
		fs::path moviePath = stage.m64.value_or(pipeline.m64);
		M64 m64(moviePath);
		if (m64.load() != 1)
			throw std::runtime_error("could not load movie " + moviePath.string());
		std::string mismatch = resource.CheckMovie(m64); // a stage's own movie may name another game than the pipeline's
		if (!mismatch.empty())
		{
			std::fprintf(stderr, "error: %s\n", mismatch.c_str());
			return false;
		}
		auto status = TopLevelScriptBuilder<VerifyLayout>::Build(m64).ImportResource(&resource).Run(stage.startFrame, BitFsExpectedObjects);
		std::printf("layout checks at frame %lld (stage \"%s\", %s):\n", (long long)stage.startFrame, stage.name.c_str(),
			pipeline.DllPaths()[0].filename().string().c_str());
		for (const std::string& line : status.lines)
			std::printf("  %s\n", line.c_str());
		if (status.failures > 0)
		{
			std::fprintf(stderr, "error: %d layout check(s) failed: either the struct headers in tasfw-core/inc/sm64 do not match this DLL"
				" build, or an object the scripts address by gObjectPool slot is not where they expect it (docs/libsm64.md)\n", status.failures);
			return false;
		}
		return true;
	}

	// The stage a full run begins at: the config's "start" (or --start), else the first.
	const StageConfig& StartStage(const PipelineConfig& pipeline)
	{
		if (pipeline.startStage)
			return *pipeline.FindStage(*pipeline.startStage); // SetStart checked it exists
		return pipeline.stages.front();
	}

	// The stages a run executes, in order: the one --stage names, else from the start stage
	// to the last.
	std::vector<const StageConfig*> StagesToRun(const PipelineConfig& pipeline, const std::string& stageOption)
	{
		std::vector<const StageConfig*> stages;
		if (!stageOption.empty())
		{
			const StageConfig* stage = pipeline.FindStage(stageOption);
			if (!stage)
				ConfigError("no stage named \"" + stageOption + "\" (see --list)");
			stages.push_back(stage);
			return stages;
		}
		bool started = !pipeline.startStage;
		for (const StageConfig& stage : pipeline.stages)
		{
			if (!started && stage.name != *pipeline.startStage)
				continue;
			started = true;
			stages.push_back(&stage);
		}
		return stages;
	}

	std::string ObjectNames(const BitfsCornerObjects& objects)
	{
		std::string names;
		for (const char* name : { objects.pyramid ? "pyramid" : "", objects.otherPyramid ? "otherPyramid" : "", objects.trackPlatform ? "trackPlatform" : "", objects.bully ? "bully" : "" })
			if (*name)
				names += (names.empty() ? "" : ", ") + std::string(name);
		return names.empty() ? "Mario alone" : names;
	}

	// A start needs its cache: the start stage's input file, or the pass file before the
	// pass asked for. Said before any DLL loads, the dry run included.
	void CheckStartCache(const PipelineConfig& pipeline)
	{
		if (!pipeline.startStage)
			return;
		const StageConfig& stage = StartStage(pipeline);
		if (pipeline.startPass > 0)
		{
			fs::path file = pipeline.PassFile(stage.name, pipeline.startPass - 1);
			if (!fs::exists(file))
				ConfigError("\"start\" asks stage \"" + stage.name + "\" to begin at oscillation " + std::to_string(pipeline.startPass)
					+ " but " + file.string() + " does not exist; run the stage from an earlier oscillation first");
		}
		else if (stage.input)
		{
			fs::path file = pipeline.SolutionsFile(*stage.input);
			if (!fs::exists(file))
				ConfigError("\"start\" asks for stage \"" + stage.name + "\" but its input " + file.string() + " does not exist; run \"" + *stage.input + "\" first");
		}
	}

	// --- the run manifest (docs/solutions-database.md, "Publishing" and "A run") ---------------

	// What every stage's manifest shares, worked out once a run: the config as the run read
	// it, and the executable and the game's DLL by their hashes.
	struct RunFiles
	{
		fs::path config;
		std::string configText;
		std::string configSha256;
		std::string exeSha256;
		fs::path dll;
		std::string dllSha256;
		std::string game;
	};

	std::string ReadFileText(const fs::path& file)
	{
		std::ifstream stream(file, std::ios::binary);
		if (!stream)
			throw std::runtime_error("cannot read " + file.string());
		return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
	}

	// The time now, UTC, as 2026-12-03T22:40:12Z.
	std::string UtcNow()
	{
		const auto now = std::chrono::system_clock::now();
		const auto day = std::chrono::floor<std::chrono::days>(now);
		const std::chrono::year_month_day date { day };
		const std::chrono::hh_mm_ss time { std::chrono::floor<std::chrono::seconds>(now - day) };
		char text[64];
		std::snprintf(text, sizeof(text), "%04d-%02u-%02uT%02d:%02d:%02dZ", int(date.year()), unsigned(date.month()), unsigned(date.day()),
			int(time.hours().count()), int(time.minutes().count()), int(time.seconds().count()));
		return text;
	}

	// <outputDirectory>/solutions/<stage>.run.json, beside the stage's solutions file.
	fs::path ManifestFile(const PipelineConfig& pipeline, const std::string& stageName)
	{
		return pipeline.SolutionsFile(stageName).replace_extension(".run.json");
	}

	// The least axis difference at a crossing, "minCrossingAxisDiff", that a stage's
	// solutions come from, for its run manifest and through that the solutions database's
	// runs table: an oscillation stage's own, and for another stage its input's when the
	// input is an oscillation stage, as the ending's is (the stage whose crossings are the
	// ending's hand-overs). 0 where the stage has no such setting, which is how the stage
	// reads it; null where no oscillation stage made the solutions.
	json CrossingAxisDiff(const PipelineConfig& pipeline, const StageConfig& stage)
	{
		const StageConfig* oscillations = stage.type == "dr-oscillations" ? &stage : stage.input ? pipeline.FindStage(*stage.input) : nullptr;
		if (!oscillations || oscillations->type != "dr-oscillations")
			return nullptr;
		const json specs = oscillations->args.value("normalSpecs", json::object());
		if (!specs.contains("minCrossingAxisDiff"))
			return 0.0;
		const json& diff = specs.at("minCrossingAxisDiff");
		return diff.is_number() ? diff : json(nullptr);
	}

	// An ending stage's run to the solutions database, when the stage has ended and the config
	// names scripts/sc_db.py as "publish" (README.md, "Publishing from the pipeline"). Only the
	// official build's runs are published, so a local build says why it skips. sc_db.py
	// publish runs as a person would run it, with --yes, and with nothing on its input, so it
	// never waits for an answer; it exits 0 only when the run is in the store. A run it did
	// not publish keeps its solutions and can be published by hand. Once a run is in the
	// store, sc_db.py removes the stage's solutions file, which the store then has all of
	// (docs/solutions-database.md, "No second copy of a published run"); the run manifest
	// stays.
	// How a run says whether its ending was published. A sweep reads these two from the
	// output of each of its runs, for its table of results (RunSweep).
	constexpr std::string_view Published = "publish: the run is in the solutions database";
	constexpr std::string_view NotPublished = "publish: not published";

	void PublishRun(const PipelineConfig& pipeline, const fs::path& manifest, size_t count)
	{
		const int notPublished = int(NotPublished.size());
		if constexpr (BuildCommit.empty())
			std::printf("    %.*s, since scripts/sc_db.py publish takes only the official build's runs (README.md, \"The official build\")\n", notPublished, NotPublished.data());
		else
		{
			const fs::path& script = *pipeline.publish;
			if (count == 0)
			{
				std::printf("    publish: nothing to publish, the stage kept no squish cancel\n");
				return;
			}
			if (!fs::exists(script))
			{
				std::printf("    %.*s: %s, the config's \"publish\", does not exist\n", notPublished, NotPublished.data(), script.string().c_str());
				return;
			}
			// The Python's name, the shell's quotes and its null device are the one platform
			// difference here.
#if defined(_WIN32)
			const std::string python = "python", quote = "\"", noInput = "<NUL";
#else
			const std::string python = "python3", quote = "'", noInput = "</dev/null";
#endif
			const std::string byHand = python + " " + quote + script.string() + quote + " publish " + quote + manifest.string() + quote;
			const std::string command = byHand + " --yes " + noInput;
			std::printf("    publish: %s\n", command.c_str());
			std::fflush(stdout); // sc_db.py writes to the same console or file
			if (std::system(command.c_str()) == 0)
				std::printf("    %.*s\n", int(Published.size()), Published.data());
			else
				std::printf("    %.*s; sc_db.py says why above. To publish it by hand: %s\n", notPublished, NotPublished.data(), byHand.c_str());
		}
	}

	void ListStages(const PipelineConfig& pipeline)
	{
		std::printf("stage types:\n");
		for (const StageType& type : StageTypes())
			std::printf("  %-22s %s\n", type.name, type.description);

		std::printf("\nconfigured stages:\n");
		for (const StageConfig& stage : pipeline.stages)
		{
			std::printf("  %-22s %-22s frame %lld%s%s\n", stage.name.c_str(), stage.type.c_str(), (long long)stage.startFrame,
				stage.input ? ("  input " + *stage.input).c_str() : "",
				stage.m64 ? ("  m64 " + stage.m64->filename().string()).c_str() : "");
		}
	}

	// --push: every placement played on the row's last frame, as the ending stage's export
	// plays them (RowPushes, Stages.hpp), and the push numbered `number` printed: where the
	// bully was written, and Mario after the push. An error when it does not cancel the squish.
	int PrintPush(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, const SolutionSet* input, const SolutionSet& row, int32_t number)
	{
		const std::vector<BitfsScEndingPushes::Push> pushes = RowPushes(game, pipeline, stage, pipeline.m64, row, input);
		for (const BitfsScEndingPushes::Push& push : pushes)
		{
			if (push.number != number)
				continue;
			std::printf("push %d: %.3f units (step %d of the 26 distances), the angle of collision %d (HAU %u)\n", int(push.number), double(push.distance), push.step,
				int(push.angle), unsigned(uint16_t(push.angle) >> 4));
			std::printf("  the bully written at (%g, %g, %g)\n", double(push.bullyX), double(push.bullyY), double(push.bullyZ));
			std::printf("  Mario after the push: %s, speed %g, %g above the lava, facing %d\n", Sm64ActionName(push.action), double(push.speed),
				double(push.height - BitfsScEndingMetrics::LavaHeight), int(push.faceYaw));
			return 0;
		}
		std::string numbers;
		for (const BitfsScEndingPushes::Push& push : pushes)
			numbers += (numbers.empty() ? "" : ", ") + std::to_string(push.number);
		std::fprintf(stderr, "error: push %d does not cancel the row's squish on the game; the %zu push(es) that do: %s\n", int(number), pushes.size(),
			numbers.empty() ? "none" : numbers.c_str());
		return 1;
	}

	// --export-row (docs/solutions-database.md, "Getting a row's movie"): the game is the
	// config's DLL for the game the movie is for, the movie the config's unless --movie names
	// one. With --push, one of the row's pushes is then played and printed.
	int RunExportRow(const Options& options)
	{
		if (options.out.empty())
			ConfigError("--export-row needs --out <m64>, the file the movie is written to");
		PipelineConfig pipeline = PipelineConfig::Load(options.config);
		const StageConfig* pushStage = nullptr;
		if (options.push)
		{
			if (options.stage.empty())
				ConfigError("--push needs --stage <name>, the ending stage the row comes from, whose probe plays the push");
			pushStage = pipeline.FindStage(options.stage);
			if (!pushStage)
				ConfigError("no stage named \"" + options.stage + "\" (see --list)");
		}
		// The push is played with the stage's own settings, and those may name its input
		// (`input:<metric>`, StageArgs.hpp). So the input is read as a run of the stage reads it:
		// the solutions of the stage it names, in the output directory.
		std::optional<SolutionSet> pushInput;
		if (pushStage && pushStage->input)
		{
			const fs::path file = pipeline.SolutionsFile(*pushStage->input);
			if (!fs::exists(file))
				ConfigError("--push plays the push with stage \"" + pushStage->name + "\"'s own settings, which read the solutions of \"" + *pushStage->input
					+ "\", and " + file.string() + " does not exist");
			pushInput = SolutionSet::Load(file);
		}
		if (!options.movie.empty())
		{
			pipeline.m64 = fs::absolute(options.movie);
			M64 header(pipeline.m64);
			if (!header.load())
				ConfigError("cannot load movie " + pipeline.m64.string());
			pipeline.countryCode = header.metadata.countryCode;
		}
		const SolutionSet row = SolutionSet::Load(options.exportRow);
		if (row.solutions.size() != 1 || row.startFrame < 0)
			ConfigError(options.exportRow.string() + " must hold one solution and the frame its inputs start at (\"startFrame\")");
		// The export plays on one copy of the game, so only the first must exist; the loader's
		// own error would not name it.
		const fs::path dll = pipeline.DllPaths().at(0);
		if (!fs::exists(dll))
			ConfigError("DLL not found: " + dll.string() + " (docs/libsm64.md)");

		std::vector<LibSm64> one = BuildResources(pipeline, 1, 0);
		StageConfig stage;
		stage.name = "export-row";
		stage.startFrame = row.startFrame;
		if (!VerifyGame(one[0], pipeline, stage))
			return 1;
		std::vector<std::string> problems = ExportRowMovie(one[0], pipeline.m64, row, options.out);
		if (!problems.empty())
		{
			std::fprintf(stderr, "error: the row does not replay on the game, so no movie was written:\n");
			for (const std::string& problem : problems)
				std::fprintf(stderr, "  %s\n", problem.c_str());
			return 1;
		}
		std::printf("wrote %s: the row's state is the game's at frame %lld\n", options.out.string().c_str(),
			(long long)row.solutions[0].metrics.at("squishFrame"));
		return options.push ? PrintPush(one[0], pipeline, *pushStage, pushInput ? &*pushInput : nullptr, row, *options.push) : 0;
	}

	// --export-solution reruns a stage to make one of its squish cancels' movies (docs/
	// solutions-database.md, "Getting a row's movie"). Refused before anything runs where a
	// rerun could not give the run's solutions back: a stage whose solutions are not squish
	// cancels, or a search that is not deterministic.
	void CheckExportSolution(const Options& options, const PipelineConfig& pipeline)
	{
		if (options.stage.empty())
			ConfigError("--export-solution needs --stage <name>, the stage to run again");
		if (options.out.empty())
			ConfigError("--export-solution needs --out <m64>, the file the movie is written to");
		const StageConfig* stage = pipeline.FindStage(options.stage);
		if (!stage)
			ConfigError("no stage named \"" + options.stage + "\" (see --list)");
		if (stage->type != "sc-ending")
			ConfigError("--export-solution makes a squish cancel's movie, and stage \"" + stage->name + "\" is a " + stage->type + " stage");
		if (!pipeline.ScattershotConfiguration(*stage).Deterministic)
			ConfigError("--export-solution runs stage \"" + stage->name + "\" again to find its solutions again, which needs its search to be deterministic"
				" (\"deterministic\" in its scattershot block); it is not, so the run would find others");
	}

	// The movie of the solution --export-solution names, from its stage's solutions as the stage
	// saved them: played on the game and checked as a row is (ExportSolutionMovie, Stages.hpp).
	int ExportSolution(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, const SolutionSet& set, size_t ordinal, const fs::path& out)
	{
		std::vector<std::string> problems = ExportSolutionMovie(game, stage.m64.value_or(pipeline.m64), set, ordinal, out);
		if (!problems.empty())
		{
			std::fprintf(stderr, "error: no movie was written for solution %zu of stage %s:\n", ordinal, stage.name.c_str());
			for (const std::string& problem : problems)
				std::fprintf(stderr, "  %s\n", problem.c_str());
			return 1;
		}
		std::printf("wrote %s: solution %zu of stage %s, its state the game's at frame %lld\n", out.string().c_str(), ordinal, stage.name.c_str(),
			(long long)set.solutions[ordinal].metrics.at("squishFrame"));
		return 0;
	}

	// --- a sweep (README.md, "Sweeps") ---------------------------------------------------------

	// The sweep's runs, a line each: what --list and --dry-run show of the config's sweep,
	// enabled or not, and what a sweep prints before its first run.
	void PrintSweepPlan(const PipelineConfig& pipeline, const std::vector<SweepRun>& runs)
	{
		const SweepConfig& sweep = *pipeline.sweep;
		std::printf("sweep \"%s\"%s: %zu run(s) of the pipeline, at the tilts from %.9g to %.9g that a run can test: the target tilts, %.9g apart", sweep.name.c_str(),
			sweep.enabled ? "" : " (not enabled: bitfs-turn makes the single run of the stages above)", runs.size(),
			sweep.minTilt, sweep.maxTilt, SweepWindowWidth);
		if (sweep.spacing > 0)
			std::printf(", and the tilts %.9g apart from each, both axes of the target normal moved by half the difference for those", sweep.spacing);
		std::printf("; a stage's window is %.9g of tilt wide, around the run's tilt for an offset of 0", SweepWindowWidth);
		if (!sweep.axisDiffs.empty())
		{
			// The differences a crossing can have, so that a reader can see which one a setting
			// asks for: the target normal's own plus a multiple of 0.02, one way round or the other.
			const double targetDiff = std::abs(*pipeline.targetNz) - std::abs(*pipeline.targetNx);
			auto lowest = [](double lattice) { return lattice - SweepAxisDiffStep * std::floor(lattice / SweepAxisDiffStep); };
			std::printf("; at each tilt, the axis differences %.9g to %.9g, %.9g apart (a crossing can have %.4f plus a multiple of %.9g where |nZ| is the larger axis, %.4f plus one where |nX| is)",
				sweep.minAxisDiff, sweep.maxAxisDiff, SweepAxisDiffStep, lowest(targetDiff), SweepAxisDiffStep, lowest(-targetDiff));
		}
		if (sweep.skipUnderLava)
		{
			const auto skipped = std::count_if(runs.begin(), runs.end(), [](const SweepRun& run) { return run.skipped; });
			std::printf("; a run is skipped where the equilibrium point of a stage's highest hand-over is more than %.9g under the lava: %zu run(s) here",
				*sweep.skipUnderLava, size_t(skipped));
		}
		std::printf("\n");
		for (const SweepRun& run : runs)
		{
			std::printf("  %s: tilt %.9g", run.name.c_str(), run.tilt);
			if (run.tilt == run.target)
				std::printf(", a target tilt");
			else
				std::printf(", the target tilt %.9g %+.9g", run.target, run.tilt - run.target);
			std::printf("; target normal (%.9g, %.9g)", run.targetNx, run.targetNz);
			for (const auto& [stage, floor] : SweepStageFloors(pipeline, run))
			{
				if (pipeline.FindStage(stage)->type == "are-fixer")
					std::printf("; %s from %.9g", stage.c_str(), floor);
				else
					std::printf("; %s %.9g to %.9g", stage.c_str(), floor, floor + SweepWindowWidth);
			}
			for (const auto& [stage, diff] : SweepStageAxisDiffs(pipeline, run))
				std::printf("; %s axis difference %.9g", stage.c_str(), diff);
			for (const SweepHandOverHeight& check : run.heights)
			{
				if (check.height)
					std::printf("; %s's highest hand-over (tilt %.9g, difference %.9g) %.1f %s the lava", check.stage.c_str(), check.tilt, check.difference,
						std::abs(*check.height), *check.height < 0 ? "under" : "above");
				else
					std::printf("; %s has no crossing at tilt %.9g with a difference of %.9g", check.stage.c_str(), check.tilt, check.difference);
			}
			if (run.skipped)
				std::printf(": skipped");
			std::printf("\n");
		}
	}

	// Runs a command through the shell and waits for it. What it prints, errors included,
	// goes line by line to this process's output, to the file `log` and to `line`. Returns the
	// command's exit code, or -1 when it did not start or did not end by itself. The shell's
	// quoting and the names of the pipe's functions are the platform difference here.
	int RunLogged(const std::string& command, const fs::path& log, const std::function<void(std::string_view)>& line)
	{
#if defined(_WIN32)
		// cmd.exe takes one pair of quotes off a command that begins with a quote, so the
		// whole command gets a pair of its own.
		FILE* pipe = _popen(("\"" + command + " 2>&1\"").c_str(), "r");
#else
		FILE* pipe = popen((command + " 2>&1").c_str(), "r");
#endif
		if (!pipe)
			return -1;
		std::ofstream file(log);
		char text[4096];
		while (std::fgets(text, sizeof(text), pipe))
		{
			std::fputs(text, stdout);
			file << text << std::flush; // a log someone follows while the run goes on
			line(text);
		}
#if defined(_WIN32)
		return _pclose(pipe);
#else
		const int status = pclose(pipe);
		return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
	}

	// The time now, UTC, as 20261208-201500: the end of a sweep's name.
	std::string UtcStamp()
	{
		std::string stamp = UtcNow(); // 2026-12-08T20:15:00Z
		std::erase_if(stamp, [](char c) { return c == '-' || c == ':' || c == 'Z'; });
		std::replace(stamp.begin(), stamp.end(), 'T', '-');
		return stamp;
	}

	// Ctrl+C on a sweep (README.md, "Sweeps"). The run the sweep is on shares the sweep's
	// console, so it gets the same Ctrl+C and ends. The sweep only notes the request here.
	// It then records that run as stopped, starts no other run and prints its table. The
	// handler gives the signal back its default action, so a second Ctrl+C ends the sweep at
	// once. Ctrl+Break is the same request on Windows (SIGBREAK).
	std::atomic<bool> SweepStopRequested { false };
	static_assert(std::atomic<bool>::is_always_lock_free); // what makes setting it from a signal handler safe

	void RequestSweepStop(int number)
	{
		SweepStopRequested = true;
		std::signal(number, SIG_DFL);
	}

	// What a sweep keeps of one of its runs.
	struct SweepResult
	{
		const char* status = "pending"; // pending, running, done, stopped by Ctrl+C (RequestSweepStop), or skipped by the lava check (SweepRun::skipped)
		int exitCode = 0;               // bitfs-turn's own: 0 every stage gave solutions, 1 a stage gave none, anything else an error
		double seconds = 0;
		std::vector<std::pair<std::string, long long>> solutions; // each stage the run finished, with the count its run manifest names
		std::optional<bool> published;  // whether the run said its ending is in the solutions database; empty when it said neither
	};

	// The sweep (README.md, "Sweeps"): every run PlanSweep names, one after another. A run is
	// this executable started again on the run's own config, which is the sweep's config
	// with the run's tilt in it (SweepRunConfig), so a run is what `bitfs-turn --config
	// <run>/config.json` makes by hand, and it publishes its ending as any run does. The
	// run's folder is its output directory: its config, its log, and what a run writes
	// (solutions/, runs/). A run that finds nothing, or fails, does not stop the sweep.
	// Ctrl+C does: it ends the run the sweep is on, and the sweep records that run as
	// stopped, starts no other and prints its table (RequestSweepStop). sweep.json in the
	// sweep's folder lists the runs and what came of each; it is written again after every
	// run, so a sweep that is cut short in another way still has it.
	int RunSweep(const Options& options, const PipelineConfig& pipeline)
	{
		const std::vector<SweepRun> runs = PlanSweep(pipeline);
		const SweepConfig& sweep = *pipeline.sweep;
		const std::string name = sweep.name + "-" + UtcStamp();
		const fs::path folder = fs::absolute(pipeline.SweepsDirectory() / name).lexically_normal();
		const std::string configText = ReadFileText(options.config);
		const nlohmann::ordered_json root = nlohmann::ordered_json::parse(configText, nullptr, true, true); // comments allowed, as PipelineConfig::Load reads it
		const std::string startedAt = UtcNow();
		const auto start = std::chrono::steady_clock::now();

		PrintSweepPlan(pipeline, runs);
		std::printf("sweep %s: its folder is %s\n", name.c_str(), folder.string().c_str());

		// Every run's folder and config before the first run, so the whole sweep can be read
		// while it goes on.
		for (const SweepRun& run : runs)
		{
			fs::create_directories(folder / run.name);
			const fs::path file = folder / run.name / "config.json";
			std::ofstream stream(file, std::ios::binary);
			stream << SweepRunConfig(root, pipeline, run, name).dump(1, '\t') << '\n';
			if (!stream)
				throw std::runtime_error("cannot write " + file.string());
		}

		std::vector<SweepResult> results(runs.size());
		for (size_t i = 0; i < runs.size(); i++)
		{
			if (runs[i].skipped)
				results[i].status = "skipped";
		}
		auto writeResults = [&](const std::string& endedAt)
		{
			// Ordered, so the file reads from the sweep's settings down to its runs, and a
			// run from its tilt down to what came of it.
			using ordered = nlohmann::ordered_json;
			ordered list = ordered::array();
			for (size_t i = 0; i < runs.size(); i++)
			{
				const SweepRun& run = runs[i];
				const SweepResult& result = results[i];
				ordered floors = ordered::object();
				for (const auto& [stage, floor] : SweepStageFloors(pipeline, run))
					floors[stage] = floor;
				ordered axisDiffs = ordered::object();
				for (const auto& [stage, diff] : SweepStageAxisDiffs(pipeline, run))
					axisDiffs[stage] = diff;
				ordered handOvers = ordered::object(); // the lava check's (SweepHandOverHeight)
				for (const SweepHandOverHeight& check : run.heights)
					handOvers[check.stage] = { { "tilt", check.tilt }, { "difference", check.difference }, { "height", check.height ? ordered(*check.height) : ordered(nullptr) } };
				ordered solutions = ordered::object();
				for (const auto& [stage, count] : result.solutions)
					solutions[stage] = count;
				const std::string_view status = result.status;
				const bool done = status == "done";
				ordered entry = ordered::object();
				entry["run"] = run.name;
				entry["tilt"] = run.tilt;
				entry["targetTilt"] = run.target;
				entry["targetNx"] = run.targetNx;
				entry["targetNz"] = run.targetNz;
				entry["floors"] = floors;
				entry["axisDiff"] = run.axisDiff ? ordered(*run.axisDiff) : ordered(nullptr);
				entry["axisDiffs"] = axisDiffs;
				entry["highestHandOvers"] = handOvers;
				entry["status"] = result.status;
				// A stopped run's exit code is the platform's for a Ctrl+C, not bitfs-turn's own.
				entry["exitCode"] = done ? ordered(result.exitCode) : ordered(nullptr);
				entry["seconds"] = done || status == "stopped" ? ordered(result.seconds) : ordered(nullptr);
				entry["solutions"] = solutions;
				entry["published"] = result.published ? ordered(*result.published) : ordered(nullptr);
				entry["config"] = (folder / run.name / "config.json").string();
				entry["log"] = (folder / run.name / "log.txt").string();
				list.push_back(std::move(entry));
			}
			ordered windows = ordered::object();
			for (const auto& [stage, offset] : sweep.windows)
				windows[stage] = offset;
			ordered diffOffsets = ordered::object();
			for (const auto& [stage, offset] : sweep.axisDiffs)
				diffOffsets[stage] = offset;
			const bool diffRange = !sweep.axisDiffs.empty();
			ordered record = ordered::object();
			record["sweep"] = name;
			record["startedAt"] = startedAt;
			record["endedAt"] = endedAt.empty() ? ordered(nullptr) : ordered(endedAt);
			record["config"] = ordered::object();
			record["config"]["path"] = fs::absolute(options.config).lexically_normal().string();
			record["config"]["sha256"] = Sha256Hex(configText);
			record["exe"] = getPathToSelf().string();
			record["commit"] = BuildCommit.empty() ? ordered(nullptr) : ordered(std::string(BuildCommit));
			record["targetNx"] = *pipeline.targetNx;
			record["targetNz"] = *pipeline.targetNz;
			record["minTilt"] = sweep.minTilt;
			record["maxTilt"] = sweep.maxTilt;
			record["spacing"] = sweep.spacing;
			record["windows"] = windows;
			record["minAxisDiff"] = diffRange ? ordered(sweep.minAxisDiff) : ordered(nullptr);
			record["maxAxisDiff"] = diffRange ? ordered(sweep.maxAxisDiff) : ordered(nullptr);
			record["axisDiffs"] = diffOffsets;
			record["skipUnderLava"] = sweep.skipUnderLava ? ordered(*sweep.skipUnderLava) : ordered(nullptr);
			record["runs"] = list;
			const fs::path file = folder / "sweep.json";
			std::ofstream stream(file, std::ios::binary);
			stream << record.dump(1, '\t') << '\n';
			if (!stream)
				throw std::runtime_error("cannot write " + file.string());
		};

#if defined(_WIN32)
		const char quote = '"';
#else
		const char quote = '\'';
#endif
		// From here a Ctrl+C stops the sweep, and not only the run it is on.
		std::signal(SIGINT, RequestSweepStop);
#if defined(SIGBREAK)
		std::signal(SIGBREAK, RequestSweepStop);
#endif
		for (size_t i = 0; i < runs.size() && !SweepStopRequested; i++)
		{
			const SweepRun& run = runs[i];
			SweepResult& result = results[i];
			const fs::path runFolder = folder / run.name;
			const fs::path log = runFolder / "log.txt";
			if (run.skipped)
			{
				// Its folder has its config, so it can still be made by hand.
				std::printf("\n=== sweep %s, run %zu of %zu: %s is skipped: a stage cannot hand over above the lava (the plan above has its height) ===\n",
					name.c_str(), i + 1, runs.size(), run.name.c_str());
				continue;
			}
			result.status = "running";
			writeResults("");
			std::printf("\n=== sweep %s, run %zu of %zu: %s ===\n    config: %s\n    log:    %s\n", name.c_str(), i + 1, runs.size(), run.name.c_str(),
				(runFolder / "config.json").string().c_str(), log.string().c_str());
			std::fflush(stdout); // the run writes to the same console or file

			const std::string command = quote + getPathToSelf().string() + quote + " --config " + quote + (runFolder / "config.json").string() + quote;
			const auto runStart = std::chrono::steady_clock::now();
			result.exitCode = RunLogged(command, log, [&](std::string_view line)
			{
				if (line.find(Published) != std::string_view::npos)
					result.published = true;
				else if (line.find(NotPublished) != std::string_view::npos && !result.published)
					result.published = false;
			});
			result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart).count();
			const bool stopped = SweepStopRequested; // the same Ctrl+C ended the run
			result.status = stopped ? "stopped" : "done";

			// How far the run came: each stage writes its run manifest as it ends, with the
			// solutions it kept.
			std::string counts;
			for (const StageConfig& stage : pipeline.stages)
			{
				const fs::path manifest = runFolder / "solutions" / (stage.name + ".run.json");
				if (!fs::exists(manifest))
					continue;
				const json read = json::parse(ReadFileText(manifest), nullptr, false);
				if (!read.is_object() || !read.contains("solutions") || !read.at("solutions").contains("count"))
					continue;
				result.solutions.emplace_back(stage.name, read.at("solutions").at("count").get<long long>());
				counts += (counts.empty() ? "" : ", ") + stage.name + " " + std::to_string(result.solutions.back().second);
			}
			writeResults("");
			if (stopped) // on a line of its own: the console shows ^C with no line break after it
				std::printf("\n=== sweep run %s: stopped by Ctrl+C after %.1f s; solutions of the stages it finished: %s ===\n", run.name.c_str(), result.seconds,
					counts.empty() ? "none" : counts.c_str());
			else
				std::printf("=== sweep run %s: exit code %d in %.1f s; solutions: %s ===\n", run.name.c_str(), result.exitCode, result.seconds,
					counts.empty() ? "no stage finished" : counts.c_str());
		}
		writeResults(UtcNow());

		// The table of results: a line for each run, a column for each stage's solutions.
		size_t width = 3;
		for (const SweepRun& run : runs)
			width = std::max(width, run.name.size());
		size_t through = 0;
		std::printf("\nsweep %s: %zu run(s) in %.0f s\n  %-*s", name.c_str(), runs.size(),
			std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), int(width), "run");
		for (const StageConfig& stage : pipeline.stages)
			std::printf("  %*s", int(std::max<size_t>(stage.name.size(), 8)), stage.name.c_str());
		std::printf("  published  exit code  seconds\n");
		for (size_t i = 0; i < runs.size(); i++)
		{
			const SweepResult& result = results[i];
			std::printf("  %-*s", int(width), runs[i].name.c_str());
			for (const StageConfig& stage : pipeline.stages)
			{
				const auto found = std::find_if(result.solutions.begin(), result.solutions.end(), [&](const auto& entry) { return entry.first == stage.name; });
				const std::string count = found == result.solutions.end() ? "-" : std::to_string(found->second);
				std::printf("  %*s", int(std::max<size_t>(stage.name.size(), 8)), count.c_str());
			}
			const std::string_view status = result.status;
			const char* published = !result.published ? "-" : *result.published ? "yes" : "no";
			if (status == "done")
			{
				std::printf("  %9s  %9d  %7.0f\n", published, result.exitCode, result.seconds);
				through += result.exitCode == 0;
			}
			else if (status == "stopped")
				std::printf("  %9s  %9s  %7.0f\n", published, result.status, result.seconds);
			else // skipped by the lava check, or pending in a sweep that Ctrl+C stopped
				std::printf("  %9s  %9s  %7s\n", "-", result.status, "-");
		}
		const auto skipped = std::count_if(runs.begin(), runs.end(), [](const SweepRun& run) { return run.skipped; });
		std::printf("%zu of %zu run(s) came through every stage with solutions", through, runs.size());
		if (skipped > 0)
			std::printf(", and %zu were skipped, as a stage could not hand over above the lava", size_t(skipped));
		std::printf(". A run's own output is in its log.txt; the table is in %s\n", (folder / "sweep.json").string().c_str());
		if (SweepStopRequested)
		{
			const auto pending = std::count_if(results.begin(), results.end(), [](const SweepResult& each) { return std::string_view(each.status) == "pending"; });
			std::printf("Ctrl+C stopped the sweep, and %zu run(s) were not started. bitfs-turn --config <the run's folder>/config.json makes one by hand.\n", size_t(pending));
		}
		return through > 0 ? 0 : 1;
	}

	int Run(const Options& options)
	{
		PipelineConfig pipeline = PipelineConfig::Load(options.config);
		// An enabled sweep makes whole runs. One stage, a later start or one solution's movie
		// is asked of one run, through that run's own config.
		const bool sweeping = pipeline.sweep && pipeline.sweep->enabled;
		if (sweeping && (!options.stage.empty() || !options.start.empty() || options.exportSolution))
			ConfigError("the config's sweep is enabled, and --stage, --start and --export-solution each ask for one run. Give them a run's own config, "
				"<the sweep's folder>/<run>/config.json, or set \"enabled\" in the config's \"sweep\" to false");
		if (!options.start.empty())
			pipeline.SetStart(options.start);
		PrintBuild();
		if (pipeline.sweepRun)
			std::printf("sweep: this is run %s of sweep %s\n", pipeline.sweepRun->run.c_str(), pipeline.sweepRun->sweep.c_str());
		if constexpr (!BuildCommit.empty())
		{
			if (pipeline.publish && !options.exportSolution)
				std::printf("publish: each ending stage's run goes to the solutions database when the stage ends (\"publish\" in the config)\n");
		}
		if (options.list)
		{
			ListStages(pipeline);
			if (pipeline.sweep) // enabled or not: what the sweep would run is worth seeing before it is turned on
			{
				std::printf("\n");
				PrintSweepPlan(pipeline, PlanSweep(pipeline));
			}
			return 0;
		}
		if (options.exportSolution)
			CheckExportSolution(options, pipeline);

		CheckInputsExist(pipeline);
		if (options.stage.empty() || pipeline.startStage == options.stage)
			CheckStartCache(pipeline); // a lone --stage of another name does not use the start

		if (options.dryRun)
		{
			std::printf("config:  %s\nmovie:   %s\ndlls:    %s (%d threads, %s saves)\noutput:  %s\n",
				options.config.string().c_str(), pipeline.m64.string().c_str(),
				(pipeline.dllDirectory / pipeline.ResolvedDllPattern()).string().c_str(), pipeline.threads,
				LibSm64::SaveModeName(pipeline.saveMode), pipeline.outputDirectory.string().c_str());
			ListStages(pipeline);
			if (pipeline.sweep)
			{
				std::printf("\n");
				PrintSweepPlan(pipeline, PlanSweep(pipeline));
			}

			if (pipeline.stages.empty())
			{
				std::printf("\nno stages configured; nothing to verify\n");
				return 0;
			}
			std::vector<LibSm64> one = BuildResources(pipeline, 1, 0);
			std::printf("\n");
			return VerifyGame(one[0], pipeline, StartStage(pipeline)) ? 0 : 1;
		}

		// A sweep loads no game here: each of its runs is a process of its own.
		if (sweeping)
			return RunSweep(options, pipeline);

		// Scattershot writes CSVs and the error.m64 dump straight into the runs directory from
		// inside its OpenMP region, where a failed write cannot be reported; make sure it exists.
		fs::create_directories(pipeline.RunsDirectory());
		fs::create_directories(pipeline.outputDirectory / "solutions");

		// The game: one DLL copy per thread when a stage runs on it; one copy, for the level,
		// the layout check and the replay check, when every stage runs on the corner.
		std::vector<const StageConfig*> toRun = StagesToRun(pipeline, options.stage);
		bool anyGame = false;
		bool anyCorner = false;
		for (const StageConfig* stage : toRun)
			(stage->OnCorner() ? anyCorner : anyGame) = true;
		std::vector<LibSm64> games = BuildResources(pipeline, anyGame ? pipeline.threads : 1, anyCorner ? pipeline.threads : 0);

		// What every stage's manifest names: the config, the executable and the game (copy 0,
		// which the corner stages' solutions are replayed on; every copy is the same file).
		RunFiles files;
		files.config = fs::absolute(options.config).lexically_normal();
		files.configText = ReadFileText(options.config);
		files.configSha256 = Sha256Hex(files.configText);
		files.exeSha256 = Sha256File(getPathToSelf());
		files.dll = fs::absolute(games[0].config.dllPath).lexically_normal();
		files.dllSha256 = Sha256File(files.dll);
		files.game = LibSm64::VersionName(games[0].config.countryCode);

		// Before any stage runs: the stage about to run names the frame.
		if (!toRun.empty())
		{
			if (!VerifyGame(games[0], pipeline, *toRun.front()))
				return 1;
			std::printf("\n");
		}
		std::map<std::string, SolutionSet> produced;
		std::shared_ptr<const BitfsCornerLevel> level; // read from the game once, by the first stage on the corner

		auto runOne = [&](const StageConfig& stage) -> size_t
		{
			SolutionSet loaded;
			const SolutionSet* input = nullptr;
			if (stage.input)
			{
				auto inMemory = produced.find(*stage.input);
				if (inMemory != produced.end())
					input = &inMemory->second;
				else
				{
					fs::path file = pipeline.SolutionsFile(*stage.input);
					if (!fs::exists(file))
						ConfigError("stage \"" + stage.name + "\" needs the solutions of \"" + *stage.input + "\" but " + file.string() + " does not exist; run that stage first");
					loaded = SolutionSet::Load(file);
					input = &loaded;
					std::printf("input: %llu solution(s) from %s\n", (unsigned long long)loaded.solutions.size(), file.string().c_str());
				}
			}

			// The manifest names the input by its file, which the stage read or which the stage
			// before it wrote this run.
			json inputRecord = nullptr;
			if (stage.input)
			{
				const fs::path file = pipeline.SolutionsFile(*stage.input);
				inputRecord = { { "stage", *stage.input }, { "path", fs::absolute(file).lexically_normal().string() }, { "sha256", Sha256File(file) },
					{ "count", input->solutions.size() } };
			}

			std::printf("\n=== stage %s (%s, frame %lld) ===\n", stage.name.c_str(), stage.type.c_str(), (long long)stage.startFrame);

			// The stage's resources: the game's copies, or corners built for this stage, each
			// loaded with the state a script exported from the game at the stage's start frame.
			std::vector<Sm64Resource*> resources;
			std::vector<BitfsCorner> corners;
			if (stage.OnCorner())
			{
				ImportedCorner imported = ImportCorner(games[0], pipeline, stage, level);
				level = imported.level;
				corners.reserve(size_t(pipeline.threads));
				for (int i = 0; i < pipeline.threads; i++)
				{
					corners.emplace_back(level);
					corners.back().load(imported.state.state);
					corners.back().useCostModel = pipeline.costModel;
					corners.back().ReportRefusals(true); // a refusal in a search thread ends the process; at least it says why
					resources.push_back(&corners.back());
				}
				std::printf("resource: the corner, %d of them, imported from the game at frame %lld with %s\n", pipeline.threads,
					(long long)imported.state.initialFrame, ObjectNames(stage.objects).c_str());
			}
			else
				for (LibSm64& game : games)
					resources.push_back(&game);

			const std::string startedAt = UtcNow();
			auto start = std::chrono::steady_clock::now();
			uint64_t tscStart = get_time();
			uint64_t cyclesBefore = 0;
			bool haveCycles = ProcessCycles(cyclesBefore);
			double cpuBefore = 0;
			bool haveCpu = ProcessCpuSeconds(cpuBefore);
			ResourceCounters before = CountResourceWork(resources);

			StageContext context { pipeline, stage, resources, games[0], input };
			SolutionSet output = RunStage(context);
			size_t dropped = 0;
			const bool replayed = stage.OnCorner() && stage.replayOnGame;
			if (replayed)
			{
				const size_t found = output.solutions.size();
				const auto replayStart = std::chrono::steady_clock::now();
				const ResourceWork gameBefore = games[0].work;
				dropped = VerifyOnGame(context, output);
				const double replaySeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - replayStart).count();
				// The game's own work for the check. The stage's counts below leave it out, since
				// they count the stage's resources, the corners. This line words its counts
				// unlike those, which perf_compare.py finds by their words.
				const ResourceWork onGame = games[0].work - gameBefore;
				std::printf("    replayed on the game: %zu of %zu solution(s) match%s, in %.1f s (the game played %llu frames, with %llu saves and %llu loads)\n",
					found - dropped, found, dropped ? "; the rest are dropped" : "", replaySeconds,
					(unsigned long long)onGame.frameAdvances, (unsigned long long)onGame.saves, (unsigned long long)onGame.loads);
			}
			else if (stage.OnCorner())
				std::printf("    not replayed on the game (\"replayOnGame\": false)\n");
			// An ending's bully pushes, on the stage's own resources (WorkOutPushes, Stages.hpp).
			const bool pushesStored = stage.type == "sc-ending";
			if (pushesStored)
				WorkOutPushes(context, output);
			output.Select(stage.select, "stages[" + stage.name + "].select");
			output.Save(pipeline.SolutionsFile(stage.name));

			double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
			uint64_t tscElapsed = get_time() - tscStart;
			ResourceCounters counters = CountResourceWork(resources) - before;
			const ResourceWork& work = counters.work;
			std::printf("=== stage %s: %llu solution(s) in %.1f s, written to %s ===\n", stage.name.c_str(),
				(unsigned long long)output.solutions.size(), seconds, pipeline.SolutionsFile(stage.name).string().c_str());
			// The fixed-workload numbers hard rule 8 asks for (AGENTS.md), summed over threads.
			std::printf("    frame advances %llu, saves %llu, loads %llu\n",
				(unsigned long long)work.frameAdvances, (unsigned long long)work.saves, (unsigned long long)work.loads);
			// CPU cycles over every thread: unlike the wall time above, unaffected by time
			// spent descheduled (scripts/perf.ps1 reads this line into the Tier D rows).
			uint64_t cyclesAfter = 0;
			if (haveCycles && ProcessCycles(cyclesAfter))
				std::printf("    process cycles %llu\n", (unsigned long long)(cyclesAfter - cyclesBefore));
			// Where the threads' CPU time went: the resource's own advance, save and load (rdtsc
			// cycles, converted with the TSC rate this stage's wall clock measured) against the
			// process CPU time over the stage (user and kernel, every thread; spin-waits at
			// barriers count). The rest is the framework, the scripts and the search, the share
			// ROADMAP 3.8 attributes (docs/performance.md, "Tier D").
			double cpuAfter = 0;
			if (haveCpu && ProcessCpuSeconds(cpuAfter) && seconds > 0 && tscElapsed > 0)
			{
				double tscPerSecond = double(tscElapsed) / seconds;
				double cpu = cpuAfter - cpuBefore;
				double advance = double(work.advanceCycles) / tscPerSecond;
				double save = double(work.saveCycles) / tscPerSecond;
				double load = double(work.loadCycles) / tscPerSecond;
				auto share = [cpu](double s) { return cpu > 0 ? 100.0 * s / cpu : 0.0; };
				auto each = [](double s, uint64_t n) { return n ? 1e6 * s / double(n) : 0.0; };
				std::printf("    CPU time %.1f s: advance %.1f%% (%.1f us each), save %.1f%% (%.1f us each), load %.1f%% (%.1f us each), outside the resource %.1f%%\n",
					cpu, share(advance), each(advance, work.frameAdvances), share(save), each(save, work.saves),
					share(load), each(load, work.loads), share(cpu - advance - save - load));
			}
			// The slot manager: what the per-thread memory cap is up against (ROADMAP 3.5). The
			// high-water marks are the run's so far, not the stage's.
			std::printf("    slots: up to %llu live per thread (%llu MB), %llu evictions, %llu pool reuses\n",
				(unsigned long long)work.slotsLiveMax, (unsigned long long)(work.slotBytesMax / (1024 * 1024)),
				(unsigned long long)work.evictions, (unsigned long long)work.poolReuses);
			if (counters.dirty)
				std::printf("    dirty pages: up to %zu per state (%zu KB), %llu first writes, %d baseline(s) per thread\n",
					counters.dirtyPagesMax, counters.dirtyPagesMax * pagesize / 1024, counters.faults, counters.baselinesMax);

			size_t count = output.solutions.size();

			// The run's manifest, beside its solutions: what scripts/sc_db.py publish needs to
			// publish the run (docs/solutions-database.md, "Publishing" and "A run"). Written
			// after the numbers above, so it changes none of them.
			{
				const Configuration search = pipeline.ScattershotConfiguration(stage);
				const fs::path moviePath = fs::absolute(stage.m64.value_or(pipeline.m64)).lexically_normal();
				const fs::path solutionsFile = fs::absolute(pipeline.SolutionsFile(stage.name)).lexically_normal();
				json setup = nullptr;
				if (output.setup)
					setup = { { "pyramid", output.setup->pyramid }, { "corner", output.setup->corner }, { "edge", output.setup->edge } };
				json manifest = {
					{ "startedAt", startedAt },
					{ "seconds", seconds },
					{ "exe", { { "path", getPathToSelf().string() }, { "sha256", files.exeSha256 } } },
					{ "commit", BuildCommit.empty() ? json(nullptr) : json(std::string(BuildCommit)) }, // the official build's; null in a local build (docs/solutions-database.md, "Which builds may publish")
					{ "branch", BuildBranch.empty() ? json(nullptr) : json(std::string(BuildBranch)) },
					{ "compiler", TASFW_COMPILER }, // both named by the build (CMakeLists.txt)
					{ "platform", TASFW_PLATFORM },
					{ "game", files.game },
					{ "dll", { { "path", files.dll.string() }, { "sha256", files.dllSha256 } } },
					{ "movie", { { "path", moviePath.string() }, { "sha256", Sha256File(moviePath) } } },
					{ "config", { { "path", files.config.string() }, { "sha256", files.configSha256 }, { "text", files.configText } } },
					{ "stage", stage.name },
					{ "stageType", stage.type },
					{ "startFrame", stage.startFrame },
					{ "resource", stage.resource },
					{ "seed", search.Seed },
					{ "threads", search.TotalThreads },
					{ "deterministic", search.Deterministic },
					{ "maxShots", search.MaxShots },
					{ "maxSolutions", search.MaxSolutions },
					{ "setup", setup },
					{ "targetNx", pipeline.targetNx ? json(*pipeline.targetNx) : json(nullptr) },
					{ "targetNz", pipeline.targetNz ? json(*pipeline.targetNz) : json(nullptr) },
					{ "sweep", pipeline.sweepRun ? json(pipeline.sweepRun->sweep) : json(nullptr) }, // the sweep this run is one of, and its name in it; null for a run that is no sweep's (README.md, "Sweeps")
					{ "sweepRun", pipeline.sweepRun ? json(pipeline.sweepRun->run) : json(nullptr) },
					{ "minCrossingAxisDiff", CrossingAxisDiff(pipeline, stage) }, // the axis difference the hand-overs were held to (CrossingAxisDiff)
					{ "input", inputRecord },
					{ "solutions", { { "path", solutionsFile.string() }, { "sha256", Sha256File(solutionsFile) }, { "count", count } } },
					{ "replayedOnGame", replayed },
					{ "droppedOnReplay", dropped },
					{ "pushesStored", pushesStored },
					{ "frameAdvances", work.frameAdvances },
					{ "saves", work.saves },
					{ "loads", work.loads },
				};
				const fs::path file = ManifestFile(pipeline, stage.name);
				std::ofstream stream(file, std::ios::binary);
				stream << manifest.dump(1, '\t') << '\n';
				if (!stream)
					throw std::runtime_error("cannot write " + file.string());
				std::printf("    manifest: %s\n", file.string().c_str());
			}

			// The run to the solutions database, unless the stage runs again only to make a
			// movie (--export-solution, as scripts/sc_db.py m64 runs it).
			if (stage.type == "sc-ending" && pipeline.publish && !options.exportSolution)
				PublishRun(pipeline, fs::absolute(ManifestFile(pipeline, stage.name)).lexically_normal(), count);

			// A caller that reads this output through a pipe or from a file, as a sweep reads
			// its runs', then has every finished stage whole, whatever comes after.
			std::fflush(stdout);

			produced[stage.name] = std::move(output);
			return count;
		};

		if (!options.stage.empty())
		{
			const size_t found = runOne(*toRun.front());
			if (!options.exportSolution)
				return found > 0 ? 0 : 1;
			return ExportSolution(games[0], pipeline, *toRun.front(), produced.at(toRun.front()->name), *options.exportSolution, options.out);
		}

		// A start names where the run begins: the stages before it are skipped, and the first
		// one run reads its input from the file its input stage wrote (runOne's error without it).
		if (pipeline.startStage && !toRun.empty())
			std::printf("start: stage %s%s; the stages before it are skipped\n", toRun.front()->name.c_str(),
				pipeline.startPass > 0 ? (" at oscillation " + std::to_string(pipeline.startPass)).c_str() : "");
		for (const StageConfig* stage : toRun)
		{
			if (runOne(*stage) == 0)
			{
				std::printf("stage %s produced no solutions; stopping\n", stage->name.c_str());
				return 1;
			}
		}
		return 0;
	}
}

int main(int argc, char** argv)
{
	Options options;
	if (!ParseOptions(argc, argv, options))
	{
		PrintUsage();
		return 2;
	}
	if (options.help)
	{
		PrintUsage();
		return 0;
	}
	if (options.config.empty())
		options.config = getPathToSelf().parent_path() / "config.json";

	try
	{
		if (options.test)
		{
			std::vector<char*> arguments { argv[0] }; // doctest's own command line: the program, then what followed --test
			for (int i = options.testArguments; i < argc; i++)
				arguments.push_back(argv[i]);
			return RunTests(options.config, int(arguments.size()), arguments.data());
		}
		if (!options.exportRow.empty())
			return RunExportRow(options);
		return Run(options);
	}
	catch (const std::exception& e)
	{
		std::fprintf(stderr, "error: %s\n", e.what());
		return 2;
	}
}
