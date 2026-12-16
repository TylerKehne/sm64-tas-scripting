#include "PipelineConfig.hpp"
#include "StageArgs.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>

using nlohmann::json;
namespace fs = std::filesystem;

namespace
{
	template <class T>
	T Require(const json& object, const char* key, const std::string& where)
	{
		if (!object.contains(key))
			ConfigError(std::string("missing \"") + key + "\" in " + where);
		try
		{
			return object.at(key).get<T>();
		}
		catch (const json::exception& e)
		{
			ConfigError(std::string("\"") + key + "\" in " + where + ": " + e.what());
		}
	}

	template <class T>
	T Optional(const json& object, const char* key, T fallback, const std::string& where)
	{
		return object.contains(key) ? Require<T>(object, key, where) : fallback;
	}
}

Configuration DefaultScattershotConfiguration()
{
	Configuration config {};
	config.StartFrame = -1;
	config.PelletMaxScripts = 20;
	config.PelletMaxFrameDistance = 50;
	config.MaxBlocks = 1000000;
	config.TotalThreads = 1;
	config.MaxShots = 3000;
	config.PelletsPerShot = 200;
	config.ShotsPerUpdate = 10;
	config.StartFromRootEveryNShots = 100;
	config.MaxConsecutiveFailedPellets = 10;
	config.MaxSolutions = 100;
	config.Seed = 6;
	config.FitnessTieGoesToNewBlock = false;
	config.Deterministic = false;
	config.CsvSamplePeriod = -1; // no CSV unless the config asks for one
	return config;
}

void ApplyScattershotOverrides(Configuration& config, const json& overrides, const std::string& where)
{
	if (overrides.is_null())
		return;
	RejectUnknownKeys(overrides,
		{ "pelletMaxScripts", "pelletMaxFrameDistance", "maxBlocks", "maxShots", "pelletsPerShot", "shotsPerUpdate",
			"startFromRootEveryNShots", "maxConsecutiveFailedPellets", "maxSolutions", "seed", "fitnessTieGoesToNewBlock",
			"deterministic", "csvSamplePeriod" },
		where);

	auto set = [&](const char* key, auto& field)
	{
		using Field = std::remove_reference_t<decltype(field)>;
		if (overrides.contains(key))
			field = Require<Field>(overrides, key, where);
	};
	set("pelletMaxScripts", config.PelletMaxScripts);
	set("pelletMaxFrameDistance", config.PelletMaxFrameDistance);
	set("maxBlocks", config.MaxBlocks);
	set("maxShots", config.MaxShots);
	set("pelletsPerShot", config.PelletsPerShot);
	set("shotsPerUpdate", config.ShotsPerUpdate);
	set("startFromRootEveryNShots", config.StartFromRootEveryNShots);
	set("maxConsecutiveFailedPellets", config.MaxConsecutiveFailedPellets);
	set("maxSolutions", config.MaxSolutions);
	set("seed", config.Seed);
	set("fitnessTieGoesToNewBlock", config.FitnessTieGoesToNewBlock);
	set("deterministic", config.Deterministic);
	set("csvSamplePeriod", config.CsvSamplePeriod);
}

PipelineConfig PipelineConfig::Load(const fs::path& file)
{
	std::ifstream stream(file);
	if (!stream)
		ConfigError("cannot read " + file.string());
	if (stream.peek() == std::ifstream::traits_type::eof())
		ConfigError(file.string() + " is empty");

	json root;
	try
	{
		// Comments (// and /* */) are allowed and ignored, so the committed config can say
		// what each parameter controls next to it.
		root = json::parse(stream, nullptr, true, true);
	}
	catch (const json::exception& e)
	{
		ConfigError(file.string() + ": " + e.what());
	}
	PipelineConfig pipeline = Parse(root, fs::absolute(file).parent_path());

	// The movie says which game the pipeline runs: {version} in dllPattern, and what the
	// resources are declared to be. A missing movie is reported later (CheckInputsExist).
	if (fs::exists(pipeline.m64))
	{
		M64 movie(pipeline.m64);
		if (movie.load())
			pipeline.countryCode = movie.metadata.countryCode;
	}
	return pipeline;
}

