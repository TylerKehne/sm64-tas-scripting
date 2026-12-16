#include <doctest/doctest.h>

#include <PipelineConfig.hpp>
#include <Sha256.hpp>
#include <SolutionSet.hpp>
#include <StageArgs.hpp>
#include <Sweep.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

// The bitfs-turn config schema, solution files and argument helpers (ROADMAP 1.4), without
// the game: paths resolve against the file, unknown keys are rejected, solutions round-trip.

using nlohmann::json;
namespace fs = std::filesystem;

namespace
{
	json BaseConfig()
	{
		return json::parse(R"({
			"_comment": "comments are keys starting with an underscore",
			"resources": { "dllDirectory": "../res", "threads": 3, "savestateBudgetMB": 4096 },
			"m64": "../res/movie.m64",
			"outputDirectory": "../analysis",
			"scattershot": { "maxShots": 1234, "seed": 9 },
			"stages": [
				{ "name": "first", "type": "tilt-target", "startFrame": 3330,
				  "scattershot": { "seed": 111, "maxSolutions": 1 }, "args": { "targetNx": -0.1 } },
				{ "name": "second", "type": "sc-ending", "startFrame": 3400, "input": "first", "m64": "other.m64",
				  "select": { "sortBy": ["-fSpd"], "take": 2 } }
			]
		})");
	}

	SolutionRecord Record(uint64_t frame, double fSpd, double nx)
	{
		SolutionRecord record;
		record.m64Diff.frames[frame] = Inputs(uint16_t(frame & 0xFFFF), int8_t(frame % 100), int8_t(-int(frame % 50)));
		record.metrics["fSpd"] = fSpd;
		record.metrics["pyraNormX"] = nx;
		return record;
	}
}

TEST_CASE("Pipeline config resolves paths against its directory and expands the DLL pattern")
{
	PipelineConfig p = PipelineConfig::Parse(BaseConfig(), fs::path("base/cfg"));
	CHECK(p.baseDirectory == fs::path("base/cfg"));
	CHECK(p.dllDirectory.generic_string() == "base/res");
	CHECK(p.m64.generic_string() == "base/res/movie.m64");
	CHECK(p.outputDirectory.generic_string() == "base/analysis");
	CHECK(p.threads == 3);
	CHECK(p.saveMode == LibSm64SaveMode::Dirty);
	CHECK(p.savestateBudgetMB == 4096); // the process cap the threads' resources share (ROADMAP 3.5)
	json noBudget = BaseConfig();
	noBudget["resources"].erase("savestateBudgetMB");
	CHECK(PipelineConfig::Parse(noBudget, fs::path("base/cfg")).savestateBudgetMB == 8192);

	auto dlls = p.DllPaths();
	REQUIRE(dlls.size() == 3);
	CHECK(dlls[0].generic_string() == "base/res/sm64_jp_0.dll");
	CHECK(dlls[2].generic_string() == "base/res/sm64_jp_2.dll");

	// {version} is the movie's game, which Load reads from the header (JP until it does).
	p.countryCode = CountryCode::SUPER_MARIO_64_U;
	CHECK(p.ResolvedDllPattern() == "sm64_us_{}.dll");
	CHECK(p.DllPaths()[1].generic_string() == "base/res/sm64_us_1.dll");
	p.dllPattern = "sm64_jp_{}.so";
	CHECK(p.DllPaths()[0].generic_string() == "base/res/sm64_jp_0.so"); // a pattern without {version} is literal

	REQUIRE(p.stages.size() == 2);
	CHECK(p.stages[0].name == "first");
	CHECK_FALSE(p.stages[0].input.has_value());
	CHECK(p.stages[1].input == std::string("first"));
	CHECK(p.stages[1].m64->generic_string() == "base/cfg/other.m64");
	CHECK(p.FindStage("second") == &p.stages[1]);
	CHECK(p.FindStage("third") == nullptr);
	CHECK(p.SolutionsFile("first").generic_string() == "base/analysis/solutions/first.json");
	CHECK(p.RunsDirectory().generic_string() == "base/analysis/runs");
}

TEST_CASE("baseDirectory in the file overrides the file's location")
{
	json j = BaseConfig();
	j["baseDirectory"] = "elsewhere";
	PipelineConfig p = PipelineConfig::Parse(j, fs::path("base/cfg"));
	CHECK(p.dllDirectory.generic_string() == "res");
	CHECK(p.m64.generic_string() == "res/movie.m64");

	// Absolute paths are kept as they are.
	j["m64"] = fs::absolute("abs.m64").string();
	p = PipelineConfig::Parse(j, fs::path("base/cfg"));
	CHECK(p.m64 == fs::absolute("abs.m64").lexically_normal());
}

TEST_CASE("Scattershot settings layer defaults, pipeline overrides and stage overrides")
{
	PipelineConfig p = PipelineConfig::Parse(BaseConfig(), fs::path("base/cfg"));

	Configuration first = p.ScattershotConfiguration(p.stages[0]);
	CHECK(first.PelletMaxScripts == 20);     // default
	CHECK(first.MaxShots == 1234);           // pipeline
	CHECK(first.Seed == 111);                // stage wins
	CHECK(first.MaxSolutions == 1);
	CHECK(first.StartFrame == 3330);
	CHECK(first.TotalThreads == 3);
	CHECK(first.ResourcePaths.size() == 3);
	CHECK(first.M64Path.generic_string() == "base/res/movie.m64");
	CHECK(first.CsvOutputDirectory.back() == fs::path::preferred_separator);
	CHECK(fs::path(first.CsvOutputDirectory).parent_path().generic_string() == "base/analysis/runs"); // each search's CSV goes in the runs folder

	Configuration second = p.ScattershotConfiguration(p.stages[1]);
	CHECK(second.Seed == 9);                 // pipeline, no stage override
	CHECK(second.MaxSolutions == 100);       // default
	CHECK(second.StartFrame == 3400);
	CHECK(second.M64Path.generic_string() == "base/cfg/other.m64");
}

TEST_CASE("csvSamplePeriod: no CSV unless the config asks for one, and 0 and below reach the search as written")
{
	// A config without the key has no CSV: the period is -1. Below 0 means no CSV and 0 a CSV
	// of the rows the search forces into it alone (ROADMAP 4.37), so the two are different
	// settings and neither is changed on the way. A stage's own value wins over the top level's.
	PipelineConfig p = PipelineConfig::Parse(BaseConfig(), fs::path("base/cfg"));
	CHECK(p.ScattershotConfiguration(p.stages[0]).CsvSamplePeriod == -1);

	json j = BaseConfig();
	j["scattershot"]["csvSamplePeriod"] = 0;
	j["stages"][0]["scattershot"]["csvSamplePeriod"] = -1;
	p = PipelineConfig::Parse(j, fs::path("base/cfg"));
	CHECK(p.ScattershotConfiguration(p.stages[0]).CsvSamplePeriod == -1);
	CHECK(p.ScattershotConfiguration(p.stages[1]).CsvSamplePeriod == 0);
}

