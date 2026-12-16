#include "Sweep.hpp"
#include "StageArgs.hpp"

#include <BitFsObjects.hpp>
#include <Scattershot_BitfsDr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

using nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace
{
	// A tilt a crossing can have that is this near an end of a stage's window is refused,
	// and so is a difference this near a stage's setting. The stages compare the tilt, a sum
	// of two floats, with the window's ends as floats, and so near an end the comparison
	// could go either way.
	constexpr double EdgeTolerance = 1e-6;

	// How far outside the sweep's range a tilt may be and still count as in it. The config's
	// numbers have nine decimals, and a tilt worked out from them differs from the number a
	// person would write for it only by what a double's sum leaves, far less than this. So
	// "minTilt" and "maxTilt" set to a tilt's own nine decimals take that tilt in.
	constexpr double RangeTolerance = 1e-9;

	// A sum of the config's numbers without the last digits a binary sum leaves (0.57 + 0.06
	// is 0.6300000000000001), so that a run's config shows the number that was meant.
	double Rounded(double value)
	{
		return std::round(value * 1e12) / 1e12;
	}

	// A number with at most `decimals` decimals; `trim` drops the zeros at its end.
	std::string Number(double value, int decimals, bool trim)
	{
		char text[32];
		std::snprintf(text, sizeof(text), "%.*f", decimals, value);
		std::string number = text;
		if (trim && number.find('.') != std::string::npos)
		{
			number.erase(number.find_last_not_of('0') + 1);
			if (number.back() == '.')
				number.pop_back();
		}
		return number;
	}

	// The first axis difference a crossing can have at or above `setting`, whichever axis is
	// the larger: the target normal's own |nZ| - |nX| plus a multiple of the step, or the
	// same with the sign turned. A setting that is one of them counts as at it.
	double LowestDifference(double setting, double targetDiff)
	{
		double lowest = 2;
		for (const double lattice : { targetDiff, -targetDiff })
			lowest = std::min(lowest, lattice + SweepAxisDiffStep * std::ceil((setting - lattice) / SweepAxisDiffStep - EdgeTolerance));
		return lowest;
	}

	// The lava check of one run (SweepHandOverHeight): the highest hand-over of each stage it
	// applies to, and whether the run is skipped.
	void CheckLava(const PipelineConfig& pipeline, SweepRun& run)
	{
		const double targetDiff = std::abs(*pipeline.targetNz) - std::abs(*pipeline.targetNx); // the same in every run: both axes move alike
		const std::vector<std::pair<std::string, double>> diffs = SweepStageAxisDiffs(pipeline, run);
		// Not a structured binding: a lambda below captures the stage's name, which Clang 18
		// refuses with -fopenmp (docs/compilers.md).
		for (const auto& entry : SweepStageFloors(pipeline, run))
		{
			const std::string& name = entry.first;
			const double floor = entry.second;
			const StageConfig& stage = *pipeline.FindStage(name);
			const StageConfig* input = stage.input ? pipeline.FindStage(*stage.input) : nullptr;
			if (stage.type != "dr-oscillations" || !input || input->type != "dr-oscillations")
				continue;

			// The stage's difference: the run's, when the sweep sets it, or its own (0: none). A
			// setting the stage reads from its input at run time ("input:<metric>") is not
			// known before the run, and the stage is then not checked; the same for its pyramid.
			// A setting of the wrong kind is left to the stage, which refuses it when it starts.
			nlohmann::json setting = 0;
			const auto swept = std::find_if(diffs.begin(), diffs.end(), [&](const auto& entry) { return entry.first == name; });
			if (swept != diffs.end())
				setting = swept->second;
			else
			{
				const nlohmann::json specs = stage.args.value("normalSpecs", nlohmann::json::object());
				if (specs.is_object() && specs.contains("minCrossingAxisDiff"))
					setting = specs.at("minCrossingAxisDiff");
			}
			const nlohmann::json platformArg = stage.args.value("platform", nlohmann::json(84));
			if (!setting.is_number() || !platformArg.is_number())
				continue;

			// The pyramid the stage works on.
			const int platform = platformArg.get<int>();
			const auto pyramid = std::find_if(BitFsExpectedObjects.begin(), BitFsExpectedObjects.end(),
				[&](const ExpectedObject& object) { return object.slot == platform && std::string_view(object.behavior) == "bhvBitfsTiltingInvertedPyramid"; });
			if (pyramid == BitFsExpectedObjects.end())
				ConfigError("stage \"" + name + "\" names \"platform\" " + std::to_string(platform) + ", which is no tilting pyramid's slot (BitFsObjects.hpp), so the sweep's lava check has no pyramid to measure");

			SweepHandOverHeight check;
			check.stage = name;
			check.tilt = Rounded(run.tilt + SweepWindowWidth * std::ceil((floor - run.tilt) / SweepWindowWidth - EdgeTolerance)); // the one tilt the stage's window holds
			check.difference = Rounded(LowestDifference(setting.get<double>(), targetDiff));
			// |nX| and |nZ| are half the tilt less and plus half the difference, the one way
			// round or the other: the squares add up to the same.
			const double lesser = (check.tilt - check.difference) / 2; // not "small": the Windows headers define that
			if (lesser > 0)
				check.height = std::round(1000.0 * BitfsDrMetrics::EquilibriumClearance(float(lesser), float(check.tilt - lesser), pyramid->homeY)) / 1000.0;
			if (!check.height || *check.height < -*pipeline.sweep->skipUnderLava)
				run.skipped = true;
			run.heights.push_back(std::move(check));
		}
	}
}