// A "visualize" block, the top level's defaults or a stage's own: the viewer's parameters
// (Visualization.hpp), checked key by key before the merged block becomes a Visualization.
static void CheckVisualizeKeys(const json& block, const std::string& where)
{
	RejectUnknownKeys(block,
		{ "title", "interpreter", "x", "y", "angle", "speed", "binX", "binY", "binAngle", "binSpeed", "filters", "categorical", "view" }, where);
	if (block.contains("categorical"))
	{
		const json& categorical = block.at("categorical");
		if (!categorical.is_array() || !std::all_of(categorical.begin(), categorical.end(), [](const json& name) { return name.is_string(); }))
			ConfigError("\"categorical\" in " + where + " must be an array of column names (the columns the viewer filters by value)");
	}
	if (block.contains("filters"))
	{
		if (!block.at("filters").is_array())
			ConfigError("\"filters\" in " + where + " must be an array of { column, min, max }");
		for (const json& filter : block.at("filters"))
		{
			if (!filter.is_object())
				ConfigError("\"filters\" in " + where + " must be an array of { column, min, max }");
			RejectUnknownKeys(filter, { "column", "min", "max" }, where + ".filters");
		}
	}
	if (block.contains("view"))
	{
		const json& view = RequireObject(block, "view", where);
		RejectUnknownKeys(view, { "x", "y", "width", "height" }, where + ".view");
		for (const char* key : { "x", "y", "width", "height" })
		{
			if (!view.contains(key) || !view.at(key).is_number())
				ConfigError(std::string("\"view\" in ") + where + " needs a number \"" + key + "\" (a width-by-height window centered on x, y)");
		}
		if (view.at("width").get<double>() <= 0 || view.at("height").get<double>() <= 0)
			ConfigError("\"view\" in " + where + " must have a positive width and height");
	}
}

// An "objects" list, the top level's or a stage's own: the corner's objects by name.
static BitfsCornerObjects ParseObjects(const json& parent, const std::string& where)
{
	const json& list = parent.at("objects");
	if (!list.is_array())
		ConfigError("\"objects\" in " + where + " must be an array of \"pyramid\", \"otherPyramid\", \"trackPlatform\" and \"bully\" ([] for Mario alone)");
	BitfsCornerObjects objects;
	for (const json& object : list)
	{
		std::string name = object.is_string() ? object.get<std::string>() : "";
		if (name == "pyramid")
			objects.pyramid = true;
		else if (name == "otherPyramid")
			objects.otherPyramid = true;
		else if (name == "trackPlatform")
			objects.trackPlatform = true;
		else if (name == "bully")
			objects.bully = true;
		else
			ConfigError("\"objects\" in " + where + ": \"" + name + "\" is not one of \"pyramid\", \"otherPyramid\", \"trackPlatform\", \"bully\"");
	}
	return objects;
}