TEST_CASE("Unknown keys and bad references are rejected with the location in the message")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };

	json j = BaseConfig();
	j["scattershot"]["maxShotz"] = 1;
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("maxShotz"), std::runtime_error);

	j = BaseConfig();
	j["stages"][0]["scattershot"]["deterministc"] = true;
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("stages[first].scattershot"), std::runtime_error);

	j = BaseConfig();
	j["stages"][1]["input"] = "third";
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("earlier stage"), std::runtime_error);

	j = BaseConfig();
	j["stages"][1]["name"] = "first";
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("duplicate"), std::runtime_error);

	j = BaseConfig();
	j["resources"]["threads"] = 0;
	CHECK_THROWS_AS(parse(j), std::runtime_error);

	j = BaseConfig();
	j["resources"]["dllPattern"] = "single.dll";
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("{}"), std::runtime_error);

	j = BaseConfig();
	j.erase("m64");
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("m64"), std::runtime_error);

	j = BaseConfig();
	j["stages"] = json::array();
	CHECK_THROWS_AS(parse(j), std::runtime_error);

	// A stage writes no movies any more (the maintainer, 2026-12-07): a config that still
	// asks for them is refused, not read past.
	j = BaseConfig();
	j["stages"][1]["export"] = true;
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("export"), std::runtime_error);

	// Underscore keys are comments anywhere.
	j = BaseConfig();
	j["stages"][0]["args"]["_why"] = "because";
	j["resources"]["_note"] = 1;
	CHECK_NOTHROW(parse(j));
}

TEST_CASE("Solution sets round-trip through JSON, including non-finite metrics")
{
	SolutionSet set;
	set.stage = "dr";
	set.type = "dr-oscillations";
	set.startFrame = 3330;
	set.solutions.push_back(Record(3340, 30.5, -0.2));
	set.solutions.push_back(Record(3341, 12.0, std::numeric_limits<double>::infinity()));
	set.solutions[1].m64Diff.frames[3350] = Inputs(0x8000, -128, 127);

	json j = set.ToJson();
	CHECK(j["solutions"][1]["metrics"]["pyraNormX"].is_null());

	SolutionSet back = SolutionSet::FromJson(json::parse(j.dump()));
	CHECK(back.stage == "dr");
	CHECK(back.type == "dr-oscillations");
	CHECK(back.startFrame == 3330);
	REQUIRE(back.solutions.size() == 2);
	CHECK(back.solutions[0].m64Diff.frames == set.solutions[0].m64Diff.frames);
	CHECK(back.solutions[1].m64Diff.frames == set.solutions[1].m64Diff.frames);
	CHECK(back.solutions[1].m64Diff.frames.at(3350) == Inputs(0x8000, -128, 127));
	CHECK(back.solutions[0].metrics.at("fSpd") == 30.5);
	CHECK(std::isinf(back.solutions[1].metrics.at("pyraNormX")));

	CHECK(set.Metric("fSpd") == 30.5);
	CHECK_FALSE(set.Metric("missing").has_value());
	CHECK_FALSE(SolutionSet().Metric("fSpd").has_value());

	// The setup goes with the set when there is one (the ending's), and only then.
	CHECK_FALSE(back.setup.has_value());
	CHECK_FALSE(j.contains("setup"));
	set.setup = SolutionSetup { 83, 2, "z" };
	SolutionSet withSetup = SolutionSet::FromJson(json::parse(set.ToJson().dump()));
	REQUIRE(withSetup.setup.has_value());
	CHECK(*withSetup.setup == SolutionSetup { 83, 2, "z" });
	CHECK_THROWS_AS(SolutionSet::FromJson(json::parse(R"({"setup": {"pyramid": 84}})")), std::runtime_error);
}

