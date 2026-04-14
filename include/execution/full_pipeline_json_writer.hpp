#ifndef FULL_PIPELINE_JSON_WRITER_HPP
#define FULL_PIPELINE_JSON_WRITER_HPP

#include <string>

#include "execution/full_pipeline_result.hpp"

void write_full_pipeline_result_json(
    const FullPipelineResult &result,
    const std::string &filename);

#endif