PipelineConfig PipelineConfig::Parse(const json& root, const fs::path& configDirectory)
{
	RejectUnknownKeys(root, { "baseDirectory", "resources", "m64", "outputDirectory", "visualizer", "publish", "visualize", "scattershot", "objects", "targetEdge", "targetNx", "targetNz", "sweep", "sweepRun", "stages", "start" }, "the top level");

	PipelineConfig pipeline;
	pipeline.baseDirectory = root.contains("baseDirectory")
		? fs::path(Require<std::string>(root, "baseDirectory", "the top level"))
		: configDirectory;

	const json& resources = RequireObject(root, "resources", "the top level");
	RejectUnknownKeys(resources, { "dllDirectory", "dllPattern", "threads", "saveMode", "costModel", "savestateBudgetMB" }, "resources");
	pipeline.dllDirectory = pipeline.Resolve(Require<std::string>(resources, "dllDirectory", "resources"));
	pipeline.dllPattern = Optional<std::string>(resources, "dllPattern", "sm64_{version}_{}.dll", "resources");
	pipeline.threads = Optional<int>(resources, "threads", 1, "resources");
	std::string saveMode = Optional<std::string>(resources, "saveMode", LibSm64::SaveModeName(LibSm64SaveMode::Dirty), "resources");
	if (!LibSm64::ParseSaveMode(saveMode, pipeline.saveMode))
		ConfigError("\"saveMode\" in resources must be \"full\", \"fixed\" or \"dirty\", not \"" + saveMode + "\"");
	pipeline.costModel = Optional<bool>(resources, "costModel", true, "resources");
	pipeline.savestateBudgetMB = Optional<int64_t>(resources, "savestateBudgetMB", 8192, "resources");
	if (pipeline.savestateBudgetMB < 1)
		ConfigError("\"savestateBudgetMB\" in resources must be at least 1");
	if (pipeline.threads < 1)
		ConfigError("\"threads\" in resources must be at least 1");
	if (pipeline.threads > 1 && pipeline.dllPattern.find("{}") == std::string::npos)
		ConfigError("\"dllPattern\" in resources needs a {} placeholder when threads > 1 (one DLL copy per thread)");

	pipeline.m64 = pipeline.Resolve(Require<std::string>(root, "m64", "the top level"));
	// A sweep's run (a config with "sweepRun") that names no output directory writes into the
	// folder its config is in. The sweep writes its runs' configs that way: a run's folder can
	// then be moved or copied whole, and the config a run publishes names no folder of the
	// machine that made it.
	pipeline.outputDirectory = root.contains("sweepRun") && !root.contains("outputDirectory")
		? configDirectory.lexically_normal()
		: pipeline.Resolve(Optional<std::string>(root, "outputDirectory", ".", "the top level"));
	if (root.contains("visualizer"))
		pipeline.visualizer = pipeline.Resolve(Require<std::string>(root, "visualizer", "the top level"));
	if (root.contains("publish"))
		pipeline.publish = pipeline.Resolve(Require<std::string>(root, "publish", "the top level"));
	pipeline.visualizeDefaults = root.value("visualize", json::object());
	if (root.contains("visualize"))
		CheckVisualizeKeys(pipeline.visualizeDefaults, "visualize");

	pipeline.scattershotDefaults = root.value("scattershot", json());
	{
		Configuration probe = DefaultScattershotConfiguration();
		ApplyScattershotOverrides(probe, pipeline.scattershotDefaults, "scattershot");
	}

	// The corner's objects for every stage that runs on the corner, stated once (the
	// maintainer, 2026-11-24: they are the same for every stage, so one place to change).
	if (root.contains("objects"))
		pipeline.objects = ParseObjects(root, "the top level");

	// The squish edge the setup targets, stated once (the maintainer, 2026-11-24: the same
	// stages serve either edge, and one setting chooses it): the axis the edge runs along,
	// "x" (uscx) or "z" (uscz). The oscillation stages name the chord's far end by it and
	// the ending takes its edge and its corner from it (Stages.cpp).
	if (root.contains("targetEdge"))
	{
		std::string edge = Require<std::string>(root, "targetEdge", "the top level");
		if (edge != "x" && edge != "z")
			ConfigError("\"targetEdge\" at the top level must be \"x\" or \"z\", the axis the squish edge runs along (uscx, uscz), not \"" + edge + "\"");
		pipeline.targetEdge = edge;
	}

	// The setup's target normal, stated once (the maintainer, 2026-12-01: the fixer and the
	// oscillation stages all work toward the same normal, so one place to change). A stage
	// whose args name their own has those instead (Stages.cpp).
	if (root.contains("targetNx") || root.contains("targetNz"))
	{
		if (!root.contains("targetNx") || !root.contains("targetNz"))
			ConfigError("\"targetNx\" and \"targetNz\" at the top level are the two axes of one normal: the config has only one of them");
		pipeline.targetNx = Require<double>(root, "targetNx", "the top level");
		pipeline.targetNz = Require<double>(root, "targetNz", "the top level");
	}

	if (!root.contains("stages") || !root.at("stages").is_array() || root.at("stages").empty())
		ConfigError("\"stages\" must be a non-empty array");

	std::set<std::string> names;
	for (const json& item : root.at("stages"))
	{
		std::string where = "stages[" + std::to_string(pipeline.stages.size()) + "]";
		RejectUnknownKeys(item, { "name", "type", "startFrame", "m64", "input", "scattershot", "args", "select", "replayOnGame", "visualize", "resource", "objects", "lead" }, where);

		StageConfig stage;
		stage.name = Require<std::string>(item, "name", where);
		if (stage.name.empty() || stage.name.find_first_of("/\\:*?\"<>|") != std::string::npos)
			ConfigError("stage name \"" + stage.name + "\" is empty or not usable as a file name");
		if (!names.insert(stage.name).second)
			ConfigError("duplicate stage name \"" + stage.name + "\"");
		where = "stages[" + stage.name + "]";

		stage.type = Require<std::string>(item, "type", where);
		stage.startFrame = Require<int64_t>(item, "startFrame", where);
		if (item.contains("m64"))
			stage.m64 = pipeline.Resolve(Require<std::string>(item, "m64", where));
		if (item.contains("input"))
		{
			stage.input = Require<std::string>(item, "input", where);
			if (*stage.input == stage.name || !names.contains(*stage.input))
				ConfigError("\"input\" of stage \"" + stage.name + "\" must name an earlier stage");
		}
		stage.scattershot = item.value("scattershot", json());
		{
			Configuration probe = DefaultScattershotConfiguration();
			ApplyScattershotOverrides(probe, stage.scattershot, where + ".scattershot");
		}
		stage.args = item.value("args", json::object());
		if (!stage.args.is_object())
			ConfigError("\"args\" in " + where + " must be an object");
		stage.select = item.value("select", json());

		// The resource the stage runs on, and for the corner the objects it has (the stage's
		// own list when it names one, the top level's otherwise), how many frames before the
		// stage's start it is imported, and whether its solutions are replayed on the game.
		stage.resource = Optional<std::string>(item, "resource", "game", where);
		if (stage.resource != "game" && stage.resource != "corner")
			ConfigError("\"resource\" in " + where + " must be \"game\" or \"corner\"");
		if (stage.resource == "corner")
		{
			if (item.contains("objects"))
				stage.objects = ParseObjects(item, where);
			else if (pipeline.objects)
				stage.objects = *pipeline.objects;
			else
				ConfigError("stage \"" + stage.name + "\" runs on the corner and no \"objects\" are named, at the top level or in the stage: an array of \"pyramid\", \"otherPyramid\", \"trackPlatform\" and \"bully\" ([] for Mario alone)");
			stage.lead = Optional<int>(item, "lead", 16, where);
			if (stage.lead < 0 || stage.lead > stage.startFrame)
				ConfigError("\"lead\" in " + where + " must be between 0 and the stage's startFrame");
			stage.replayOnGame = Optional<bool>(item, "replayOnGame", true, where);
		}
		else if (item.contains("objects") || item.contains("lead") || item.contains("replayOnGame"))
			ConfigError("\"objects\", \"lead\" and \"replayOnGame\" in " + where + " apply to a stage with \"resource\": \"corner\"");

		// The run's viewer (ROADMAP 4.4): the plot's columns, bins, filters and view; the top
		// level's "visualize" supplies defaults the stage's block overrides key by key, the script
		// is the pipeline's, the title the stage's name unless given. Only a stage with a CSV, a
		// csvSamplePeriod of 0 or more, shows anything.
		if (item.contains("visualize"))
		{
			const json& visualize = RequireObject(item, "visualize", where);
			std::string visualizeWhere = where + ".visualize";
			CheckVisualizeKeys(visualize, visualizeWhere);
			if (!pipeline.visualizer)
				ConfigError("stage \"" + stage.name + "\" has \"visualize\" but the top level has no \"visualizer\" (the viewer's path, analysis/visualizer.py)");

			json merged = pipeline.visualizeDefaults;
			merged.update(visualize);
			Visualization visualization;
			try
			{
				visualization = merged.get<Visualization>();
			}
			catch (const json::exception& e)
			{
				ConfigError(visualizeWhere + ": " + e.what());
			}
			visualization.script = pipeline.visualizer->string();
			if (visualization.title.empty())
				visualization.title = stage.name;
			stage.visualize = std::move(visualization);
		}

		pipeline.stages.push_back(std::move(stage));
	}

	// A sweep (README.md, "Sweeps"). The block is checked whole whether or not it is enabled,
	// so a mistake in it shows before the day it is turned on.
	if (root.contains("sweep"))
	{
		const json& block = RequireObject(root, "sweep", "the top level");
		// The two settings that were the floors of the lowest and the highest window until
		// 2026-12-15 (the maintainer). A block that still names them is refused with what to
		// write, so that no config makes another sweep than it was written for.
		for (const char* old : { "minWindow", "maxWindow" })
		{
			if (block.contains(old))
				ConfigError("\"" + std::string(old) + "\" in sweep is gone. \"minTilt\" and \"maxTilt\" name the lowest and the highest tilt a run tests, both included, "
					"so the tilts that \"minWindow\" w and \"maxWindow\" W gave are those of \"minTilt\" w and \"maxTilt\" W + 0.02 (README.md, \"Sweeps\")");
		}
		RejectUnknownKeys(block, { "enabled", "name", "minTilt", "maxTilt", "spacing", "windows", "minAxisDiff", "maxAxisDiff", "axisDiffs", "skipUnderLava" }, "sweep");
		SweepConfig sweep;
		sweep.enabled = Require<bool>(block, "enabled", "sweep");
		sweep.name = Require<std::string>(block, "name", "sweep");
		if (sweep.name.empty() || sweep.name.find_first_of("/\\:*?\"<>| ") != std::string::npos)
			ConfigError("\"name\" in sweep, \"" + sweep.name + "\", is empty or not usable as a folder name");
		sweep.minTilt = Require<double>(block, "minTilt", "sweep");
		sweep.maxTilt = Require<double>(block, "maxTilt", "sweep");
		if (!(sweep.minTilt > 0) || !(sweep.maxTilt >= sweep.minTilt) || !(sweep.maxTilt < 2))
			ConfigError("\"minTilt\" and \"maxTilt\" in sweep are the lowest and the highest tilt a run tests, tilts between 0 and 2, the lowest first");
		sweep.spacing = Optional<double>(block, "spacing", 0.0, "sweep");
		if (sweep.spacing != 0 && !(sweep.spacing >= 1e-6))
			ConfigError("\"spacing\" in sweep is a difference of tilt: 0 for the target tilts alone, or 0.000001 and more");
		// The stages a block of the sweep names, each with its offset, in the config's order.
		auto namedStages = [&](const char* key, bool fixerToo, const char* what)
		{
			const json& listed = RequireObject(block, key, "sweep");
			for (const auto& item : listed.items())
			{
				if (!item.key().empty() && item.key()[0] == '_')
					continue;
				if (!names.contains(item.key()))
					ConfigError("\"" + std::string(key) + "\" in sweep names \"" + item.key() + "\", which is no stage of this config");
				if (!item.value().is_number())
					ConfigError("\"" + item.key() + "\" in sweep." + key + " must be a number: the stage's offset from the run's " + what);
			}
			std::vector<std::pair<std::string, double>> stages;
			for (const StageConfig& stage : pipeline.stages)
			{
				if (!listed.contains(stage.name))
					continue;
				if (stage.type != "dr-oscillations" && !(fixerToo && stage.type == "are-fixer"))
					ConfigError("\"" + std::string(key) + "\" in sweep names stage \"" + stage.name + "\", a " + stage.type + " stage: a sweep sets the " + what
						+ " of oscillation stages (dr-oscillations)" + (fixerToo ? " and of the fixer (are-fixer)" : ""));
				stages.emplace_back(stage.name, listed.at(stage.name).get<double>());
			}
			if (stages.empty())
				ConfigError("\"" + std::string(key) + "\" in sweep names no stage, so every run of the sweep would be the same");
			return stages;
		};
		sweep.windows = namedStages("windows", true, "window floor");

		// A range of axis differences: the three keys together, or none of them.
		if (block.contains("minAxisDiff") || block.contains("maxAxisDiff") || block.contains("axisDiffs"))
		{
			sweep.minAxisDiff = Require<double>(block, "minAxisDiff", "sweep");
			sweep.maxAxisDiff = Require<double>(block, "maxAxisDiff", "sweep");
			if (!(sweep.minAxisDiff >= 0) || !(sweep.maxAxisDiff >= sweep.minAxisDiff) || !(sweep.maxAxisDiff < 1))
				ConfigError("\"minAxisDiff\" and \"maxAxisDiff\" in sweep are the lowest and the highest axis difference the runs are made at, from 0 to under 1, the lowest first");
			sweep.axisDiffs = namedStages("axisDiffs", false, "axis difference");
		}
		if (block.contains("skipUnderLava"))
			sweep.skipUnderLava = Require<double>(block, "skipUnderLava", "sweep");
		if (!pipeline.targetNx)
			ConfigError("a sweep needs \"targetNx\" and \"targetNz\" at the top level: the tilts it can test are counted from that normal's own tilt");
		if (sweep.enabled && root.contains("start"))
			ConfigError("\"start\" and an enabled sweep do not go together: every run of a sweep begins at the first stage, in a folder of its own, with no earlier solutions to start from");
		pipeline.sweep = std::move(sweep);
	}

	// What a sweep wrote into this config, which is then one of its runs.
	if (root.contains("sweepRun"))
	{
		const json& block = RequireObject(root, "sweepRun", "the top level");
		// "window": the floor of the run's window, which a sweep wrote until 2026-12-15. It is
		// still allowed, so that a run's config from such a sweep loads.
		RejectUnknownKeys(block, { "sweep", "run", "window", "tilt", "axisDiff" }, "sweepRun");
		pipeline.sweepRun = SweepRunLabel { Require<std::string>(block, "sweep", "sweepRun"), Require<std::string>(block, "run", "sweepRun") };
		if (pipeline.sweep && pipeline.sweep->enabled)
			ConfigError("the config has \"sweepRun\", so it is one run of a sweep, and an enabled \"sweep\" of its own: a sweep's run does not start another sweep");
	}

	if (root.contains("start"))
		pipeline.SetStart(Require<std::string>(root, "start", "the top level"));
	return pipeline;
}