// The run manifest names files by their SHA-256 (docs/solutions-database.md, "Publishing"):
// the standard's own examples (FIPS 180-4), and a file that crosses the reader's chunks.
TEST_CASE("SHA-256 of bytes and of a file is the standard's")
{
	CHECK(Sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	CHECK(Sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
	CHECK(Sha256Hex(std::string(55, 'a')) == "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318"); // the padding in the same block
	CHECK(Sha256Hex(std::string(56, 'a')) == "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a"); // the padding in a block of its own

	const fs::path file = fs::temp_directory_path() / "tasfw-test-sha256.bin";
	{
		std::ofstream stream(file, std::ios::binary);
		const std::string million(1000000, 'a');
		for (int i = 0; i < 3; i++)
			stream << million;
	}
	CHECK(Sha256File(file) == Sha256Hex(std::string(3000000, 'a')));
	fs::remove(file);
	CHECK(Sha256Hex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
	CHECK_THROWS_AS(Sha256File(fs::temp_directory_path() / "tasfw-test-no-such-file.bin"), std::runtime_error);
}

TEST_CASE("Select sorts by metrics in order and keeps the first n")
{
	SolutionSet set;
	set.solutions.push_back(Record(1, 10, 0.5));
	set.solutions.push_back(Record(2, 30, 0.1));
	set.solutions.push_back(Record(3, 30, 0.0));
	set.solutions.push_back(Record(4, 20, 0.9));

	SolutionSet sorted = set;
	sorted.Select(json::parse(R"({"sortBy": ["-fSpd", "pyraNormX"], "take": 3})"), "test");
	REQUIRE(sorted.solutions.size() == 3);
	CHECK(sorted.solutions[0].m64Diff.frames.begin()->first == 3); // fSpd 30, nx 0.0
	CHECK(sorted.solutions[1].m64Diff.frames.begin()->first == 2); // fSpd 30, nx 0.1
	CHECK(sorted.solutions[2].m64Diff.frames.begin()->first == 4); // fSpd 20

	SolutionSet untouched = set;
	untouched.Select(json(), "test");
	CHECK(untouched.solutions.size() == 4);

	SolutionSet bad = set;
	CHECK_THROWS_WITH_AS(bad.Select(json::parse(R"({"sortBy": ["nope"]})"), "test"), doctest::Contains("nope"), std::runtime_error);
	CHECK_THROWS_AS(bad.Select(json::parse(R"({"takes": 1})"), "test"), std::runtime_error);
}

TEST_CASE("A stage's visualize block is a Visualization with the pipeline's viewer and the stage's name")
{
	json config = BaseConfig();
	config["visualizer"] = "../analysis/visualizer.py";
	config["stages"][1]["visualize"] = json::parse(R"({ "binX": 5, "filters": [{ "column": "NormalDistance", "min": 0, "max": 100 }], "categorical": ["MarioAction"] })");
	PipelineConfig p = PipelineConfig::Parse(config, fs::path("base/cfg"));
	REQUIRE(p.visualizer.has_value());
	CHECK(p.visualizer->generic_string() == "base/analysis/visualizer.py");
	CHECK(!p.stages[0].visualize.has_value());
	REQUIRE(p.stages[1].visualize.has_value());
	const Visualization& v = *p.stages[1].visualize;
	CHECK(fs::path(v.script).generic_string() == "base/analysis/visualizer.py");
	CHECK(v.title == "second");
	CHECK(v.binX == 5);
	CHECK(v.binY == 0.1);
	CHECK(v.x == "MarioZ");
	REQUIRE(v.filters.size() == 1);
	CHECK(v.filters[0].column == "NormalDistance");
	CHECK(v.filters[0].min == 0);
	CHECK(v.filters[0].max == 100);
	CHECK(v.categorical == std::vector<std::string> { "MarioAction" });

	config["stages"][1]["visualize"]["title"] = "the final oscillation";
	CHECK(PipelineConfig::Parse(config, fs::path("base/cfg")).stages[1].visualize->title == "the final oscillation");

	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json noViewer = config;
	noViewer.erase("visualizer");
	CHECK_THROWS_WITH_AS(parse(noViewer), doctest::Contains("visualizer"), std::runtime_error);
	json badKey = config;
	badKey["stages"][1]["visualize"]["refresh"] = 5; // the refresh rate is the viewer's own setting
	CHECK_THROWS_WITH_AS(parse(badKey), doctest::Contains("refresh"), std::runtime_error);
	json badFilter = config;
	badFilter["stages"][1]["visualize"]["filters"][0].erase("column");
	CHECK_THROWS_WITH_AS(parse(badFilter), doctest::Contains("stages[second].visualize"), std::runtime_error);
	json badFilterKey = config;
	badFilterKey["stages"][1]["visualize"]["filters"][0]["colum"] = "Phase";
	CHECK_THROWS_WITH_AS(parse(badFilterKey), doctest::Contains("colum"), std::runtime_error);
	json badCategorical = config;
	badCategorical["stages"][1]["visualize"]["categorical"] = "Phase"; // a list of names, not one
	CHECK_THROWS_WITH_AS(parse(badCategorical), doctest::Contains("categorical"), std::runtime_error);
	badCategorical["stages"][1]["visualize"]["categorical"] = json::array({ "Phase", 5 });
	CHECK_THROWS_WITH_AS(parse(badCategorical), doctest::Contains("categorical"), std::runtime_error);
}

TEST_CASE("The top level's visualize block is the default a stage's own block overrides key by key")
{
	json config = BaseConfig();
	config["visualizer"] = "../analysis/visualizer.py";
	config["visualize"] = json::parse(R"({ "binX": 5, "view": { "x": -715, "y": -1945, "width": 900, "height": 900 } })");
	config["stages"][1]["visualize"] = json::parse(R"({ "binX": 7 })");
	PipelineConfig p = PipelineConfig::Parse(config, fs::path("base/cfg"));
	CHECK(!p.stages[0].visualize.has_value()); // defaults enable nothing: a stage opts in with its own block
	REQUIRE(p.stages[1].visualize.has_value());
	const Visualization& v = *p.stages[1].visualize;
	CHECK(v.binX == 7);
	CHECK(v.title == "second");
	REQUIRE(v.view.has_value());
	CHECK(v.view->x == -715);
	CHECK(v.view->y == -1945);
	CHECK(v.view->width == 900);
	CHECK(v.view->height == 900);

	config["stages"][1]["visualize"]["view"] = json::parse(R"({ "x": 0, "y": 0, "width": 100, "height": 50 })");
	CHECK(PipelineConfig::Parse(config, fs::path("base/cfg")).stages[1].visualize->view->height == 50); // a stage's view replaces the default's whole

	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json badDefault = config;
	badDefault["visualize"]["refresh"] = 5;
	CHECK_THROWS_WITH_AS(parse(badDefault), doctest::Contains("refresh"), std::runtime_error);
	json shortView = config;
	shortView["visualize"]["view"].erase("height");
	CHECK_THROWS_WITH_AS(parse(shortView), doctest::Contains("height"), std::runtime_error);
	json flatView = config;
	flatView["stages"][1]["visualize"]["view"]["width"] = 0;
	CHECK_THROWS_WITH_AS(parse(flatView), doctest::Contains("positive"), std::runtime_error);
}

TEST_CASE("Stage arguments come from the JSON or from the input's first solution")
{
	SolutionSet input;
	input.stage = "tilt";
	input.solutions.push_back(Record(5, 42.0, -0.25));

	json args = json::parse(R"({"a": 7, "b": "input:fSpd", "c": "input:nope", "d": "seven", "flag": true, "name": "z"})");
	CHECK(ArgNumber(args, "a", &input, "t") == 7);
	CHECK(ArgNumber(args, "b", &input, "t") == 42.0);
	CHECK(ArgNumber(args, "missing", &input, 1.5, "t") == 1.5);
	CHECK_THROWS_WITH_AS(ArgNumber(args, "c", &input, "t"), doctest::Contains("nope"), std::runtime_error);
	CHECK_THROWS_WITH_AS(ArgNumber(args, "b", nullptr, "t"), doctest::Contains("no input"), std::runtime_error);
	CHECK_THROWS_AS(ArgNumber(args, "d", &input, "t"), std::runtime_error);
	CHECK_THROWS_WITH_AS(ArgNumber(args, "missing", &input, "t"), doctest::Contains("missing"), std::runtime_error);
	CHECK(ArgBool(args, "flag", false, "t"));
	CHECK_FALSE(ArgBool(args, "other", false, "t"));
	CHECK_THROWS_AS(ArgBool(args, "a", false, "t"), std::runtime_error);
	CHECK(ArgString(args, "name", "x", "t") == "z");
	CHECK(ArgString(args, "other", "x", "t") == "x");
	CHECK_THROWS_WITH_AS(RejectUnknownKeys(args, { "a", "b", "c", "d", "flag" }, "t"), doctest::Contains("name"), std::runtime_error);
}

// "start" (ROADMAP 4.2): a full run begins at the stage named, or at an oscillation pass of a
// dr-oscillations stage from the roots its passes write (PassFile); anything else is refused
// at the config.
TEST_CASE("start names the stage a run begins at, or an oscillation pass of the dr stage")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };

	json j = BaseConfig();
	PipelineConfig p = parse(j);
	CHECK_FALSE(p.startStage.has_value());
	CHECK(p.startPass == 0);
	CHECK(p.PassFile("second", 3).generic_string() == "base/analysis/solutions/second.oscillation3.json");

	j["start"] = "second";
	p = parse(j);
	CHECK(p.startStage == std::string("second"));
	CHECK(p.startPass == 0);

	j["start"] = "third";
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("start"), std::runtime_error);
	j["start"] = "second:2"; // the second stage is not a dr-oscillations stage
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("oscillation"), std::runtime_error);
	j["start"] = "second:x";
	CHECK_THROWS_WITH_AS(parse(j), doctest::Contains("whole number"), std::runtime_error);

	j["stages"][1]["type"] = "dr-oscillations";
	j["start"] = "second:2";
	p = parse(j);
	CHECK(p.startStage == std::string("second"));
	CHECK(p.startPass == 2);

	// The command line's --start goes through the same check.
	p = parse(BaseConfig());
	p.SetStart("first");
	CHECK(p.startStage == std::string("first"));
	CHECK_THROWS_WITH_AS(p.SetStart("first:1"), doctest::Contains("oscillation"), std::runtime_error);
}

// The publish after each ending stage (README.md, "Publishing from the pipeline"): the top
// level's "publish" names scripts/sc_db.py, resolved as every path is; without it nothing is
// published. Whether a run publishes is the official build's alone, which main.cpp decides.
TEST_CASE("The top level's publish names the script that publishes an ending's run, resolved against the file")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json config = BaseConfig();
	CHECK_FALSE(parse(config).publish.has_value());
	config["publish"] = "../scripts/sc_db.py";
	PipelineConfig p = parse(config);
	REQUIRE(p.publish.has_value());
	CHECK(p.publish->generic_string() == "base/scripts/sc_db.py");
	config["publish"] = true; // a path, not a switch
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("publish"), std::runtime_error);
	json misspelt = BaseConfig();
	misspelt["publsh"] = "../scripts/sc_db.py";
	CHECK_THROWS_WITH_AS(parse(misspelt), doctest::Contains("publsh"), std::runtime_error);
}

// The squish edge the setup targets is stated once, at the top level (the maintainer,
// 2026-11-24): "x" or "z", the axis the edge runs along (uscx, uscz). The oscillation stages
// and the ending read it from the pipeline (Stages.cpp), so the same stages serve either.
TEST_CASE("The top level names the squish edge the setup targets")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json config = BaseConfig();
	CHECK_FALSE(parse(config).targetEdge.has_value());
	config["targetEdge"] = "x";
	CHECK(parse(config).targetEdge == std::optional<std::string>("x"));
	config["targetEdge"] = "z";
	CHECK(parse(config).targetEdge == std::optional<std::string>("z"));
	config["targetEdge"] = "y";
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("targetEdge"), std::runtime_error);
	config["targetEdge"] = 3;
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("targetEdge"), std::runtime_error);
}

