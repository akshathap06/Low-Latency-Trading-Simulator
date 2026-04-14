#ifndef LATENCY_STATS_HPP
#define LATENCY_STATS_HPP

#include <algorithm>
#include <cstddef>
#include <vector>

inline double compute_percentile(std::vector<double> samples, double percentile)
{
    if (samples.empty())
    {
        return 0.0;
    }

    std::sort(samples.begin(), samples.end());

    double position = percentile * static_cast<double>(samples.size() - 1);
    std::size_t index = static_cast<std::size_t>(position);

    return samples[index];
}

struct HistogramBin
{
    double lower_bound_ns = 0.0;
    double upper_bound_ns = 0.0;
    int count = 0;
};

inline std::vector<HistogramBin> build_histogram(
    const std::vector<double> &samples,
    int num_bins)
{
    std::vector<HistogramBin> bins;

    if (samples.empty() || num_bins <= 0)
    {
        return bins;
    }

    double min_value = *std::min_element(samples.begin(), samples.end());
    double max_value = *std::max_element(samples.begin(), samples.end());

    if (min_value == max_value)
    {
        HistogramBin bin{};
        bin.lower_bound_ns = min_value;
        bin.upper_bound_ns = max_value;
        bin.count = static_cast<int>(samples.size());
        bins.push_back(bin);
        return bins;
    }

    double bin_width = (max_value - min_value) / static_cast<double>(num_bins);
    bins.resize(static_cast<std::size_t>(num_bins));

    for (int i = 0; i < num_bins; ++i)
    {
        bins[static_cast<std::size_t>(i)].lower_bound_ns =
            min_value + static_cast<double>(i) * bin_width;
        bins[static_cast<std::size_t>(i)].upper_bound_ns =
            min_value + static_cast<double>(i + 1) * bin_width;
        bins[static_cast<std::size_t>(i)].count = 0;
    }

    for (double sample : samples)
    {
        int bin_index = static_cast<int>((sample - min_value) / bin_width);

        if (bin_index >= num_bins)
        {
            bin_index = num_bins - 1;
        }

        bins[static_cast<std::size_t>(bin_index)].count += 1;
    }

    return bins;
}

#endif