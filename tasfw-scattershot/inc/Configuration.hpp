#pragma once
#include <concepts>
#include <cstdint>
#include <filesystem>
#include <string>
#include <type_traits>
#include <vector>

#ifndef CONFIGURATION_H
#define CONFIGURATION_H

class Configuration
{
public:
    int StartFrame;
    int PelletMaxScripts;
    int PelletMaxFrameDistance;
    int MaxBlocks;
    int TotalThreads;
    long long MaxShots;
    int PelletsPerShot;
    int ShotsPerUpdate;
    int StartFromRootEveryNShots;
    int MaxConsecutiveFailedPellets;
    int MaxSolutions;
    int Seed;
    bool FitnessTieGoesToNewBlock;
    bool Deterministic;
    int CsvSamplePeriod; // The CSV holds every nth new block of the search, counted over all threads, and every block the search forces into it (ForceAddToCsv). 0: the forced blocks only. Below 0: no CSV.
    std::filesystem::path M64Path;
    std::string CsvOutputDirectory;
    std::vector<std::filesystem::path> ResourcePaths;

    template <class TContainer, typename TElement = typename TContainer::value_type>
        requires std::is_same_v<TElement, std::string>
    void SetResourcePaths(const TContainer& container);
};

//Include template method implementations
#include "Configuration.t.hpp"

#endif
