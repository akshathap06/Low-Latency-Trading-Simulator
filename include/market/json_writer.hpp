#ifndef JSON_WRITER_HPP
#define JSON_WRITER_HPP

#include <string>

#include "market/heatmap_result.hpp"
#include "market/simulation_result.hpp"

void write_simulation_result_json(
    const SimulationResult &result,
    const std::string &filename);

void write_heatmap_result_json(
    const HeatmapResult &result,
    const std::string &filename);

#endif