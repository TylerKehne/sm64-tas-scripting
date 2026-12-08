#include <doctest/doctest.h>

#include <PipelineConfig.hpp>
#include <Sha256.hpp>
#include <SolutionSet.hpp>
#include <StageArgs.hpp>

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
