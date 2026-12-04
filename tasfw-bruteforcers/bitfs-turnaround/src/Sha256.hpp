#pragma once
// SHA-256 (FIPS 180-4), as 64 lowercase hex digits. A run's manifest names the files the run
// used and wrote by their hashes: the executable, the game's DLL, the movie, the config, the
// hand-overs and the solutions (docs/solutions-database.md, "Publishing").
#include <filesystem>
#include <string>
#include <string_view>

std::string Sha256Hex(std::string_view bytes);
std::string Sha256File(const std::filesystem::path& file); // throws if the file cannot be read