fs::path PipelineConfig::Resolve(const fs::path& path) const
{
	return (path.is_absolute() ? path : baseDirectory / path).lexically_normal();
}

std::string PipelineConfig::ResolvedDllPattern() const
{
	std::string pattern = dllPattern;
	size_t version = pattern.find("{version}");
	if (version != std::string::npos)
		pattern.replace(version, 9, LibSm64::VersionName(countryCode));
	return pattern;
}

std::vector<fs::path> PipelineConfig::DllPaths() const
{
	std::vector<fs::path> paths;
	paths.reserve(size_t(threads));
	std::string pattern = ResolvedDllPattern();
	for (int i = 0; i < threads; i++)
	{
		std::string name = pattern;
		size_t placeholder = name.find("{}");
		if (placeholder != std::string::npos)
			name.replace(placeholder, 2, std::to_string(i));
		paths.push_back(dllDirectory / name);
	}
	return paths;
}

const StageConfig* PipelineConfig::FindStage(const std::string& name) const
{
	for (const StageConfig& stage : stages)
	{
		if (stage.name == name)
			return &stage;
	}
	return nullptr;
}

fs::path PipelineConfig::SolutionsFile(const std::string& stageName) const
{
	return outputDirectory / "solutions" / (stageName + ".json");
}

fs::path PipelineConfig::PassFile(const std::string& stageName, int pass) const
{
	return outputDirectory / "solutions" / (stageName + ".oscillation" + std::to_string(pass) + ".json");
}

