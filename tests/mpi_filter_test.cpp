
#include "sequential/low_pass_filter.hpp"
#include "mpi/low_pass_filter.hpp"

#include <mpi.h>

#include <iostream>
#include <string>

int main(int argc, char *argv[])
{

    MPI_Init(&argc, &argv);

    const std::string input_path =
        (argc >= 2) ? argv[1] : "data/input/sample.png";

    int rank;
    int process_count;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &process_count);

    if (rank == 0)
    {
        std::cout << "MPI processes: " << process_count << "\n\n";
    }

    // Only Process 0 loads the original image.
    image_io::Image original;

    std::string error;
    int load_success = 1;

    if (rank == 0)
    {

        if (!image_io::load_image(
                input_path, original, error))
        {

            std::cerr << error << '\n';
            load_success = 0;
        }
    }

    // All processes must know whether loading succeeded.
    MPI_Bcast(
        &load_success, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (!load_success)
    {
        MPI_Finalize();
        return 1;
    }

    struct FilterConfig
    {
        int kernel_size;
        double alpha;
        const char *output_path;
    };

    const FilterConfig configurations[] = {

        {3, 1.0, "results/images/mpi_k3.png"},

        {5, 0.5, "results/images/mpi_k5.png"},

        {7, 0.75, "results/images/mpi_k7.png"},

        {9, 1.0, "results/images/mpi_k9.png"},

        {3, 0.0, "results/images/mpi_alpha0.png"}};

    int tests_passed = 1;

    for (const auto &config : configurations)
    {

        image_io::Image mpi_result;

        // All processes participate in the MPI filter.
        if (!mpi::apply_low_pass_filter(
                original,
                config.kernel_size,
                config.alpha,
                mpi_result,
                error))
        {

            if (rank == 0)
            {
                std::cerr << "MPI filtering failed: "
                          << error << '\n';
            }

            tests_passed = 0;
            break;
        }

        // Only root compares and saves the complete image.
        if (rank == 0)
        {

            image_io::Image sequential_result;

            if (!sequential::apply_low_pass_filter(
                    original,
                    config.kernel_size,
                    config.alpha,
                    sequential_result,
                    error))
            {

                std::cerr << error << '\n';
                tests_passed = 0;
                continue;
            }

            // Pixel-by-pixel equivalence.
            if (sequential_result.width != mpi_result.width ||
                sequential_result.height != mpi_result.height ||
                sequential_result.pixels != mpi_result.pixels)
            {

                std::cerr << "FAILED: Kernel "
                          << config.kernel_size
                          << ", alpha = " << config.alpha
                          << '\n';

                tests_passed = 0;
                continue;
            }

            std::cout << "PASSED: Kernel "
                      << config.kernel_size
                      << ", alpha = " << config.alpha
                      << " (identical to sequential)\n";

            if (!image_io::save_png(
                    config.output_path, mpi_result, error))
            {

                std::cerr << error << '\n';
                tests_passed = 0;
            }
        }
    }

    // Broadcast final test status to all processes.
    MPI_Bcast(
        &tests_passed, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (rank == 0)
    {

        if (tests_passed)
        {
            std::cout << "\nAll MPI correctness tests passed!\n";
        }
        else
        {
            std::cout << "\nSome MPI correctness tests failed.\n";
        }
    }

    MPI_Finalize();

    return tests_passed ? 0 : 1;
}
