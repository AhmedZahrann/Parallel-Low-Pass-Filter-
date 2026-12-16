
#include "image.hpp"
#include "sequential/low_pass_filter.hpp"
#include "mpi/low_pass_filter.hpp"
#include <sstream>
#include <cmath>
#include <mpi.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include <utility>

namespace
{

    constexpr int KERNEL_SIZE = 3;
    #ifndef BLUR_ALPHA
#define BLUR_ALPHA 1.0
#endif
    constexpr double ALPHA = BLUR_ALPHA;
    static_assert(ALPHA >= 0 && ALPHA <= 1);
    constexpr int REPETITIONS = 7;

    double calculate_median(std::vector<double> values)
    {

        std::sort(values.begin(), values.end());

        return values[values.size() / 2];
    }

    bool load_sequential_baseline(
        const std::string &csv_path,
        const std::string &dataset,
        double &baseline_ms,
        std::string &error)
    {

        std::ifstream file(csv_path);

        if (!file.is_open())
        {
            error = "Cannot open shared benchmark CSV: " + csv_path;
            return false;
        }

        std::string line;

        if (!std::getline(file, line))
        {
            error = "Benchmark CSV is empty.";
            return false;
        }

        // Read the CSV header.
        std::vector<std::string> headers;
        std::stringstream header_stream(line);
        std::string field;

        while (std::getline(header_stream, field, ','))
        {
            headers.push_back(field);
        }

        auto find_column = [&](const std::string &name)
        {
            auto it = std::find(headers.begin(), headers.end(), name);

            if (it == headers.end())
            {
                return headers.size();
            }

            return static_cast<std::size_t>(
                std::distance(headers.begin(), it));
        };

        const std::size_t dataset_col = find_column("dataset");
        const std::size_t implementation_col =
            find_column("implementation");
        const std::size_t median_col = find_column("median_ms");

        if (dataset_col == headers.size() ||
            implementation_col == headers.size() ||
            median_col == headers.size())
        {

            error = "Required columns are missing from shared CSV.";
            return false;
        }

        // Find the Sequential row for the requested image.
        while (std::getline(file, line))
        {

            std::vector<std::string> fields;
            std::stringstream line_stream(line);

            while (std::getline(line_stream, field, ','))
            {
                fields.push_back(field);
            }

            const std::size_t required_size =
                std::max({dataset_col,
                          implementation_col,
                          median_col}) +
                1;

            if (fields.size() < required_size)
            {
                continue;
            }

            if (fields[dataset_col] == dataset &&
                fields[implementation_col] == "Sequential")
            {

                try
                {
                    baseline_ms = std::stod(fields[median_col]);
                }
                catch (...)
                {
                    error = "Invalid Sequential baseline in CSV.";
                    return false;
                }

                if (!std::isfinite(baseline_ms) || baseline_ms <= 0.0)
                {
                    error = "Sequential baseline must be positive and finite.";
                    return false;
                }

                error.clear();
                return true;
            }
        }

        error = "Sequential baseline not found for " + dataset;
        return false;
    }

    bool images_equal(
        const image_io::Image &first,
        const image_io::Image &second)
    {

        return first.width == second.width &&
               first.height == second.height &&
               first.channels == second.channels &&
               first.pixels == second.pixels;
    }

    bool check_all_processes(int local_success)
    {

        int global_success = 0;

        MPI_Allreduce(
            &local_success,
            &global_success,
            1,
            MPI_INT,
            MPI_MIN,
            MPI_COMM_WORLD);

        return global_success == 1;
    }

} // namespace

