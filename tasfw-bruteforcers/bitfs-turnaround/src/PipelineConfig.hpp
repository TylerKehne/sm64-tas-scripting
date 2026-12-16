#pragma once
// The BitFS pipeline as declared in config.json: game resources, source movie, output
// location, scattershot defaults, the corner's objects, and an ordered list of named
// stages. README.md ("Configuration") documents the schema. Relative paths resolve against
// the directory of the config file, unless the file carries "baseDirectory" (the build
// writes one into the copy it places next to the executable, so the committed file's
// relative paths keep working from the build tree).
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <BitfsCornerMem.hpp>
#include <LibSm64.hpp>
#include <Scattershot.hpp>

struct StageConfig
{
	std::string name;
	std::string type;
	int64_t startFrame = -1;
	std::optional<std::filesystem::path> m64; // overrides the pipeline's movie for this stage
	std::optional<std::string> input;         // an earlier stage whose solutions feed this one
	nlohmann::json scattershot;               // overrides of the pipeline's scattershot defaults
	nlohmann::json args;                      // stage-type-specific; see Stages.cpp
	nlohmann::json select;                    // SolutionSet::Select, applied to the output
	bool replayOnGame = true;                 // a corner stage's solutions replayed on the game before they count (Stages.hpp, VerifyOnGame)
	std::optional<Visualization> visualize;   // the run's viewer (ROADMAP 4.4): the pipeline's viewer script, this stage's plot
	// Which resource the stage runs on (README.md, "Configuration"): "game", the DLL, one
	// copy per thread (the default); or "corner", the BitFS corner (ROADMAP 4.13), one per
	// thread, each imported from the game at the stage's start frame with its objects
	// ("objects": "pyramid", "otherPyramid", "trackPlatform", "bully"; an empty list for
	// Mario alone). The objects are the pipeline's, stated once at the top level, unless the
	// stage names its own; a corner stage with neither is an error. A corner stage's
	// solutions are replayed on the game before they count (Stages.hpp, VerifyOnGame),
	// unless its "replayOnGame" is false.
	std::string resource = "game";
	BitfsCornerObjects objects;
	// How many frames before startFrame the corner is imported ("lead", default 16): the
	// stage's scripts look a few frames back (the tilt target rewinds 10 and reads metrics 2
	// earlier; the metric scripts read 1 back), and a corner cannot go before the frame it
	// was imported at. The search starts at startFrame as on the game, the lead played
	// forward from the movie.
	int lead = 16;
	bool OnCorner() const { return resource == "corner"; }
	int64_t ImportFrame() const { return startFrame - lead; }
};

// "sweep" at the top level (README.md, "Sweeps"; the maintainer, 2026-12-08): one start of
// bitfs-turn as many runs of the pipeline, a run for each tilt in a range, and for each
// axis difference in a range when the block has one, everything else in the config the
// same. The range is minTilt to maxTilt, both ends included (the maintainer, 2026-12-15;
// until then the two settings were the floors of windows 0.02 wide, "minWindow" and
// "maxWindow"). The tilts in it that a run can test are the target tilts, which a crossing
// can have under the config's target normal (its own tilt plus a multiple of 0.02), and
// the tilts `spacing` apart from each. A run at a tilt that is no target tilt has both axes
// of its target normal moved by half the difference, which leaves the axis differences a
// crossing can have where they were. Sweep.hpp works the runs out; main.cpp makes them.
struct SweepConfig
{
	bool enabled = false; // true: bitfs-turn runs the sweep; false: one run of the stages, as with no "sweep" at all
	std::string name;     // the sweep's folder under <outputDirectory>/sweeps begins with it, and so does its name in the solutions database
	double minTilt = 0;   // the lowest tilt a run may test
	double maxTilt = 0;   // the highest; the same as minTilt for one tilt, which then has to be a tilt a run can test
	double spacing = 0;   // the tilts tested: every target tilt and every tilt this far apart from it, up to halfway to the next target tilt; 0: the target tilts alone
	// The stages whose tilt the sweep sets, in the config's order, each with its offset from
	// the floor of the run's window, which is 0.01 under the run's tilt. An oscillation stage
	// at offset o gets "startXzSum" and "minXzSum" at the floor plus o and "maxExitXzSum" 0.02
	// above them; the fixer gets its "minXzSum" there. A stage that is not named keeps the
	// tilt the config gives it.
	std::vector<std::pair<std::string, double>> windows;
	// The axis differences each tilt is run at (optional, the three keys together): from
	// minAxisDiff to maxAxisDiff, 0.02 apart. The oscillation stages named in axisDiffs, in
	// the config's order, get "minCrossingAxisDiff" at the run's difference plus their
	// offset. Without them a run is made at each tilt once, with the stages' own settings.
	double minAxisDiff = 0;
	double maxAxisDiff = 0;
	std::vector<std::pair<std::string, double>> axisDiffs;
	// A run is skipped, not made, when an oscillation stage it sets the window of cannot hand
	// over above the lava: when the equilibrium point of the highest crossing the stage could
	// hand over is more than this many units under the lava's surface (Sweep.hpp,
	// SweepHandOverHeight). Absent: no run is skipped.
	std::optional<double> skipUnderLava;
};