std::vector<SweepRun> PlanSweep(const PipelineConfig& pipeline)
{
	if (!pipeline.sweep)
		ConfigError("the config has no \"sweep\"");
	const SweepConfig& sweep = *pipeline.sweep;
	const double targetTilt = std::abs(*pipeline.targetNx) + std::abs(*pipeline.targetNz); // Parse checked the target is there

	// The axis differences each tilt is run at, from the lowest up; one run with the stages'
	// own settings when the sweep has no range of them.
	std::vector<std::optional<double>> diffs;
	if (sweep.axisDiffs.empty())
		diffs.emplace_back();
	for (int j = 0; !sweep.axisDiffs.empty(); j++)
	{
		const double diff = Rounded(sweep.minAxisDiff + j * SweepAxisDiffStep);
		if (diff > sweep.maxAxisDiff + EdgeTolerance)
			break;
		// The differences a crossing can have are the target normal's own, |nZ| - |nX|, plus
		// a multiple of 0.02 where |nZ| is the larger axis, and the same with the sign turned
		// where |nX| is. A run at another tilt moves both axes alike, so they are the same in
		// every run. A stage compares a crossing's difference with its setting as floats, so
		// a setting on one of them could count that crossing in or out.
		const double targetDiff = std::abs(*pipeline.targetNz) - std::abs(*pipeline.targetNx);
		for (const auto& [stage, offset] : sweep.axisDiffs)
		{
			const double value = Rounded(diff + offset);
			if (value < 0)
				ConfigError("the sweep would set \"minCrossingAxisDiff\" of stage \"" + stage + "\" to " + Number(value, 9, true) + ", under 0. Raise \"minAxisDiff\" or the stage's offset in \"axisDiffs\"");
			for (const double lattice : { targetDiff, -targetDiff })
			{
				if (std::abs(std::remainder(value - lattice, SweepAxisDiffStep)) < EdgeTolerance)
					ConfigError("the sweep would set \"minCrossingAxisDiff\" of stage \"" + stage + "\" to " + Number(value, 9, true)
						+ ", which is a difference a crossing can have under the target normal. The stage compares a crossing's difference with its setting as floats, "
						+ "so there a crossing could count as at the setting or under it. Move \"minAxisDiff\" or the stage's offset in \"axisDiffs\" off it");
			}
		}
		diffs.emplace_back(diff);
	}

	// A run's window is its tilt's own, half the width to either side, and a stage's is that
	// moved by the stage's offset. The tilts a crossing of the run can have lie the width
	// apart from the run's tilt, so an offset of half the width, or that plus a multiple of
	// the width, would put one of them on an end of the stage's window.
	const double half = SweepWindowWidth / 2;
	for (const auto& [stage, offset] : sweep.windows)
	{
		if (std::abs(std::remainder(offset - half, SweepWindowWidth)) < EdgeTolerance)
			ConfigError("\"" + stage + "\" in sweep.windows is " + Number(offset, 9, true) + ", which puts an end of the stage's window on a tilt a crossing can have: a run's window goes from "
				+ Number(half, 6, true) + " under its tilt to " + Number(half, 6, true) + " over it, and the stage's is that moved by its offset. The stage compares the tilt with the window's ends as floats, "
				+ "so there it could count as inside or as outside. Use an offset that is not " + Number(half, 6, true) + " plus a multiple of " + Number(SweepWindowWidth, 6, true));
	}

	// The tilts a run can test, from the lowest up: every target tilt, which is the target
	// normal's own tilt plus a multiple of the width, and with a spacing the tilts a multiple
	// of it from that target tilt, up to halfway to the next one. A tilt halfway between two
	// target tilts is the lower one's, with the tilt raised. A run is made at each of them
	// from "minTilt" to "maxTilt", both included: the range only chooses among the tilts,
	// and no stage compares a tilt with its ends.
	const int reach = sweep.spacing > 0 ? int(std::floor(half / sweep.spacing + RangeTolerance)) : 0;
	const bool reachesHalfway = reach > 0 && std::abs(reach * sweep.spacing - half) < RangeTolerance;
	const int first = int(std::floor((sweep.minTilt - targetTilt) / SweepWindowWidth)) - 1;
	const int last = int(std::ceil((sweep.maxTilt - targetTilt) / SweepWindowWidth)) + 1;
	// The nearest such tilt under the range and over it, for the message when the range holds
	// none. The loop goes a whole width past either end of the range, so it finds both. Plain
	// numbers and a flag, not optionals: GCC warns that an optional it cannot see set may be
	// read uninitialized (-Wmaybe-uninitialized).
	double below = 0, above = 0;
	bool foundAbove = false;
	std::vector<SweepRun> runs;
	bool anyMoved = false;
	for (int j = first; j <= last; j++)
	{
		const double target = Rounded(targetTilt + j * SweepWindowWidth);
		for (int k = reachesHalfway ? 1 - reach : -reach; k <= reach; k++)
		{
			const double shift = k * sweep.spacing;
			const double tilt = Rounded(target + shift);
			if (tilt < sweep.minTilt - RangeTolerance)
			{
				below = tilt;
				continue;
			}
			if (tilt > sweep.maxTilt + RangeTolerance)
			{
				if (!foundAbove)
					above = tilt;
				foundAbove = true;
				continue;
			}

			SweepRun run;
			run.window = Rounded(tilt - half);
			run.target = target;
			run.tilt = tilt;
			run.targetNx = *pipeline.targetNx;
			run.targetNz = *pipeline.targetNz;
			if (k != 0)
			{
				// Both axes by half the shift (the maintainer, 2026-12-08): the tilt moves by the
				// shift, and the difference between the axes does not, so a difference setting
				// asks for the same crossings at every tilt. A higher tilt moves the axes away
				// from 0, a lower one toward it.
				for (const char axis : { 'x', 'z' })
				{
					double& moved = axis == 'x' ? run.targetNx : run.targetNz;
					if (!(std::abs(moved) + shift / 2 > 0))
						ConfigError(std::string("the sweep would move \"targetN") + axis + "\" by " + Number(shift / 2, 9, true) + " to test the tilt " + Number(tilt, 9, true)
							+ ", which takes that axis of the target normal to 0 or past it");
					moved = Rounded(moved < 0 ? moved - shift / 2 : moved + shift / 2);
				}
				anyMoved = true;
			}
			for (const std::optional<double>& diff : diffs)
			{
				run.axisDiff = diff;
				runs.push_back(run);
			}
		}
	}
	if (runs.empty())
	{
		std::string range = "\"minTilt\" " + Number(sweep.minTilt, 9, true) + " to \"maxTilt\" " + Number(sweep.maxTilt, 9, true);
		ConfigError("the sweep's range of tilts, " + range + ", holds no tilt a run can test. The nearest are " + Number(below, 9, true) + " below it and " + Number(above, 9, true)
			+ " above it. A run can test the target normal's own tilt, " + Number(targetTilt, 9, true) + ", plus a multiple of " + Number(SweepWindowWidth, 6, true)
			+ (sweep.spacing > 0 ? ", and the tilts a multiple of the spacing, " + Number(sweep.spacing, 9, true) + ", from one of those" : std::string())
			+ ". Widen the range to take one in, or give one as both \"minTilt\" and \"maxTilt\"");
	}

	// A stage's own target normal stands in for the top level's, so a moved target would not
	// reach that stage.
	if (anyMoved)
	{
		for (const StageConfig& stage : pipeline.stages)
		{
			if (stage.args.contains("targetNx") || stage.args.contains("targetNz"))
				ConfigError("stage \"" + stage.name + "\" names a target normal of its own, and the sweep's \"spacing\" asks for runs that move the top level's target normal, "
					"which that stage would not follow. Take the stage's \"targetNx\" and \"targetNz\" out, or set the sweep's \"spacing\" to 0");
		}
	}

	// A run's name: its number, with zeros in front so the folders sort in the runs' order,
	// its tilt and its axis difference.
	const size_t digits = std::max<size_t>(2, std::to_string(runs.size()).size());
	const int tiltDecimals = sweep.spacing > 0 && sweep.spacing < 1e-4 ? 6 : 4;
	for (size_t i = 0; i < runs.size(); i++)
	{
		// Padded by hand: GCC 14 warns that snprintf's "%0*zu" may be truncated (-Wformat-truncation).
		std::string number = std::to_string(i + 1);
		number.insert(0, digits - number.size(), '0');
		runs[i].name = number + "-t" + Number(runs[i].tilt, tiltDecimals, false);
		if (runs[i].axisDiff)
			runs[i].name += "-d" + Number(*runs[i].axisDiff, 6, true);
	}

	// The lava check (README.md, "Sweeps"): which runs cannot hand over above the lava.
	if (sweep.skipUnderLava)
	{
		for (SweepRun& run : runs)
			CheckLava(pipeline, run);
	}
	return runs;
}