fs::path PipelineConfig::RunsDirectory() const
{
	return outputDirectory / "runs";
}

fs::path PipelineConfig::SweepsDirectory() const
{
	return outputDirectory / "sweeps";
}

void PipelineConfig::SetStart(const std::string& spec)
{
	std::string name = spec;
	int pass = 0;
	size_t colon = spec.find(':');
	if (colon != std::string::npos)
	{
		name = spec.substr(0, colon);
		std::string digits = spec.substr(colon + 1);
		if (digits.empty() || digits.size() > 6 || digits.find_first_not_of("0123456789") != std::string::npos)
			ConfigError("\"start\" \"" + spec + "\" must be a stage name, or <stage>:<oscillation> with a whole number");
		pass = std::stoi(digits);
	}
	const StageConfig* stage = FindStage(name);
	if (!stage)
		ConfigError("\"start\" names no configured stage: \"" + name + "\" (see --list)");
	if (pass > 0 && stage->type != "dr-oscillations")
		ConfigError("\"start\" \"" + spec + "\": only a dr-oscillations stage has oscillation passes to start at");
	startStage = name;
	startPass = pass;
}

Configuration PipelineConfig::ScattershotConfiguration(const StageConfig& stage) const
{
	Configuration config = DefaultScattershotConfiguration();
	ApplyScattershotOverrides(config, scattershotDefaults, "scattershot");
	ApplyScattershotOverrides(config, stage.scattershot, "stages[" + stage.name + "].scattershot");
	config.StartFrame = int(stage.startFrame);
	config.TotalThreads = threads;
	config.M64Path = stage.m64 ? *stage.m64 : m64;
	config.CsvOutputDirectory = (RunsDirectory() / "").string(); // Scattershot appends the file name
	config.ResourcePaths = DllPaths();
	return config;
}
