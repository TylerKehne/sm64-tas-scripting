#pragma once
// The stage types bitfs-turn can run. A stage takes the pipeline config, its own stage
// entry, the per-thread resources and (optionally) the solutions of an earlier stage, and
// returns its solutions. Stages.cpp holds the implementations and the argument schemas.
#include <memory>
#include <string>
#include <vector>

#include <BitfsCorner.hpp>
#include <BitfsScEndingPushes.hpp>
#include <LibSm64.hpp>
#include <Sm64Resource.hpp>

#include "PipelineConfig.hpp"
#include "SolutionSet.hpp"

struct StageContext
{
	const PipelineConfig& pipeline;
	const StageConfig& stage;
	std::vector<Sm64Resource*>& resources; // the stage's, one per thread: the game's DLL copies, or corners imported from the game (stage.resource)
	LibSm64& game;                         // the game itself: a corner stage's solutions are replayed on it before they count
	const SolutionSet* input;              // nullptr when the stage has no input
};

struct StageType
{
	const char* name;
	const char* description;
	SolutionSet (*run)(StageContext&);
};

const std::vector<StageType>& StageTypes();
const StageType* FindStageType(const std::string& name);

// Runs the stage named by context.stage.type; throws on an unknown type.
SolutionSet RunStage(StageContext& context);

// The roughTargetAngle after a crossing an oscillation stage in this corner calls "far"
// (firstCrossingDirection, lastCrossingDirection): the crossing that runs toward the corner
// the squish edge is at, which follows from the config's top-level "targetEdge". A config
// that states no target edge has the far crossing at the angle A of the corner, as before
// the setting existed.
int16_t FarCrossingAngle(const PipelineConfig& pipeline, int quadrant);

// Replays every solution on the stage's first resource (a game copy, or a corner) and writes
// <outputDirectory>/m64/<stage>/<index>_<normal>_<speed>.m64.
void ExportSolutionSet(const StageContext& context, const SolutionSet& set);

// What a stage on the corner starts from: the corner's level, read from the game once per
// run (pass the pointer back in for the next stage), and a state with the stage's objects,
// both exported by a script that plays the game to the stage's start frame. Every thread's
// corner loads a copy of the state (main.cpp).
struct ImportedCorner
{
	std::shared_ptr<const BitfsCornerLevel> level;
	ImportedSave<Sm64Mem> state;
};
ImportedCorner ImportCorner(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, std::shared_ptr<const BitfsCornerLevel> level);

// A corner stage's solutions replayed on the game and on a corner, and what the stages
// read compared at the end of each: Mario's position, speed, action, facing and floor
// height, and the pyramid's normal. A solution that differs is dropped, with a line saying
// which and how. Returns the number dropped.
size_t VerifyOnGame(const StageContext& context, SolutionSet& set);

// The bully pushes that cancel each squish of an ending's solutions (ROADMAP 4.31; docs/
// solutions-database.md, "The bully pushes are stored"). Every solution is replayed on the
// stage's own resources, the corners of a stage on the corner or the game's copies of a
// stage on the game, split among them with a thread for each, and on the frame before its
// squish the export's probe (BitfsScEndingPushes) plays every placement of the bully. Each
// solution gets the pushes that cancel its squish, by their numbers in the table of pushes,
// and the metrics pushCount, pushShortest and pushLongest (the distances in units) and
// placementsPlayed. The replay plays the kind of resource the search ran on, so a squish it
// does not cancel as the search recorded (the first push that cancels it another than the
// search's, or Mario's speed or height after it another) is a desync (AGENTS.md, hard rule
// 1), and it throws.
void WorkOutPushes(const StageContext& context, SolutionSet& set);

// The pushes that cancel a row's squish (`bitfs-turn --export-row ... --push`): the row's one
// solution played on the game from its set's start frame of `movie`, and every placement of
// the bully played on the frame its inputs end on, with the probe of the ending stage `stage`
// as `pipeline` gives it and the geometry of the row's setup. `input` is the stage's input,
// the hand-overs its run read, for settings that name it (`input:<metric>`, StageArgs.hpp);
// null for a stage without one. In the order the probe plays them, each with where the bully
// was written and Mario a frame after it.
std::vector<BitfsScEndingPushes::Push> RowPushes(LibSm64& game, const PipelineConfig& pipeline, const StageConfig& stage, const std::filesystem::path& movie, const SolutionSet& row, const SolutionSet* input);

// A squish cancel's row back to its movie (`bitfs-turn --export-row`; docs/solutions-
// database.md, "Getting a row's movie"). `row` holds one solution: its inputs from the set's
// start frame and, as its metrics, the state the database keeps of it. They are played on
// the game from that frame of `movie`, and the state at their end is compared bit for bit
// with the row's (ExportRow, ExportSolutions.hpp), on the pyramid the set's setup names (84
// without one). The movie is written to `out` only when they are the same. Returns what
// kept it from being written, a line each; empty when it was written.
std::vector<std::string> ExportRowMovie(LibSm64& game, const std::filesystem::path& movie, const SolutionSet& row, const std::filesystem::path& out);

// One of a stage's squish cancels made into its movie (`bitfs-turn --export-solution`, a
// rerun's way to a row's movie; docs/solutions-database.md, "Getting a row's movie"): the
// solution at `ordinal` in `set`, from 0 in the order the stage saved them, written and
// checked as ExportRowMovie writes and checks a row, against the state the solution records.
// Returns what kept the movie from being written, a line each; empty when it was written.
std::vector<std::string> ExportSolutionMovie(LibSm64& game, const std::filesystem::path& movie, const SolutionSet& set, size_t ordinal, const std::filesystem::path& out);