// The setup's target normal is stated once too (the maintainer, 2026-12-01): "targetNx" and
// "targetNz" at the top level, the two axes of one normal. The fixer and the oscillation
// stages read it through ArgNumberOrTopLevel (Stages.cpp): a stage's own value comes first,
// and a value in neither place is an error that names both.
TEST_CASE("The top level names the setup's target normal, and a stage's own comes first")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json config = BaseConfig();
	CHECK_FALSE(parse(config).targetNx.has_value());
	CHECK_FALSE(parse(config).targetNz.has_value());

	config["targetNx"] = -0.347264161;
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("targetNz"), std::runtime_error); // one axis without the other
	config["targetNz"] = -0.207810417;
	PipelineConfig p = parse(config);
	CHECK(p.targetNx == std::optional<double>(-0.347264161));
	CHECK(p.targetNz == std::optional<double>(-0.207810417));

	// The first stage's args name their own targetNx (-0.1) and no targetNz.
	const json& args = p.stages[0].args;
	CHECK(ArgNumberOrTopLevel(args, "targetNx", nullptr, p.targetNx, "t") == -0.1);
	CHECK(ArgNumberOrTopLevel(args, "targetNz", nullptr, p.targetNz, "t") == -0.207810417);
	CHECK_THROWS_WITH_AS(ArgNumberOrTopLevel(args, "targetNz", nullptr, std::nullopt, "t"), doctest::Contains("top level"), std::runtime_error);

	config["targetNx"] = "left";
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("targetNx"), std::runtime_error);
}

TEST_CASE("A stage names the resource it runs on: the game by default, or the corner with its objects")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json config = BaseConfig();
	PipelineConfig p = parse(config);
	CHECK(p.stages[0].resource == "game");
	CHECK_FALSE(p.stages[0].OnCorner());

	config["stages"][1]["resource"] = "corner";
	config["stages"][1]["objects"] = json::parse(R"(["pyramid", "bully"])");
	p = parse(config);
	CHECK(p.stages[1].OnCorner());
	CHECK(p.stages[1].objects.pyramid);
	CHECK(p.stages[1].objects.bully);
	CHECK_FALSE(p.stages[1].objects.otherPyramid);
	CHECK_FALSE(p.stages[1].objects.trackPlatform);
	CHECK(p.stages[1].lead == 16); // the corner is imported this many frames before the start frame
	CHECK(p.stages[1].ImportFrame() == 3400 - 16);
	config["stages"][1]["lead"] = 40;
	CHECK(parse(config).stages[1].ImportFrame() == 3360);
	config["stages"][1]["lead"] = -1;
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("lead"), std::runtime_error);
	config["stages"][1].erase("lead");

	// Mario alone is an empty list, said explicitly; a corner stage with no list, its own or
	// the top level's, is an error.
	config["stages"][1]["objects"] = json::array();
	CHECK_FALSE(parse(config).stages[1].objects.pyramid);
	config["stages"][1].erase("objects");
	CHECK_FALSE(parse(BaseConfig()).objects.has_value());
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("objects"), std::runtime_error);

	// The top level's list is every corner stage's (the maintainer, 2026-11-24: one place to
	// change); a stage that names its own has that one instead, whole, and a stage on the
	// game has none.
	config["objects"] = json::parse(R"(["pyramid", "otherPyramid", "bully"])");
	p = parse(config);
	REQUIRE(p.objects.has_value());
	CHECK(p.objects->otherPyramid);
	CHECK_FALSE(p.objects->trackPlatform);
	CHECK(p.stages[1].objects.pyramid);
	CHECK(p.stages[1].objects.otherPyramid);
	CHECK(p.stages[1].objects.bully);
	CHECK_FALSE(p.stages[1].objects.trackPlatform);
	CHECK_FALSE(p.stages[0].objects.pyramid);
	config["stages"][1]["objects"] = json::parse(R"(["trackPlatform"])");
	p = parse(config);
	CHECK(p.stages[1].objects.trackPlatform);
	CHECK_FALSE(p.stages[1].objects.pyramid);
	config["stages"][1]["objects"] = json::array();
	CHECK_FALSE(parse(config).stages[1].objects.pyramid);
	config["stages"][1].erase("objects");
	config["objects"] = json::parse(R"(["pyramid", "lava"])");
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("lava"), std::runtime_error);
	config["objects"] = "pyramid";
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("array"), std::runtime_error);
	config.erase("objects");

	config["stages"][1]["objects"] = json::parse(R"(["pyramid", "lava"])");
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("lava"), std::runtime_error);

	config["stages"][1]["resource"] = "emulator";
	config["stages"][1]["objects"] = json::parse(R"(["pyramid"])");
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("resource"), std::runtime_error);

	// The objects belong to a corner stage only.
	config = BaseConfig();
	config["stages"][0]["objects"] = json::parse(R"(["pyramid"])");
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("corner"), std::runtime_error);
}

// The replay check on the game is optional (the maintainer, 2026-12-04): a corner stage's
// solutions are replayed on the game before they count unless its "replayOnGame" is false
// (main.cpp, VerifyOnGame). A stage on the game has no such check, and naming it there is an
// error, as "objects" and "lead" are.
TEST_CASE("A corner stage replays its solutions on the game unless its replayOnGame is false")
{
	auto parse = [](json j) { return PipelineConfig::Parse(j, fs::path("base/cfg")); };
	json config = BaseConfig();
	config["stages"][1]["resource"] = "corner";
	config["stages"][1]["objects"] = json::array();
	CHECK(parse(config).stages[1].replayOnGame);
	config["stages"][1]["replayOnGame"] = false;
	CHECK_FALSE(parse(config).stages[1].replayOnGame);
	config["stages"][1]["replayOnGame"] = true;
	CHECK(parse(config).stages[1].replayOnGame);
	config["stages"][1]["replayOnGame"] = "no";
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("replayOnGame"), std::runtime_error);

	config = BaseConfig();
	config["stages"][0]["replayOnGame"] = false;
	CHECK_THROWS_WITH_AS(parse(config), doctest::Contains("corner"), std::runtime_error);
}

// --- sweeps (README.md, "Sweeps"; the maintainer, 2026-12-08) ---------------------------------

namespace
{
	// The committed pipeline's shape: the fixer, the two oscillation stages and the ending,
	// with the committed target normal, whose tilt is 0.558174578.
	nlohmann::ordered_json SweepConfigJson()
	{
		return nlohmann::ordered_json::parse(R"({
			"resources": { "dllDirectory": "../res", "threads": 3 },
			"m64": "../res/movie.m64",
			"outputDirectory": "../analysis",
			"visualizer": "../analysis/visualizer.py",
			"targetNx": -0.364964161,
			"targetNz": -0.193210417,
			"sweep": { "enabled": true, "name": "tilt", "minTilt": 0.61, "maxTilt": 0.67, "spacing": 0.005,
			           "windows": { "dr-final": 0, "dr": -0.02 } },
			"stages": [
				{ "name": "are-fix", "type": "are-fixer", "startFrame": 3279, "args": { "minXzSum": 0.63, "tolerance": 2 } },
				{ "name": "dr", "type": "dr-oscillations", "startFrame": 3279, "input": "are-fix",
				  "args": { "normalSpecs": { "startXzSum": 0.61, "minXzSum": 0.61, "maxExitXzSum": 0.63, "minCrossingAxisDiff": 0.3 } },
				  "visualize": { "categorical": ["Phase"] } },
				{ "name": "dr-final", "type": "dr-oscillations", "startFrame": 3279, "input": "dr",
				  "args": { "normalSpecs": { "minXzSum": 0.63, "maxExitXzSum": 0.65, "tiltRule": "window" } },
				  "visualize": { "title": "the final oscillation" } },
				{ "name": "ending", "type": "sc-ending", "startFrame": 3279, "input": "dr-final" }
			]
		})");
	}

	PipelineConfig ParseSweep(const nlohmann::ordered_json& config)
	{
		return PipelineConfig::Parse(json(config), fs::path("base/cfg"));
	}
}