// "sweepRun" at the top level: what a sweep writes into the config of each of its runs, so
// that the run's manifests, and through them the solutions database, name the sweep and the
// run. A config written by hand has none. A config with it that names no "outputDirectory"
// writes into the folder its file is in: the run's folder.
struct SweepRunLabel
{
	std::string sweep; // the sweep: its name and the time it started
	std::string run;   // the run in it: its number, the tilt it tests and, in a sweep with a range of axis differences, its difference
};

struct PipelineConfig
{
	std::filesystem::path baseDirectory;
	std::filesystem::path dllDirectory;
	std::string dllPattern = "sm64_{version}_{}.dll";       // {version}: the movie's game (jp, us); {}: the thread's copy
	CountryCode countryCode = CountryCode::SUPER_MARIO_64_J; // the movie's game, from its header (Load): {version}, and what a DLL whose name says nothing is declared to be
	int threads = 1;
	LibSm64SaveMode saveMode = LibSm64SaveMode::Dirty; // "saveMode": "full" | "fixed" | "dirty" (docs/libsm64.md)
	bool costModel = true; // Resource::useCostModel; false makes runs timing-independent (diagnosis)
	int64_t savestateBudgetMB = 8192; // the process cap on savestate memory (SlotBudget), shared by the threads' resources (README.md, "Configuration")
	std::filesystem::path m64;
	std::filesystem::path outputDirectory;
	std::optional<std::filesystem::path> visualizer; // "visualizer": the viewer's path (analysis/visualizer.py), required by a stage's "visualize"
	std::optional<std::filesystem::path> publish;    // "publish": scripts/sc_db.py, with which the official build publishes each ending stage's run when the stage ends (README.md, "Publishing from the pipeline"); absent: no run is published
	nlohmann::json visualizeDefaults;                // "visualize" at the top level: defaults a stage's own block overrides key by key
	nlohmann::json scattershotDefaults;
	std::optional<BitfsCornerObjects> objects; // "objects" at the top level: the corner's objects for every corner stage that names none of its own; absent when the config has none
	std::optional<std::string> targetEdge;     // "targetEdge" at the top level: the squish edge the setup targets, "x" or "z", the axis the edge runs along (uscx, uscz). The oscillation stages name their crossings' directions by it and the ending takes its edge and its corner from it (Stages.cpp); absent when the config has none
	std::optional<double> targetNx, targetNz;  // "targetNx" and "targetNz" at the top level: the setup's target normal, the one the squish cancel needs. The fixer and the oscillation stages read it when their own args name none (Stages.cpp); the ending does not, its own target being optional; absent when the config has none
	std::optional<SweepConfig> sweep;          // "sweep" at the top level; absent when the config has none. Only an enabled one changes what bitfs-turn does
	std::optional<SweepRunLabel> sweepRun;     // "sweepRun" at the top level: the sweep this config is a run of; absent in a config written by hand
	std::vector<StageConfig> stages;
	// "start" (ROADMAP 4.2): where a full run begins. The stage named, every earlier one
	// skipped and its input read from the solutions file its input stage wrote; or, as
	// "<stage>:<n>", the oscillation stage's pass n, from the roots its pass n - 1 wrote
	// (PassFile). Absent: the first stage. --start on the command line sets the same.
	std::optional<std::string> startStage;
	int startPass = 0;

	static PipelineConfig Load(const std::filesystem::path& file);
	static PipelineConfig Parse(const nlohmann::json& root, const std::filesystem::path& configDirectory);

	std::filesystem::path Resolve(const std::filesystem::path& path) const;
	std::string ResolvedDllPattern() const;              // dllPattern with {version} filled in
	std::vector<std::filesystem::path> DllPaths() const; // one per thread
	const StageConfig* FindStage(const std::string& name) const;
	std::filesystem::path SolutionsFile(const std::string& stageName) const;
	std::filesystem::path PassFile(const std::string& stageName, int pass) const; // <outputDirectory>/solutions/<stage>.oscillation<n>.json: the roots a dr-oscillations pass carried, written as the pass ends
	std::filesystem::path RunsDirectory() const; // <outputDirectory>/runs: each search's CSV, the viewer's files beside it, and the error.m64 dump
	std::filesystem::path SweepsDirectory() const; // <outputDirectory>/sweeps: a folder for each sweep, and in it a folder for each of its runs, which is that run's own outputDirectory
	void SetStart(const std::string& spec); // "<stage>" or "<stage>:<n>"; a config error says what is wrong with it

	// Defaults, then the pipeline's overrides, then the stage's; threads, movie, output and
	// DLL paths from the pipeline; the start frame from the stage.
	Configuration ScattershotConfiguration(const StageConfig& stage) const;
};

// Every field set (Configuration itself has no default member initializers).
Configuration DefaultScattershotConfiguration();

// Applies the known keys of `overrides` (an object, or null for none); unknown keys are errors.
void ApplyScattershotOverrides(Configuration& config, const nlohmann::json& overrides, const std::string& where);
