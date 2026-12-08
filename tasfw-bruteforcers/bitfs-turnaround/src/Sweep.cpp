#include "Sweep.hpp"
#include "StageArgs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

using nlohmann::ordered_json;
namespace fs = std::filesystem;

namespace
{
	// A tilt this near an end of its window is refused. The stages compare the tilt, a sum
	// of two floats, with the window's ends as floats, and so near an end the comparison
	// could go either way.
	constexpr double EdgeTolerance = 1e-6;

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
}

std::vector<SweepRun> PlanSweep(const PipelineConfig& pipeline)
{
	if (!pipeline.sweep)
		ConfigError("the config has no \"sweep\"");
	const SweepConfig& sweep = *pipeline.sweep;
	const double targetTilt = std::abs(*pipeline.targetNx) + std::abs(*pipeline.targetNz); // Parse checked the target is there

	std::vector<SweepRun> runs;
	bool anyMoved = false;
	for (int i = 0;; i++)
	{
		const double window = Rounded(sweep.minWindow + i * SweepWindowWidth);
		if (window > sweep.maxWindow + EdgeTolerance)
			break;
		// The window target: the target's tilt plus the multiple of the width that puts it in
		// this window.
		const double target = targetTilt + SweepWindowWidth * std::ceil((window - targetTilt) / SweepWindowWidth);
		const int reach = sweep.spacing > 0 ? int(std::ceil(SweepWindowWidth / sweep.spacing)) : 0;
		for (int k = -reach; k <= reach; k++)
		{
			const double shift = k * sweep.spacing;
			const double tilt = target + shift;
			const double top = window + SweepWindowWidth;
			if (std::abs(tilt - window) < EdgeTolerance || std::abs(tilt - top) < EdgeTolerance)
				ConfigError("the sweep would test the tilt " + Number(tilt, 9, true) + ", which is an end of its window, " + Number(window, 6, true) + " to "
					+ Number(top, 6, true) + ". A stage compares the tilt with the window's ends as floats, so there it could count as inside or as outside. "
					+ "Move \"minWindow\" or change \"spacing\" so that no tested tilt is an end of a window");
			if (tilt < window || tilt > top)
				continue;

			SweepRun run;
			run.window = window;
			run.target = target;
			run.tilt = tilt;
			run.targetNx = *pipeline.targetNx;
			run.targetNz = *pipeline.targetNz;
			if (k != 0)
			{
				// A higher tilt moves the axis away from 0, a lower one toward it.
				double& moved = sweep.axis == "x" ? run.targetNx : run.targetNz;
				if (!(std::abs(moved) + shift > 0))
					ConfigError("the sweep would move \"targetN" + sweep.axis + "\" by " + Number(shift, 9, true) + " to test the tilt " + Number(tilt, 9, true)
						+ ", which takes that axis of the target normal to 0 or past it");
				moved = Rounded(moved < 0 ? moved - shift : moved + shift);
				anyMoved = true;
			}
			runs.push_back(std::move(run));
		}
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
	// its window's floor and its tilt.
	const size_t digits = std::max<size_t>(2, std::to_string(runs.size()).size());
	const int tiltDecimals = sweep.spacing > 0 && sweep.spacing < 1e-4 ? 6 : 4;
	for (size_t i = 0; i < runs.size(); i++)
	{
		// Padded by hand: GCC 14 warns that snprintf's "%0*zu" may be truncated (-Wformat-truncation).
		std::string number = std::to_string(i + 1);
		number.insert(0, digits - number.size(), '0');
		runs[i].name = number + "-w" + Number(runs[i].window, 6, true) + "-t" + Number(runs[i].tilt, tiltDecimals, false);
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
		// The viewer has a tab for each stage of each run; the run's name tells them apart.
		if (stage.contains("visualize"))
			stage["visualize"]["title"] = run.name + " " + stage["visualize"].value("title", name);
	}

	config["sweepRun"] = { { "sweep", sweep }, { "run", run.name }, { "window", run.window }, { "tilt", Rounded(run.tilt) } };
	return config;
}
