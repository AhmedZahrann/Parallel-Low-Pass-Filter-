
#include "image.hpp"
#include "sequential/low_pass_filter.hpp"
#include "openmp/low_pass_filter.hpp"

#include <omp.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace
{

    constexpr int KERNEL_SIZE = 3;
    #ifndef BLUR_ALPHA
#define BLUR_ALPHA 1.0
#endif
    constexpr double ALPHA = BLUR_ALPHA;
    static_assert(ALPHA >= 0 && ALPHA <= 1);
    constexpr int REPETITIONS = 7;

    // Return the median of the measured execution times.
    double calculate_median(std::vector<double> times)
    {

        std::sort(times.begin(), times.end());

        return times[times.size() / 2];
    }

    // Execute one warm-up and then the measured repetitions.
    // Image loading and saving are deliberately outside this function.
    template <typename Filter>
    bool benchmark_filter(
        Filter filter,
        const image_io::Image &input,
        std::vector<double> &times,
        image_io::Image &last_output,
        std::string &error)
    {

        // Warm-up (not measured).
        image_io::Image warmup_output;

        if (!filter(input, KERNEL_SIZE, ALPHA,
                    warmup_output, error))
        {
            return false;
        }

        times.clear();
        times.reserve(REPETITIONS);

        // Measured repetitions.
        for (int run = 0; run < REPETITIONS; ++run)
        {

            image_io::Image output;

            const auto start = std::chrono::steady_clock::now();

            const bool success = filter(
                input, KERNEL_SIZE, ALPHA, output, error);

            const auto finish = std::chrono::steady_clock::now();

            if (!success)
            {
                return false;
            }

            const double elapsed_ms =
                std::chrono::duration<double, std::milli>(
                    finish - start)
                    .count();

            times.push_back(elapsed_ms);

            last_output = std::move(output);
        }

        return true;
    }

    // Check whether two images are pixel-identical.
    bool images_equal(
        const image_io::Image &first,
        const image_io::Image &second)
    {

        return first.width == second.width &&
               first.height == second.height &&
               first.channels == second.channels &&
               first.pixels == second.pixels;
    }

    // Measure the actual OpenMP team size outside the timed region.
    int get_actual_thread_count()
    {

        int actual_threads = 0;

#pragma omp parallel
        {
#pragma omp single
            {
                actual_threads = omp_get_num_threads();
            }
        }

        return actual_threads;
    }

    // Write one row to the CSV file.
    void write_csv_row(
        std::ofstream &csv,
        const std::string &dataset,
        int width,
        int height,
        const std::string &implementation,
        int workers,
        const std::vector<double> &times,
        double median,
        double speedup,
        double efficiency)
    {

        csv << dataset << ','
            << width << ','
            << height << ','
            << implementation << ','
            << workers << ','
            << KERNEL_SIZE << ','
            << ALPHA << ',';
        for (double time : times)
        {
            csv << time << ',';
        }

        csv << median << ','
            << speedup << ','
            << efficiency << ',' << (implementation == "Sequential" ? "REFERENCE" : "PASS") << '\n';
    }

} // namespace

int main()
{

    // Disable automatic thread-count changes.
    omp_set_dynamic(0);

    // Create benchmark output directory.
    std::filesystem::create_directories(
        "results/benchmarks");

    std::ofstream csv(
        "results/benchmarks/shared_benchmark.csv");

    if (!csv.is_open())
    {
        std::cerr << "Cannot create benchmark CSV file.\n";
        return 1;
    }

    csv << "dataset,width,height,implementation,workers,"
        << "kernel,alpha";

    for (int i = 1; i <= REPETITIONS; ++i)
    {
        csv << ",run" << i << "_ms";
    }

    csv << ",median_ms,speedup,efficiency_percent,correctness\n";

    const std::array<std::string, 2> input_paths = {
        "data/input/sample.png",
        "data/input/sample_1024x1024.png"};

    // Test each dataset separately.
    for (const std::string &input_path : input_paths)
    {

        std::cout << "\n====================================\n";
        std::cout << "Dataset: " << input_path << '\n';
        std::cout << "====================================\n";

        image_io::Image input;
        std::string error;

        // Loading is outside the measured region.
        if (!image_io::load_image(input_path, input, error))
        {

            std::cerr << error << '\n';
            return 1;
        }

        const std::string dataset =
            std::to_string(input.width) + "x" +
            std::to_string(input.height);

        std::cout << "Image: "
                  << input.width << " x "
                  << input.height << '\n';

        std::cout << "Kernel: " << KERNEL_SIZE << '\n';
        std::cout << "Alpha: " << ALPHA << "\n\n";

        // ==================================
        // 1. Sequential benchmark
        // ==================================

        std::vector<double> sequential_times;
        image_io::Image sequential_output;

        auto sequential_filter =
            [](const image_io::Image &source,
               int kernel,
               double alpha,
               image_io::Image &destination,
               std::string &error)
        {
            return sequential::apply_low_pass_filter(
                source, kernel, alpha, destination, error);
        };

        std::cout << "Running Sequential...\n";

        if (!benchmark_filter(
                sequential_filter,
                input,
                sequential_times,
                sequential_output,
                error))
        {

            std::cerr << error << '\n';
            return 1;
        }

        const double sequential_median =
            calculate_median(sequential_times);

        std::cout << "Sequential median: "
                  << sequential_median << " ms\n";

        write_csv_row(
            csv, dataset,
            input.width, input.height,
            "Sequential", 1,
            sequential_times,
            sequential_median,
            1.0, 100.0);

        // ==================================
        // 2. OpenMP benchmark: 1 and 2 threads
        // ==================================

        const std::array<int, 4> thread_counts = {1, 2, 4, 8};
        for (int requested_threads : thread_counts)
        {

            omp_set_num_threads(requested_threads);

            const int actual_threads = get_actual_thread_count();

            std::vector<double> parallel_times;
            image_io::Image parallel_output;

            auto openmp_filter =
                [](const image_io::Image &source,
                   int kernel,
                   double alpha,
                   image_io::Image &destination,
                   std::string &error)
            {
                return openmp::apply_low_pass_filter(
                    source, kernel, alpha, destination, error);
            };

            std::cout << "\nRunning OpenMP with "
                      << actual_threads << " threads...\n";

            if (!benchmark_filter(
                    openmp_filter,
                    input,
                    parallel_times,
                    parallel_output,
                    error))
            {

                std::cerr << error << '\n';
                return 1;
            }

            // Correctness check.
            if (!images_equal(
                    sequential_output, parallel_output))
            {

                std::cerr << "OpenMP correctness check FAILED!\n";
                return 1;
            }

            const double parallel_median =
                calculate_median(parallel_times);

            const double speedup =
                sequential_median / parallel_median;

            const double efficiency =
                (speedup / actual_threads) * 100.0;

            std::cout << "Correctness: PASSED\n";

            std::cout << "Median: "
                      << parallel_median << " ms\n";

            std::cout << "Speedup: "
                      << speedup << "x\n";

            std::cout << "Efficiency: "
                      << efficiency << "%\n";

            write_csv_row(
                csv, dataset,
                input.width, input.height,
                "OpenMP", actual_threads,
                parallel_times,
                parallel_median,
                speedup,
                efficiency);
        }

        csv.flush();
    }

    csv.close();

    std::cout << "\n====================================\n";
    std::cout << "Shared-memory benchmarks completed!\n";
    std::cout << "Results saved to:\n";
    std::cout << "results/benchmarks/shared_benchmark.csv\n";
    std::cout << "====================================\n";

    return 0;
}
