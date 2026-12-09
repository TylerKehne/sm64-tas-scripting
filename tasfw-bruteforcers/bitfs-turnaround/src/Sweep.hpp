#pragma once
// A sweep's runs (README.md, "Sweeps"; ROADMAP 4.6; the maintainer, 2026-12-08): which
// runs the config's "sweep" asks for, and the config of each. A run of a sweep is a whole
// run of the pipeline, made by bitfs-turn from a config of its own, which this file writes:
// the sweep's config with the run's tilt in it and no "sweep". So a run can be made again
// alone from that file, and the solutions database stores it as it stores any run's config.
// Nothing here needs the game; main.cpp starts the runs.
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "PipelineConfig.hpp"

// How wide a run's window is, in tilt. The tilt at a crossing moves in steps of this size,
// so a window this wide holds one tilt of the target normal's lattice: the window target.
inline constexpr double SweepWindowWidth = 0.02;

// How far apart the axis differences of a sweep's runs are. Each axis of the normal steps
// 0.01 on every frame of an oscillation, so the difference between |nX| and |nZ| at a
// crossing moves in steps of 0.02, as the tilt does: a difference setting 0.01 from another
// would ask for the same crossings as it, one way round or the other.
inline constexpr double SweepAxisDiffStep = 0.02;

// The highest hand-over an oscillation stage could make in a run, for the sweep's lava check
// ("skipUnderLava"; README.md, "Sweeps"). A stage's hand-overs are crossings at the one tilt
// its window holds, with an axis difference at or above its minCrossingAxisDiff. The face
// under a crossing is lower the larger the normal's x and z are, and their squares add up to
// half of the tilt's square plus the difference's, so at a given tilt the smallest
// difference gives the highest crossing. Only an oscillation stage the sweep's "windows"
// names, and that continues another oscillation stage's lineages, is checked: its every
// crossing is held to the difference, where a stage that starts from the fixer has a first
// crossing that is not, and can hand it over when a later pass finds nothing. A stage that
// reads its difference or its pyramid from its input at run time is not checked either.
struct SweepHandOverHeight
{
	std::string stage;
	double tilt = 0;       // the tilt its hand-overs have: the one its window holds
	double difference = 0; // the least axis difference a crossing can have at or above the stage's setting, either way round
	std::optional<double> height; // the height above the lava of the equilibrium point of that crossing's normal (BitfsDrMetrics::EquilibriumClearance); none when the difference is larger than the tilt, which no crossing has
};

struct SweepRun
{
	std::string name;    // "03-w0.63-t0.6432", or "03-w0.63-t0.6432-d0.39" with a range of differences: its number in the sweep, its window's floor, the tilt it tests and its difference; the name of its folder
	double window = 0;   // the floor of the run's window
	double target = 0;   // the window target: the tilt the config's target normal reaches in this window
	double tilt = 0;     // the tilt the run tests: the window target, or a multiple of the sweep's spacing from it
	double targetNx = 0; // the run's target normal: the config's, both axes moved by half of tilt - target, away from 0 for a higher tilt
	double targetNz = 0;
	std::optional<double> axisDiff; // the run's axis difference, from the sweep's range; none when the sweep has no range of them
	std::vector<SweepHandOverHeight> heights; // the lava check of each stage it applies to; empty without "skipUnderLava"
	bool skipped = false; // true: a checked stage's highest hand-over is more than skipUnderLava under the lava, and the run is not made
};

// The sweep's runs, in the order they are made: the windows from the lowest up, in a window
// the tilts from the lowest up, and at a tilt the axis differences from the lowest up. A run
// the lava check skips keeps its place and its number. A config error when a tilt lies on
// the edge of its window, where a stage's float comparison could count it as inside or
// outside, when a difference a stage would get is one that a crossing can have, where the
// same is true, or when a stage names a target normal of its own that a moved target would
// not reach.
std::vector<SweepRun> PlanSweep(const PipelineConfig& pipeline);

// The tilt settings a run gives the stages the sweep's "windows" name: each stage's floor,
// the run's window floor plus the stage's offset. In the config's stage order.
std::vector<std::pair<std::string, double>> SweepStageFloors(const PipelineConfig& pipeline, const SweepRun& run);

// The axis differences a run gives the stages the sweep's "axisDiffs" name: each stage's
// "minCrossingAxisDiff", the run's difference plus the stage's offset. In the config's
// stage order; none for a run of a sweep without a range of differences.
std::vector<std::pair<std::string, double>> SweepStageAxisDiffs(const PipelineConfig& pipeline, const SweepRun& run);

// One run's own config: `root`, the sweep's config as its file has it, with
// - no "sweep", and a "sweepRun" that names `sweep` and the run;
// - "baseDirectory" first, the sweep's config's own, so that the relative paths still
//   resolve from the run's folder;
// - no "outputDirectory": a config with "sweepRun" writes into the folder its file is in,
//   so the file is to be written into the run's folder;
// - the run's target normal at the top level;
// - the tilt of every stage the sweep's "windows" name (SweepStageFloors); an oscillation
//   stage's "maxExitXzSum" is its floor plus SweepWindowWidth;
// - the "minCrossingAxisDiff" of every stage the sweep's "axisDiffs" name
//   (SweepStageAxisDiffs);
// - the run's name before the title of every stage's viewer tab.
nlohmann::ordered_json SweepRunConfig(const nlohmann::ordered_json& root, const PipelineConfig& pipeline, const SweepRun& run, const std::string& sweep);