TEST_CASE("A sweep block is read whole, enabled or not, and what it cannot mean is refused")
{
	nlohmann::ordered_json config = SweepConfigJson();
	PipelineConfig p = ParseSweep(config);
	REQUIRE(p.sweep.has_value());
	CHECK(p.sweep->enabled);
	CHECK(p.sweep->name == "tilt");
	CHECK(p.sweep->minTilt == 0.61);
	CHECK(p.sweep->maxTilt == 0.67);
	CHECK(p.sweep->spacing == 0.005);
	CHECK(p.sweep->axisDiffs.empty()); // no range of axis differences: the stages keep their own
	CHECK_FALSE(p.sweep->skipUnderLava.has_value()); // no lava check: every run is made
	// The stages in the config's order, whatever order the block names them in.
	REQUIRE(p.sweep->windows.size() == 2);
	CHECK(p.sweep->windows[0] == std::pair<std::string, double>("dr", -0.02));
	CHECK(p.sweep->windows[1] == std::pair<std::string, double>("dr-final", 0.0));
	CHECK_FALSE(p.sweepRun.has_value());
	CHECK(p.SweepsDirectory().generic_string() == "base/analysis/sweeps");

	// A config with no sweep is a single run, and so is one whose sweep is not enabled.
	CHECK_FALSE(PipelineConfig::Parse(BaseConfig(), fs::path("base/cfg")).sweep.has_value());
	config["sweep"]["enabled"] = false;
	CHECK_FALSE(ParseSweep(config).sweep->enabled);

	auto refused = [](const nlohmann::ordered_json& changed, const char* part)
	{
		CHECK_THROWS_WITH_AS(ParseSweep(changed), doctest::Contains(part), std::runtime_error);
	};
	nlohmann::ordered_json bad = SweepConfigJson();
	bad["sweep"].erase("enabled"); // whether a sweep runs is always said
	refused(bad, "enabled");
	bad = SweepConfigJson();
	bad["sweep"]["spacng"] = 0.005;
	refused(bad, "spacng");
	bad = SweepConfigJson();
	bad["sweep"]["name"] = "a/b";
	refused(bad, "folder name");
	bad = SweepConfigJson();
	bad["sweep"]["minTilt"] = 0.69; // above the highest
	refused(bad, "minTilt");
	// The settings these two replaced (the maintainer, 2026-12-15) are refused by name, with
	// what to write, and not read as the new ones: the same numbers would mean other tilts.
	for (const char* old : { "minWindow", "maxWindow" })
	{
		bad = SweepConfigJson();
		bad["sweep"][old] = 0.61;
		refused(bad, (std::string("\"") + old + "\" in sweep is gone").c_str());
		refused(bad, "\"minTilt\" w and \"maxTilt\" W + 0.02");
	}
	bad = SweepConfigJson();
	bad["sweep"]["axis"] = "z"; // the setting is gone: a run moves both axes (the maintainer, 2026-12-08)
	refused(bad, "axis");
	bad = SweepConfigJson();
	bad["sweep"]["spacing"] = 1e-9;
	refused(bad, "spacing");
	bad = SweepConfigJson();
	bad["sweep"]["windows"]["dr-fnal"] = 0;
	refused(bad, "dr-fnal");
	bad = SweepConfigJson();
	bad["sweep"]["windows"]["ending"] = 0; // the ending has no tilt setting
	refused(bad, "sc-ending");
	bad = SweepConfigJson();
	bad["sweep"]["windows"] = nlohmann::ordered_json::object();
	refused(bad, "no stage");
	bad = SweepConfigJson();
	bad.erase("targetNx");
	bad.erase("targetNz");
	refused(bad, "targetNx");
	bad = SweepConfigJson();
	bad["start"] = "dr"; // a sweep's run has no earlier solutions to start from
	refused(bad, "start");
	bad["sweep"]["enabled"] = false;
	CHECK_NOTHROW(ParseSweep(bad));

	// Without a spacing every run is at a target tilt.
	nlohmann::ordered_json plain = SweepConfigJson();
	plain["sweep"].erase("spacing");
	CHECK(ParseSweep(plain).sweep->spacing == 0);

	// A range of axis differences: the three keys together, the oscillation stages in the
	// config's order.
	nlohmann::ordered_json diffs = SweepConfigJson();
	diffs["sweep"]["minAxisDiff"] = 0.33;
	diffs["sweep"]["maxAxisDiff"] = 0.39;
	diffs["sweep"]["axisDiffs"] = { { "dr-final", 0 }, { "dr", -0.09 } };
	p = ParseSweep(diffs);
	CHECK(p.sweep->minAxisDiff == 0.33);
	CHECK(p.sweep->maxAxisDiff == 0.39);
	REQUIRE(p.sweep->axisDiffs.size() == 2);
	CHECK(p.sweep->axisDiffs[0] == std::pair<std::string, double>("dr", -0.09));
	CHECK(p.sweep->axisDiffs[1] == std::pair<std::string, double>("dr-final", 0.0));
	bad = diffs;
	bad["sweep"].erase("maxAxisDiff");
	refused(bad, "maxAxisDiff");
	bad = diffs;
	bad["sweep"].erase("axisDiffs");
	refused(bad, "axisDiffs");
	bad = diffs;
	bad["sweep"]["minAxisDiff"] = 0.41; // above the highest
	refused(bad, "minAxisDiff");
	bad = diffs;
	bad["sweep"]["axisDiffs"]["are-fix"] = 0; // the fixer has no axis difference
	refused(bad, "are-fixer");
	bad = diffs;
	bad["sweep"]["axisDiffs"] = nlohmann::ordered_json::object();
	refused(bad, "no stage");

	// The lava check's margin, a number of units under the lava.
	nlohmann::ordered_json lava = SweepConfigJson();
	lava["sweep"]["skipUnderLava"] = 20;
	CHECK(ParseSweep(lava).sweep->skipUnderLava == 20.0);
	lava["sweep"]["skipUnderLava"] = "20";
	refused(lava, "skipUnderLava");
}

