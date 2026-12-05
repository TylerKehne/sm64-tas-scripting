#pragma once
// What a stage produces: one input diff per solution plus named numbers describing it. A
// set is saved as <outputDirectory>/solutions/<stage>.json, so a later stage can be run on
// its own (`bitfs-turn --stage <name>`) against an earlier run's result, and so the numbers a
// later stage needs from an earlier one ("input:<metric>" arguments) travel with the file.
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <tasfw/Inputs.hpp>
#include <tasfw/M64.hpp>

struct SolutionRecord
{
	M64Diff m64Diff;
	std::map<std::string, double> metrics;
	// The bully pushes that cancel the squish, by their numbers in the table of pushes, in
	// ascending order: an ending's solutions, once the pipeline has worked them out
	// (WorkOutPushes, Stages.hpp; ROADMAP 4.31). Absent where they were not worked out. The
	// initializer lets a brace list leave it out (Clang 19's -Wmissing-field-initializers).
	std::optional<std::vector<int32_t>> pushes {};
};

// The setup a stage's solutions are on (AGENTS.md's glossary, "uscx / uscz"): the pyramid's
// gObjectPool slot, the corner the oscillations ran in, 1 to 4, and the squish edge, "x" or
// "z", the axis it runs along. The ending states it; the solutions database files its
// squish cancels by it (docs/solutions-database.md, "The store").
struct SolutionSetup
{
	int pyramid = 84;
	int corner = 0;
	std::string edge;
	bool operator==(const SolutionSetup&) const = default;
};

struct SolutionSet
{
	std::string stage;
	std::string type;
	int64_t startFrame = -1;
	std::vector<SolutionRecord> solutions;
	// What each pass of a staged search found, in order (the dr stage: the leg's pass first,
	// then each oscillation's, the yield before the hand-over trims it); empty for a stage of
	// one pass. The pipeline's tests read the first oscillation's yield from it.
	std::vector<int64_t> passSolutions;
	// The setup, for a stage that states one (the ending); absent for the others.
	std::optional<SolutionSetup> setup;

	// {"stage", "type", "startFrame", "solutions": [{"frames": [[frame, buttons, x, y], ...],
	// "metrics": {name: number}, "pushes": [n, ...] when they were worked out}],
	// "passSolutions": [n, ...] when there were passes, "setup": {"pyramid", "corner", "edge"}
	// when there is one}. Infinite and NaN metrics are written as null and read back as
	// +infinity (JSON has no representation for them).
	nlohmann::json ToJson() const;
	static SolutionSet FromJson(const nlohmann::json& json);
	void Save(const std::filesystem::path& file) const;
	static SolutionSet Load(const std::filesystem::path& file);

	// The first solution's metric, if there is a first solution and it has that metric.
	std::optional<double> Metric(const std::string& name) const;

	// {"sortBy": ["-fSpd", "pyraNormX"], "take": 10}: stable sort by each key in order, later
	// keys breaking ties ("-" prefix for descending), then keep the first `take`. A metric
	// missing from any solution is an error.
	void Select(const nlohmann::json& select, const std::string& where);
};
