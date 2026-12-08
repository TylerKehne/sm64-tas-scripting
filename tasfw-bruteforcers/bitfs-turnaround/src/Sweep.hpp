#pragma once
// A sweep's runs (README.md, "Sweeps"; ROADMAP 4.6; the maintainer, 2026-12-08): which
// runs the config's "sweep" asks for, and the config of each. A run of a sweep is a whole
// run of the pipeline, made by bitfs-turn from a config of its own, which this file writes:
// the sweep's config with the run's tilt in it and no "sweep". So a run can be made again
// alone from that file, and the solutions database stores it as it stores any run's config.
// Nothing here needs the game; main.cpp starts the runs.
#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "PipelineConfig.hpp"

// How wide a run's window is, in tilt. The tilt at a crossing moves in steps of this size,
// so a window this wide holds one tilt of the target normal's lattice: the window target.
inline constexpr double SweepWindowWidth = 0.02;

struct SweepRun
{
	std::string name;    // "03-w0.63-t0.6432": its number in the sweep, its window's floor and the tilt it tests; the name of its folder
	double window = 0;   // the floor of the run's window
	double target = 0;   // the window target: the tilt the config's target normal reaches in this window
	double tilt = 0;     // the tilt the run tests: the window target, or a multiple of the sweep's spacing from it
	double targetNx = 0; // the run's target normal: the config's, with the sweep's axis moved by tilt - target, away from 0 for a higher tilt
	double targetNz = 0;
};

// The sweep's runs, in the order they are made: the windows from the lowest up, and in a
// window the tilts from the lowest up. A config error when a tilt lies on the edge of its
// window, where a stage's float comparison could count it as inside or outside, or when a
// stage names a target normal of its own that a moved target would not reach.
std::vector<SweepRun> PlanSweep(const PipelineConfig& pipeline);

// The tilt settings a run gives the stages the sweep's "windows" name: each stage's floor,
// the run's window floor plus the stage's offset. In the config's stage order.
std::vector<std::pair<std::string, double>> SweepStageFloors(const PipelineConfig& pipeline, const SweepRun& run);

// One run's own config: `root`, the sweep's config as its file has it, with
// - no "sweep", and a "sweepRun" that names `sweep` and the run;
// - "baseDirectory" first, the sweep's config's own, so that the relative paths still
//   resolve from the run's folder;
// - no "outputDirectory": a config with "sweepRun" writes into the folder its file is in,
//   so the file is to be written into the run's folder;
// - the run's target normal at the top level;
// - the tilt of every stage the sweep's "windows" name (SweepStageFloors); an oscillation
//   stage's "maxExitXzSum" is its floor plus SweepWindowWidth;
// - the run's name before the title of every stage's viewer tab.
nlohmann::ordered_json SweepRunConfig(const nlohmann::ordered_json& root, const PipelineConfig& pipeline, const SweepRun& run, const std::string& sweep);