int main(int argc, char *argv[])
{

    MPI_Init(&argc, &argv);

    int rank;
    int process_count;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &process_count);

    // Supported MPI process configurations.
    int configuration_valid =
        (process_count == 1 ||
         process_count == 2 ||
         process_count == 4 ||
         process_count == 8)
            ? 1
            : 0;

    if (!configuration_valid && rank == 0)
    {
        std::cerr << "This benchmark supports 1, 2, 4, or 8 processes only.\n";
    }

    MPI_Bcast(
        &configuration_valid,
        1,
        MPI_INT,
        0,
        MPI_COMM_WORLD);

    if (!configuration_valid)
    {
        MPI_Finalize();
        return 1;
    }

    const std::array<std::string, 2> input_paths = {
        "data/input/sample.png",
        "data/input/sample_1024x1024.png"};

    // ==========================================
    // Prepare CSV file on root.
    // ==========================================

    std::ofstream csv;

    int csv_ready = 1;

    if (rank == 0)
    {

        std::filesystem::create_directories(
            "results/benchmarks");

        const std::string csv_path =
            "results/benchmarks/mpi_benchmark.csv";

        const bool needs_header =
            !std::filesystem::exists(csv_path) ||
            std::filesystem::file_size(csv_path) == 0;

        csv.open(csv_path, std::ios::app);

        if (!csv.is_open())
        {

            csv_ready = 0;
        }
        else
        {

            csv << std::fixed << std::setprecision(6);

            if (needs_header)
            {

                csv << "dataset,width,height,processes,"
                    << "kernel,alpha,sequence_median_ms";

                for (int i = 1; i <= REPETITIONS; ++i)
                {
                    csv << ",total_run" << i << "_ms";
                }

                csv << ",mpi_median_ms"
                    << ",broadcast_median_ms"
                    << ",scatter_median_ms"
                    << ",halo_median_ms"
                    << ",compute_median_ms"
                    << ",gather_median_ms"
                    << ",communication_median_ms"
                    << ",communication_percent"
                    << ",speedup"
                    << ",efficiency_percent"
                    << ",correctness\n";
            }
        }
    }

    MPI_Bcast(
        &csv_ready, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (!csv_ready)
    {
        MPI_Finalize();
        return 1;
    }

    if (rank == 0)
    {

        std::cout << "\nMPI benchmark using "
                  << process_count << " process(es)\n";
    }

    // ==========================================
    // Process each dataset.
    // ==========================================

    for (const std::string &input_path : input_paths)
    {

        image_io::Image input;

        std::string error;

        int load_success = 1;

        // Only root loads the original image.
        if (rank == 0)
        {

            if (!image_io::load_image(
                    input_path, input, error))
            {

                std::cerr << error << '\n';
                load_success = 0;
            }
        }

        MPI_Bcast(
            &load_success, 1, MPI_INT, 0, MPI_COMM_WORLD);

        if (!load_success)
        {
            csv.close();
            MPI_Finalize();
            return 1;
        }

        const std::string dataset =
            std::to_string(input.width) + "x" +
            std::to_string(input.height);

        if (rank == 0)
        {

            std::cout << "\n====================================\n";
            std::cout << "Dataset: " << dataset << '\n';
            std::cout << "MPI processes: " << process_count << '\n';
            std::cout << "====================================\n";
        }

        // ======================================
        // 1. Load common Sequential baseline.
        // ======================================

        image_io::Image sequential_output;

        double sequential_median = 0.0;

        int sequential_success = 1;

        if (rank == 0)
        {

            std::cout << "Loading common Sequential baseline...\n";

            sequential_success = load_sequential_baseline(
                                     "results/benchmarks/shared_benchmark.csv",
                                     dataset,
                                     sequential_median,
                                     error)
                                     ? 1
                                     : 0;

            if (sequential_success)
            {

                std::cout << "Common Sequential baseline: "
                          << sequential_median << " ms\n";

                // Run Sequential once for correctness verification.
                // This execution is NOT timed or used as the baseline.

                sequential_success =
                    sequential::apply_low_pass_filter(
                        input,
                        KERNEL_SIZE,
                        ALPHA,
                        sequential_output,
                        error)
                        ? 1
                        : 0;
            }

            if (!sequential_success)
            {
                std::cerr << error << '\n';
            }
        }

        MPI_Bcast(
            &sequential_success,
            1,
            MPI_INT,
            0,
            MPI_COMM_WORLD);

        if (!sequential_success)
        {
            csv.close();
            MPI_Finalize();
            return 1;
        }

        // ======================================
        // 2. MPI warm-up.
        // ======================================

        MPI_Barrier(MPI_COMM_WORLD);

        image_io::Image warmup_output;

        mpi::MpiTimings warmup_timings;

        const int warmup_success =
            mpi::apply_low_pass_filter(
                input,
                KERNEL_SIZE,
                ALPHA,
                warmup_output,
                error,
                &warmup_timings)
                ? 1
                : 0;

        if (!check_all_processes(warmup_success))
        {

            if (rank == 0)
            {
                std::cerr << "MPI warm-up failed: "
                          << error << '\n';
            }

            csv.close();
            MPI_Finalize();
            return 1;
        }

        // ======================================
        // 3. Collect seven MPI measurements.
        // ======================================

        std::vector<double> total_times;
        std::vector<double> broadcast_times;
        std::vector<double> scatter_times;
        std::vector<double> halo_times;
        std::vector<double> compute_times;
        std::vector<double> gather_times;
        std::vector<double> communication_times;

        image_io::Image final_mpi_output;

        for (int run = 0; run < REPETITIONS; ++run)
        {

            // Synchronize before each measurement.
            MPI_Barrier(MPI_COMM_WORLD);

            image_io::Image mpi_output;

            mpi::MpiTimings timings;

            const int local_success =
                mpi::apply_low_pass_filter(
                    input,
                    KERNEL_SIZE,
                    ALPHA,
                    mpi_output,
                    error,
                    &timings)
                    ? 1
                    : 0;

            if (!check_all_processes(local_success))
            {

                if (rank == 0)
                {
                    std::cerr << "MPI benchmark failed: "
                              << error << '\n';
                }

                csv.close();
                MPI_Finalize();
                return 1;
            }

            if (rank == 0)
            {

                total_times.push_back(timings.total_ms);

                broadcast_times.push_back(
                    timings.broadcast_ms);

                scatter_times.push_back(
                    timings.scatter_ms);

                halo_times.push_back(
                    timings.halo_ms);

                compute_times.push_back(
                    timings.compute_ms);

                gather_times.push_back(
                    timings.gather_ms);

                communication_times.push_back(
                    timings.communication_ms);

                final_mpi_output = std::move(mpi_output);
            }
        }

        // ======================================
        // 4. Verify correctness.
        // ======================================

        int correctness = 1;

        if (rank == 0)
        {

            correctness = images_equal(
                              sequential_output,
                              final_mpi_output)
                              ? 1
                              : 0;

            std::cout << "\nCorrectness: "
                      << (correctness ? "PASSED" : "FAILED")
                      << '\n';
        }

        MPI_Bcast(
            &correctness, 1, MPI_INT, 0, MPI_COMM_WORLD);

        if (!correctness)
        {

            if (rank == 0)
            {
                std::cerr << "MPI result differs from sequential!\n";
            }

            csv.close();
            MPI_Finalize();
            return 1;
        }

        // ======================================
        // 5. Calculate statistics.
        // ======================================

        if (rank == 0)
        {

            const double mpi_median =
                calculate_median(total_times);

            const double speedup =
                sequential_median / mpi_median;

            const double efficiency =
                speedup / process_count * 100.0;

            const double communication_median =
                calculate_median(communication_times);

            const double communication_percent =
                communication_median / mpi_median * 100.0;

            const double broadcast_median =
                calculate_median(broadcast_times);

            const double scatter_median =
                calculate_median(scatter_times);

            const double halo_median =
                calculate_median(halo_times);

            const double compute_median =
                calculate_median(compute_times);

            const double gather_median =
                calculate_median(gather_times);

            // ==================================
            // 6. Display results.
            // ==================================

            std::cout << "\nMPI performance results:\n";

            std::cout << "MPI median: "
                      << mpi_median << " ms\n";

            std::cout << "Broadcast: "
                      << broadcast_median << " ms\n";

            std::cout << "Scatter: "
                      << scatter_median << " ms\n";

            std::cout << "Halo exchange: "
                      << halo_median << " ms\n";

            std::cout << "Computation: "
                      << compute_median << " ms\n";

            std::cout << "Gather: "
                      << gather_median << " ms\n";

            std::cout << "Communication total: "
                      << communication_median << " ms\n";

            std::cout << "Communication percentage: "
                      << communication_percent << "%\n";

            std::cout << "Speedup: "
                      << speedup << "x\n";

            std::cout << "Efficiency: "
                      << efficiency << "%\n";

            // ==================================
            // 7. Write CSV row.
            // ==================================

            csv << dataset << ','
                << input.width << ','
                << input.height << ','
                << process_count << ','
                << KERNEL_SIZE << ','
                << ALPHA << ','
                << sequential_median;

            for (double time : total_times)
            {
                csv << ',' << time;
            }

            csv << ','
                << mpi_median << ','
                << broadcast_median << ','
                << scatter_median << ','
                << halo_median << ','
                << compute_median << ','
                << gather_median << ','
                << communication_median << ','
                << communication_percent << ','
                << speedup << ','
                << efficiency << ','
                << "PASS\n";

            csv.flush();
        }
    }

    if (rank == 0)
    {

        csv.close();

        std::cout << "\n====================================\n";
        std::cout << "MPI benchmarks completed!\n";
        std::cout << "Results: results/benchmarks/mpi_benchmark.csv\n";
        std::cout << "====================================\n";
    }

    MPI_Finalize();

    return 0;
}
