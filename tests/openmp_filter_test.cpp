
#include "sequential/low_pass_filter.hpp"
#include "openmp/low_pass_filter.hpp"

#include <iostream>
#include <omp.h>
#include <string>

int main(int argc, char *argv[])
{

    const std::string input_path =
        (argc >= 2) ? argv[1] : input_path;
    {

        std::string error;

        // Determine the actual number of active threads.
        int actual_threads = 0;

#pragma omp parallel
        {
#pragma omp single
            {
                actual_threads = omp_get_num_threads();
            }
        }

        std::cout << "OpenMP threads: " << actual_threads << "\n\n";

        // Load original image.
        image_io::Image original;

        if (!image_io::load_image(
                "data/input/sample.png", original, error))
        {

            std::cerr << error << '\n';
            return 1;
        }

        struct FilterConfig
        {
            int kernel_size;
            double alpha;
            const char *output_path;
        };

        const FilterConfig configurations[] = {
            {3, 1.0, "results/images/omp_k3.png"},
            {5, 0.5, "results/images/omp_k5.png"},
            {7, 0.75, "results/images/omp_k7.png"},
            {9, 1.0, "results/images/omp_k9.png"},
            {3, 0.0, "results/images/omp_alpha0.png"}};

        // Test every configuration.
        for (const auto &config : configurations)
        {

            image_io::Image sequential_result;
            image_io::Image parallel_result;

            // Calculate sequential reference.
            if (!sequential::apply_low_pass_filter(
                    original,
                    config.kernel_size,
                    config.alpha,
                    sequential_result,
                    error))
            {

                std::cerr << error << '\n';
                return 1;
            }

            // Calculate OpenMP result.
            if (!openmp::apply_low_pass_filter(
                    original,
                    config.kernel_size,
                    config.alpha,
                    parallel_result,
                    error))
            {

                std::cerr << error << '\n';
                return 1;
            }

            // Compare complete images.
            if (sequential_result.width != parallel_result.width ||
                sequential_result.height != parallel_result.height ||
                sequential_result.pixels != parallel_result.pixels)
            {

                std::cerr << "FAILED: Kernel "
                          << config.kernel_size
                          << ", alpha = " << config.alpha << '\n';

                return 1;
            }

            // Save parallel output.
            if (!image_io::save_png(
                    config.output_path, parallel_result, error))
            {

                std::cerr << error << '\n';
                return 1;
            }

            std::cout << "PASSED: Kernel "
                      << config.kernel_size
                      << ", alpha = " << config.alpha
                      << " (identical to sequential)\n";
        }

        std::cout << "\nAll OpenMP correctness tests passed!\n";

        return 0;
    }
}