TEST_CASE("A sweep's runs: the tilts from minTilt to maxTilt, the target tilts and the tilts a spacing apart from each")
{
	// The target's tilt is 0.558174578, so the target tilts from 0.61 to 0.67 are 0.618174578,
	// 0.638174578 and 0.658174578. With a spacing of 0.005 each has four tilts: itself, the
	// one 0.005 below it, and the two 0.005 and 0.01 above it. The last is halfway to the next
	// target tilt, and is counted from the lower of the two.
	PipelineConfig p = ParseSweep(SweepConfigJson());
	std::vector<SweepRun> runs = PlanSweep(p);
	REQUIRE(runs.size() == 12);
	for (size_t i = 0; i < runs.size(); i++)
	{
		const SweepRun& run = runs[i];
		CAPTURE(run.name);
		CHECK(run.tilt == doctest::Approx(0.613174578 + 0.005 * double(i)).epsilon(1e-9));
		CHECK(run.target == doctest::Approx(0.618174578 + 0.02 * double(i / 4)).epsilon(1e-9));
		// The run's window is its tilt's own: the tilt is in its middle, never at an end.
		CHECK(run.window == doctest::Approx(run.tilt - SweepWindowWidth / 2).epsilon(1e-12));
		// The run's target normal reaches the run's tilt: its own tilt is a whole number of
		// windows away.
		const double reached = std::abs(run.targetNx) + std::abs(run.targetNz);
		CHECK(std::abs(std::remainder(reached - run.tilt, SweepWindowWidth)) < 1e-9);
		// Both axes move alike, so the difference between them is the config's in every run,
		// and so are the axis differences a crossing can have.
		CHECK(std::abs((std::abs(run.targetNz) - std::abs(run.targetNx)) - (0.193210417 - 0.364964161)) < 1e-12);
		CHECK_FALSE(run.axisDiff.has_value());
		CHECK(SweepStageAxisDiffs(p, run).empty());
	}
	CHECK(runs[0].name == "01-t0.6132");
	CHECK(runs[0].targetNx == -0.362464161); // 0.005 less tilt: each axis 0.0025 nearer 0
	CHECK(runs[0].targetNz == -0.190710417);
	CHECK(runs[5].name == "06-t0.6382");
	CHECK(runs[5].tilt == runs[5].target); // a target tilt itself
	CHECK(runs[5].targetNx == -0.364964161); // with the config's own target normal
	CHECK(runs[5].targetNz == -0.193210417);
	CHECK(runs[6].targetNx == -0.367464161); // 0.005 more tilt: each axis 0.0025 further from 0
	CHECK(runs[6].targetNz == -0.195710417);
	CHECK(runs[7].targetNx == -0.369964161); // halfway to the next target tilt: counted from the lower one
	CHECK(runs[7].targetNz == -0.198210417);
	CHECK(runs[11].name == "12-t0.6682");

	// What the stages the sweep names are set to: each one's floor, which is the floor of the
	// run's window, 0.01 under the run's tilt, plus the stage's offset.
	const std::vector<std::pair<std::string, double>> floors = SweepStageFloors(p, runs[5]);
	REQUIRE(floors.size() == 2);
	CHECK(floors[0] == std::pair<std::string, double>("dr", 0.608174578));
	CHECK(floors[1] == std::pair<std::string, double>("dr-final", 0.628174578));

	// No spacing: a run at each target tilt, with the config's target normal.
	nlohmann::ordered_json config = SweepConfigJson();
	config["sweep"]["spacing"] = 0;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 3);
	CHECK(runs[1].name == "02-t0.6382");
	CHECK(runs[1].targetNz == -0.193210417);

	// The range only chooses among those tilts: the highest run is the last tilt that is not
	// above maxTilt, the lowest the first that is not under minTilt.
	config["sweep"]["maxTilt"] = 0.65;
	CHECK(PlanSweep(ParseSweep(config)).size() == 2);
	config["sweep"]["maxTilt"] = 0.62;
	CHECK(PlanSweep(ParseSweep(config)).size() == 1);
	config["sweep"]["minTilt"] = 0.63;
	config["sweep"]["maxTilt"] = 0.67;
	REQUIRE(PlanSweep(ParseSweep(config)).size() == 2);
	CHECK(PlanSweep(ParseSweep(config))[0].name == "01-t0.6382");

	// One tilt alone (the maintainer, 2026-12-15): a range that holds it and no other, or the
	// tilt itself as both ends. Both ends are included.
	config = SweepConfigJson();
	config["sweep"]["minTilt"] = 0.635;
	config["sweep"]["maxTilt"] = 0.64;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 1);
	CHECK(runs[0].name == "01-t0.6382");
	CHECK(runs[0].targetNx == -0.364964161);
	config["sweep"]["minTilt"] = 0.638174578;
	config["sweep"]["maxTilt"] = 0.638174578;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 1);
	CHECK(runs[0].tilt == 0.638174578);
	config["sweep"]["minTilt"] = 0.643174578; // a tilt the spacing reaches, as both ends
	config["sweep"]["maxTilt"] = 0.643174578;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 1);
	CHECK(runs[0].name == "01-t0.6432");
	CHECK(runs[0].targetNx == -0.367464161);
	config["sweep"]["minTilt"] = 0.633174578; // from one tilt to the next but one: three runs
	config["sweep"]["maxTilt"] = 0.643174578;
	CHECK(PlanSweep(ParseSweep(config)).size() == 3);

	// A range that holds no tilt a run can test is refused, and the message names the nearest
	// such tilt on either side. No run is made at a tilt that was not asked for.
	config["sweep"]["minTilt"] = 0.63;
	config["sweep"]["maxTilt"] = 0.63;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("holds no tilt a run can test"), std::runtime_error);
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("0.628174578 below it and 0.633174578 above it"), std::runtime_error);
	config["sweep"]["spacing"] = 0;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("0.618174578 below it and 0.638174578 above it"), std::runtime_error);
	config["sweep"]["minTilt"] = 0.6382; // four decimals of the tilt are not the tilt
	config["sweep"]["maxTilt"] = 0.6382;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("0.638174578 below it"), std::runtime_error);

	// A spacing of half the way between two target tilts: two tilts for each target tilt.
	config = SweepConfigJson();
	config["sweep"]["spacing"] = 0.01;
	CHECK(PlanSweep(ParseSweep(config)).size() == 6);

	// A spacing that does not divide the way between two target tilts: every target tilt is
	// still tested, with the tilts the spacing reaches within 0.01 of it, three for each.
	config["sweep"]["spacing"] = 0.008;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 9);
	for (size_t i = 0; i < runs.size(); i++)
	{
		CAPTURE(runs[i].name);
		CHECK(runs[i].target == doctest::Approx(0.618174578 + 0.02 * double(i / 3)).epsilon(1e-9));
		CHECK(runs[i].tilt == doctest::Approx(runs[i].target + 0.008 * (double(i % 3) - 1)).epsilon(1e-9));
		if (i > 0)
			CHECK(runs[i].tilt > runs[i - 1].tilt);
	}

	// A tilt on a round number is tested like any other, since its window is its own: a
	// target of tilt 0.56 has 0.62 among its target tilts, which was an end of a window
	// counted from 0.62 and was refused for it until 2026-12-15.
	config = SweepConfigJson();
	config["targetNx"] = -0.36;
	config["targetNz"] = -0.2;
	config["sweep"]["minTilt"] = 0.62;
	config["sweep"]["maxTilt"] = 0.62;
	config["sweep"]["spacing"] = 0;
	PipelineConfig round = ParseSweep(config);
	runs = PlanSweep(round);
	REQUIRE(runs.size() == 1);
	CHECK(runs[0].tilt == 0.62);
	CHECK(SweepStageFloors(round, runs[0])[1] == std::pair<std::string, double>("dr-final", 0.61));

	// A stage's offset that puts an end of its window on a tilt a crossing can have is
	// refused, not put on one side of it: 0.01, and 0.01 plus a multiple of 0.02.
	for (const double offset : { 0.01, -0.01, 0.03 })
	{
		config = SweepConfigJson();
		config["sweep"]["windows"]["dr"] = offset;
		CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("an end of the stage's window"), std::runtime_error);
	}
	config = SweepConfigJson();
	config["sweep"]["windows"]["dr"] = -0.015;
	CHECK(PlanSweep(ParseSweep(config)).size() == 12);

	// A stage's own target normal would not follow a moved target; with no spacing nothing moves.
	config = SweepConfigJson();
	config["stages"][3]["args"]["targetNx"] = -0.357264161;
	config["stages"][3]["args"]["targetNz"] = -0.207810417;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("ending"), std::runtime_error);
	config["sweep"]["spacing"] = 0;
	CHECK(PlanSweep(ParseSweep(config)).size() == 3);
}