std::vector<std::pair<std::string, double>> SweepStageFloors(const PipelineConfig& pipeline, const SweepRun& run)
{
	std::vector<std::pair<std::string, double>> floors;
	for (const auto& [stage, offset] : pipeline.sweep->windows)
		floors.emplace_back(stage, Rounded(run.window + offset));
	return floors;
}

std::vector<std::pair<std::string, double>> SweepStageAxisDiffs(const PipelineConfig& pipeline, const SweepRun& run)
{
	std::vector<std::pair<std::string, double>> diffs;
	if (run.axisDiff)
	{
		for (const auto& [stage, offset] : pipeline.sweep->axisDiffs)
			diffs.emplace_back(stage, Rounded(*run.axisDiff + offset));
	}
	return diffs;
}

ordered_json SweepRunConfig(const ordered_json& root, const PipelineConfig& pipeline, const SweepRun& run, const std::string& sweep)
{
	// "baseDirectory" first, where the build writes it into the copy beside the executable
	// and where scripts/sc_db.py looks for it to leave it out of the config it stores. It is
	// the one folder of this machine the config names. No "outputDirectory": a sweep's run
	// writes into the folder its config is in (PipelineConfig::Parse).
	ordered_json config = ordered_json::object();
	config["baseDirectory"] = fs::absolute(pipeline.baseDirectory).lexically_normal().generic_string();
	for (const auto& item : root.items())
	{
		if (item.key() != "baseDirectory" && item.key() != "outputDirectory" && item.key() != "sweep" && item.key() != "sweepRun")
			config[item.key()] = item.value();
	}
	config["targetNx"] = run.targetNx;
	config["targetNz"] = run.targetNz;

	const std::vector<std::pair<std::string, double>> floors = SweepStageFloors(pipeline, run);
	const std::vector<std::pair<std::string, double>> diffs = SweepStageAxisDiffs(pipeline, run);
	for (ordered_json& stage : config["stages"])
	{
		const std::string name = stage.at("name").get<std::string>();
		for (const auto& [swept, floor] : floors)
		{
			if (swept != name)
				continue;
			if (stage.at("type").get<std::string>() == "are-fixer")
				stage["args"]["minXzSum"] = floor;
			else
			{
				ordered_json& specs = stage["args"]["normalSpecs"];
				specs["startXzSum"] = floor;
				specs["minXzSum"] = floor;
				specs["maxExitXzSum"] = Rounded(floor + SweepWindowWidth);
			}
		}
		for (const auto& [swept, diff] : diffs)
		{
			if (swept == name)
				stage["args"]["normalSpecs"]["minCrossingAxisDiff"] = diff;
		}
		// The viewer has a tab for each stage of each run; the run's name tells them apart.
		if (stage.contains("visualize"))
			stage["visualize"]["title"] = run.name + " " + stage["visualize"].value("title", name);
	}

	config["sweepRun"] = { { "sweep", sweep }, { "run", run.name }, { "tilt", run.tilt } };
	if (run.axisDiff)
		config["sweepRun"]["axisDiff"] = *run.axisDiff;
	return config;
}