TEST_CASE("A sweep over the axis difference too: every difference at every tilt, 0.02 apart")
{
	// The differences a crossing can have under the committed target normal: 0.008246256
	// plus a multiple of 0.02 where |nZ| is the larger axis (0.388246256, 0.408246256),
	// 0.011753744 plus one where |nX| is (0.391753744).
	nlohmann::ordered_json config = SweepConfigJson();
	config["sweep"]["minAxisDiff"] = 0.33;
	config["sweep"]["maxAxisDiff"] = 0.39;
	config["sweep"]["axisDiffs"] = { { "dr-final", 0 }, { "dr", -0.09 } };
	PipelineConfig p = ParseSweep(config);
	std::vector<SweepRun> runs = PlanSweep(p);
	REQUIRE(runs.size() == 48); // the 12 tilts, each at 0.33, 0.35, 0.37 and 0.39
	for (size_t i = 0; i < runs.size(); i++)
	{
		CAPTURE(runs[i].name);
		REQUIRE(runs[i].axisDiff.has_value());
		CHECK(*runs[i].axisDiff == doctest::Approx(0.33 + 0.02 * double(i % 4)).epsilon(1e-12));
		if (i % 4 != 0) // at a tilt, the differences from the lowest up, with the tilt's own target normal
		{
			CHECK(runs[i].tilt == runs[i - 1].tilt);
			CHECK(runs[i].targetNz == runs[i - 1].targetNz);
		}
		else if (i > 0)
			CHECK(runs[i].tilt > runs[i - 1].tilt);
	}
	CHECK(runs[0].name == "01-t0.6132-d0.33");
	CHECK(runs[3].name == "04-t0.6132-d0.39");
	CHECK(runs[4].name == "05-t0.6182-d0.33");
	CHECK(runs[47].name == "48-t0.6682-d0.39");

	// What the stages the block names are set to: the run's difference plus each one's offset.
	const std::vector<std::pair<std::string, double>> diffs = SweepStageAxisDiffs(p, runs[3]);
	REQUIRE(diffs.size() == 2);
	CHECK(diffs[0] == std::pair<std::string, double>("dr", 0.3));
	CHECK(diffs[1] == std::pair<std::string, double>("dr-final", 0.39));

	// The highest difference is the last that is not above maxAxisDiff.
	config["sweep"]["maxAxisDiff"] = 0.38;
	CHECK(PlanSweep(ParseSweep(config)).size() == 36);
	config["sweep"]["maxAxisDiff"] = 0.33;
	CHECK(PlanSweep(ParseSweep(config)).size() == 12);

	// A setting that is a difference a crossing can have is refused, either way round and
	// whichever stage would get it: there a float comparison could go either way.
	config["sweep"]["minAxisDiff"] = 0.388246256;
	config["sweep"]["maxAxisDiff"] = 0.388246256;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("a difference a crossing can have"), std::runtime_error);
	config["sweep"]["minAxisDiff"] = 0.391753744;
	config["sweep"]["maxAxisDiff"] = 0.391753744;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("a difference a crossing can have"), std::runtime_error);
	config["sweep"]["minAxisDiff"] = 0.40;
	config["sweep"]["maxAxisDiff"] = 0.40;
	config["sweep"]["axisDiffs"]["dr"] = -0.091753744; // dr would get 0.308246256
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("\"dr\""), std::runtime_error);
	config["sweep"]["axisDiffs"]["dr"] = -0.41; // under 0
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("under 0"), std::runtime_error);
}

TEST_CASE("A sweep's lava check skips a run whose final oscillation can only hand over under the lava")
{
	// The tilts from 0.61 to 0.77, 0.005 apart, at the axis difference 0.39 for dr-final. Its
	// crossings can have 0.391753744 the one way round (|nX| the larger) and 0.408246256 the
	// other, and the check takes the lower, whose crossing is the higher. The face at a
	// crossing's equilibrium point is 346 + 307 / ny - 500 / ny^2 above the lava, where the
	// squares of the normal's x and z add up to half of the tilt's square and the
	// difference's.
	nlohmann::ordered_json config = SweepConfigJson();
	config["sweep"]["maxTilt"] = 0.77;
	config["sweep"]["minAxisDiff"] = 0.39;
	config["sweep"]["maxAxisDiff"] = 0.39;
	config["sweep"]["axisDiffs"] = { { "dr-final", 0 } };
	const auto closedForm = [](double tilt, double difference)
	{
		const double ny = std::sqrt(1 - (tilt * tilt + difference * difference) / 2);
		return 346 + 307 / ny - 500 / (ny * ny);
	};

	// Without "skipUnderLava" no run is checked or skipped.
	std::vector<SweepRun> runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 32);
	for (const SweepRun& run : runs)
	{
		CHECK(run.heights.empty());
		CHECK_FALSE(run.skipped);
	}

	config["sweep"]["skipUnderLava"] = 20;
	runs = PlanSweep(ParseSweep(config));
	REQUIRE(runs.size() == 32); // a skipped run keeps its place and its number
	size_t skipped = 0;
	for (const SweepRun& run : runs)
	{
		CAPTURE(run.name);
		// dr-final alone: dr starts from the fixer, and its first crossing has no difference rule.
		REQUIRE(run.heights.size() == 1);
		const SweepHandOverHeight& check = run.heights[0];
		CHECK(check.stage == "dr-final");
		CHECK(check.tilt == doctest::Approx(run.tilt).epsilon(1e-12)); // its window is the run's
		CHECK(check.difference == doctest::Approx(0.391753744).epsilon(1e-12));
		REQUIRE(check.height.has_value());
		CHECK(std::abs(*check.height - closedForm(run.tilt, 0.391753744)) < 0.01);
		CHECK(run.skipped == (*check.height < -20));
		skipped += run.skipped ? 1 : 0;
	}
	// 17.4 under the lava at the tilt 0.698 is made, 20.2 under at 0.703 is not.
	CHECK(*runs[17].heights[0].height == doctest::Approx(-17.373).epsilon(1e-3));
	CHECK_FALSE(runs[17].skipped);
	CHECK(runs[18].name == "19-t0.7032-d0.39");
	CHECK(*runs[18].heights[0].height == doctest::Approx(-20.222).epsilon(1e-3));
	CHECK(runs[18].skipped);
	CHECK(skipped == 14);

	// A margin of 0 skips every run whose highest hand-over is under the lava at all.
	config["sweep"]["skipUnderLava"] = 0;
	runs = PlanSweep(ParseSweep(config));
	CHECK(std::count_if(runs.begin(), runs.end(), [](const SweepRun& run) { return run.skipped; }) == 21);
	CHECK_FALSE(runs[10].skipped); // the tilt 0.663, 1.2 above
	CHECK(runs[11].skipped);       // the tilt 0.668, 1.3 under

	// Without a range of differences the stage's own setting counts, and none is the lowest
	// difference a crossing can have, 0.008246256: the highest crossing of all.
	nlohmann::ordered_json own = config;
	own["sweep"].erase("minAxisDiff");
	own["sweep"].erase("maxAxisDiff");
	own["sweep"].erase("axisDiffs");
	own["sweep"]["skipUnderLava"] = 20;
	runs = PlanSweep(ParseSweep(own));
	REQUIRE(runs.size() == 32);
	CHECK(runs.back().heights[0].difference == doctest::Approx(0.008246256).epsilon(1e-12));
	CHECK(*runs.back().heights[0].height > 0);
	own["stages"][2]["args"]["normalSpecs"]["minCrossingAxisDiff"] = 0.39;
	runs = PlanSweep(ParseSweep(own));
	CHECK(runs[18].heights[0].difference == doctest::Approx(0.391753744).epsilon(1e-12));
	CHECK(runs[18].skipped);

	// A setting the stage reads from its input is not known before the run: no check.
	own["stages"][2]["args"]["normalSpecs"]["minCrossingAxisDiff"] = "input:minCrossingAxisDiff";
	runs = PlanSweep(ParseSweep(own));
	CHECK(runs[18].heights.empty());
	CHECK_FALSE(runs[18].skipped);

	// The other pyramid is at the same height; a slot that is no tilting pyramid's is refused.
	config["sweep"]["skipUnderLava"] = 20;
	config["stages"][2]["args"]["platform"] = 83;
	CHECK(*PlanSweep(ParseSweep(config))[18].heights[0].height == doctest::Approx(-20.222).epsilon(1e-3));
	config["stages"][2]["args"]["platform"] = 27;
	CHECK_THROWS_WITH_AS(PlanSweep(ParseSweep(config)), doctest::Contains("\"platform\" 27"), std::runtime_error);
	config["stages"][2]["args"]["platform"] = "input:platform";
	CHECK(PlanSweep(ParseSweep(config))[18].heights.empty());

	// A stage the sweep's windows do not name keeps its own tilt in every run: no check.
	config["stages"][2]["args"].erase("platform");
	config["sweep"]["windows"].erase("dr-final");
	runs = PlanSweep(ParseSweep(config));
	CHECK(std::none_of(runs.begin(), runs.end(), [](const SweepRun& run) { return run.skipped || !run.heights.empty(); }));
}

TEST_CASE("A sweep run's config is the sweep's config with the run's tilt in it, a single run in a folder of its own")
{
	const nlohmann::ordered_json root = SweepConfigJson();
	PipelineConfig p = ParseSweep(root);
	const std::vector<SweepRun> runs = PlanSweep(p);
	const SweepRun& run = runs[6]; // the tilt 0.643174578, 0.005 above a target tilt
	const fs::path folder = fs::absolute("base/analysis/sweeps/tilt-20261208-201500") / run.name;
	const nlohmann::ordered_json made = SweepRunConfig(root, p, run, "tilt-20261208-201500");

	// The base directory comes first, as the build writes it into the copy beside the
	// executable: scripts/sc_db.py leaves it out of the config it stores only there. No other
	// folder of this machine is in the config, the run's own least of all.
	CHECK(made.begin().key() == "baseDirectory");
	CHECK_FALSE(made.contains("sweep"));
	CHECK_FALSE(made.contains("outputDirectory"));

	// It reads as a config of one run. Its paths are the sweep's, and its output goes into
	// the folder its file is in: the run's folder, wherever that is.
	PipelineConfig one = PipelineConfig::Parse(json(made), folder);
	CHECK_FALSE(one.sweep.has_value());
	REQUIRE(one.sweepRun.has_value());
	CHECK(one.sweepRun->sweep == "tilt-20261208-201500");
	CHECK(one.sweepRun->run == run.name);
	CHECK(one.outputDirectory == folder.lexically_normal());
	CHECK(one.m64 == fs::absolute("base/res/movie.m64").lexically_normal());
	CHECK(one.dllDirectory == fs::absolute("base/res").lexically_normal());
	CHECK(one.SolutionsFile("ending") == folder.lexically_normal() / "solutions" / "ending.json");
	const fs::path moved = fs::absolute("somewhere/else");
	CHECK(PipelineConfig::Parse(json(made), moved).outputDirectory == moved.lexically_normal()); // the folder moved, the output with it

	// A run's config that names an output directory has that one, as any config does:
	// scripts/sc_db.py writes one into the config of a run it makes again.
	nlohmann::ordered_json named = made;
	named["outputDirectory"] = "../analysis/reruns/one";
	CHECK(PipelineConfig::Parse(json(named), folder).outputDirectory == fs::absolute("base/analysis/reruns/one").lexically_normal());
	CHECK(*one.targetNx == -0.367464161);
	CHECK(*one.targetNz == -0.195710417);

	// The run's label names its tilt and no window: the window is the tilt's own.
	CHECK(made.at("sweepRun").at("tilt") == 0.643174578);
	CHECK_FALSE(made.at("sweepRun").contains("window"));

	// The stages the sweep names have the run's window, 0.01 to either side of its tilt, each
	// moved by its offset; the fixer, which it does not name, and every other setting are
	// the config's.
	REQUIRE(one.stages.size() == 4);
	CHECK(one.stages[0].args.at("minXzSum") == 0.63);
	CHECK(one.stages[0].args.at("tolerance") == 2);
	const json& drSpecs = one.stages[1].args.at("normalSpecs");
	CHECK(drSpecs.at("startXzSum") == 0.613174578);
	CHECK(drSpecs.at("minXzSum") == 0.613174578);
	CHECK(drSpecs.at("maxExitXzSum") == 0.633174578);
	CHECK(drSpecs.at("minCrossingAxisDiff") == 0.3);
	const json& finalSpecs = one.stages[2].args.at("normalSpecs");
	CHECK(finalSpecs.at("startXzSum") == 0.633174578); // written though the config left it to its default
	CHECK(finalSpecs.at("minXzSum") == 0.633174578);
	CHECK(finalSpecs.at("maxExitXzSum") == 0.653174578);
	CHECK(finalSpecs.at("tiltRule") == "window");
	CHECK(one.stages[1].visualize->title == run.name + " dr"); // a viewer tab for each stage of each run
	CHECK(one.stages[2].visualize->title == run.name + " the final oscillation");

	// Another tilt moves both stages by as much; a fixer the sweep names moves too.
	nlohmann::ordered_json withFixer = root;
	withFixer["sweep"]["windows"]["are-fix"] = 0.02;
	PipelineConfig q = ParseSweep(withFixer);
	const SweepRun last = PlanSweep(q).back(); // the tilt 0.668174578
	one = PipelineConfig::Parse(json(SweepRunConfig(withFixer, q, last, "s")), fs::path("x"));
	CHECK(one.stages[0].args.at("minXzSum") == 0.678174578);
	CHECK(one.stages[1].args.at("normalSpecs").at("minXzSum") == 0.638174578);
	CHECK(one.stages[1].args.at("normalSpecs").at("maxExitXzSum") == 0.658174578);
	CHECK(one.stages[2].args.at("normalSpecs").at("startXzSum") == 0.658174578);
	CHECK(one.stages[2].args.at("normalSpecs").at("maxExitXzSum") == 0.678174578);

	// A run's config of a sweep from before 2026-12-15 names its window's floor, and still loads.
	nlohmann::ordered_json older = made;
	older["sweepRun"]["window"] = 0.63;
	CHECK(PipelineConfig::Parse(json(older), folder).sweepRun->run == run.name);

	// A sweep over the axis difference too: the stages it names get the run's difference, a
	// stage it does not name keeps its own, and the run's label says which difference it is.
	nlohmann::ordered_json withDiffs = root;
	withDiffs["sweep"]["minAxisDiff"] = 0.35;
	withDiffs["sweep"]["maxAxisDiff"] = 0.39;
	withDiffs["sweep"]["axisDiffs"] = { { "dr-final", 0 } };
	PipelineConfig d = ParseSweep(withDiffs);
	const SweepRun second = PlanSweep(d)[1]; // the lowest tilt at 0.37
	const nlohmann::ordered_json madeWithDiff = SweepRunConfig(withDiffs, d, second, "s");
	CHECK(madeWithDiff.at("sweepRun").at("axisDiff") == 0.37);
	one = PipelineConfig::Parse(json(madeWithDiff), fs::path("x"));
	CHECK(one.sweepRun->run == "02-t0.6132-d0.37");
	CHECK(one.stages[1].args.at("normalSpecs").at("minCrossingAxisDiff") == 0.3);
	CHECK(one.stages[2].args.at("normalSpecs").at("minCrossingAxisDiff") == 0.37); // written though the config left it to its default
	CHECK_FALSE(made.at("sweepRun").contains("axisDiff")); // a sweep without the range labels no difference

	// A sweep's run does not start a sweep of its own.
	nlohmann::ordered_json both = made;
	both["sweep"] = root.at("sweep");
	CHECK_THROWS_WITH_AS(PipelineConfig::Parse(json(both), fs::path("x")), doctest::Contains("sweepRun"), std::runtime_error);
}
