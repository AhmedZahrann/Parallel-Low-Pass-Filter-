#include "image.hpp"
#include "sequential/low_pass_filter.hpp"
#include "openmp/low_pass_filter.hpp"
#include "mpi/low_pass_filter.hpp"

#include <mpi.h>
#include <omp.h>

#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>

namespace
{

    bool read_integer(const std::string &prompt, int &value)
    {
        while (true)
        {
            std::cerr << prompt << std::flush;
            if (std::cin >> value)
            {
                return true;
            }

            if (std::cin.eof())
            {
                return false;
            }

            std::cout << "Invalid input. Please enter an integer.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }
    }

    bool read_double(const std::string &prompt, double &value)
    {
        while (true)
        {
            std::cerr << prompt << std::flush;
            if (std::cin >> value)
            {
                return true;
            }

            if (std::cin.eof())
            {
                return false;
            }

            std::cout << "Invalid input. Please enter a number.\n";
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }
    }

    bool read_nonempty_line(const std::string &prompt, std::string &value)
    {
        std::cerr << prompt << std::flush;

        return static_cast<bool>(
                   std::getline(std::cin >> std::ws, value)) &&
               !value.empty();
    }
    bool read_choice(int &choice)
    {
        while (true)
        {
            std::cout << "\nSelect implementation:\n"
                      << "  1. Sequential\n"
                      << "  2. OpenMP\n"
                      << "  3. MPI\n";

            if (!read_integer("Your choice (1-3): ", choice))
            {
                return false;
            }

            if (choice >= 1 && choice <= 3)
            {
                return true;
            }

            std::cout << "Please choose 1, 2, or 3.\n";
        }
    }

    bool read_kernel_size(int &kernel_size)
    {
        while (true)
        {
            if (!read_integer("Kernel size (positive odd number, e.g. 3, 5, 7): ", kernel_size))
            {
                return false;
            }

            if (kernel_size > 0 && kernel_size % 2 == 1)
            {
                return true;
            }

            std::cout << "Kernel size must be a positive odd number. Please try again.\n";
        }
    }

    bool read_alpha(double &alpha)
    {
        while (true)
        {
            if (!read_double("Blur strength alpha (0.0 - 1.0): ", alpha))
            {
                return false;
            }

            if (std::isfinite(alpha) && alpha >= 0.0 && alpha <= 1.0)
            {
                return true;
            }

            std::cout << "Alpha must be a finite number between 0.0 and 1.0. Please try again.\n";
        }
    }

    bool read_thread_count(int &thread_count)
    {
        while (true)
        {
            if (!read_integer("OpenMP thread count (positive integer): ", thread_count))
            {
                return false;
            }

            if (thread_count >= 1 && thread_count <= omp_get_num_procs())
            {
                return true;
            }

            std::cout << "Choose between 1 and " << omp_get_num_procs() << " threads.\n";
        }
    }

    bool save_output_image(
        const std::string &output_path,
        const image_io::Image &output,
        std::string &error)
    {
        const std::filesystem::path destination(output_path);
        const std::filesystem::path parent = destination.parent_path();

        if (!parent.empty())
        {
            std::error_code filesystem_error;
            std::filesystem::create_directories(parent, filesystem_error);

            if (filesystem_error)
            {
                error = "Cannot create output directory: " + filesystem_error.message();
                return false;
            }
        }

        return image_io::save_png(output_path, output, error);
    }

    void print_header()
    {
        std::cout << "\n==============================================\n"
                  << "          PARALLEL LOW-PASS FILTER\n"
                  << "==============================================\n";
    }

} // namespace

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int process_count = 1;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &process_count);

    int implementation = 0;
    int kernel_size = 3;
    int thread_count = 4;
    double alpha = 1.0;
    int input_valid = 1;

    std::string input_path;
    std::string output_path;

    // Only rank 0 interacts with the user.
    if (rank == 0)
    {
        print_header();

        input_valid = read_choice(implementation) ? 1 : 0;

        if (input_valid && !read_nonempty_line("Input image path: ", input_path))
        {
            input_valid = 0;
        }

        if (input_valid && !read_kernel_size(kernel_size))
        {
            input_valid = 0;
        }

        if (input_valid && !read_alpha(alpha))
        {
            input_valid = 0;
        }

        if (input_valid && implementation == 2 && !read_thread_count(thread_count))
        {
            input_valid = 0;
        }

        if (input_valid && !read_nonempty_line("Output PNG path: ", output_path))
        {
            input_valid = 0;
        }

        if (!input_valid)
        {
            std::cerr << "\nInput cancelled or incomplete. Exiting.\n";
        }
    }

    // Share the user's selections with every MPI process.
    MPI_Bcast(&input_valid, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (!input_valid)
    {
        MPI_Finalize();
        return 1;
    }

    MPI_Bcast(&implementation, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&kernel_size, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&alpha, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Bcast(&thread_count, 1, MPI_INT, 0, MPI_COMM_WORLD);

    image_io::Image input;
    image_io::Image output;
    std::string error;

    int application_success = 1;

    if (implementation == 3)
    {
        // MPI mode: only root reads and writes the image.
        int load_success = 1;

        if (rank == 0)
        {
            load_success = image_io::load_image(input_path, input, error) ? 1 : 0;
            if (!load_success)
            {
                std::cerr << "Could not load input image: " << error << '\n';
            }
        }

        MPI_Bcast(&load_success, 1, MPI_INT, 0, MPI_COMM_WORLD);

        if (!load_success)
        {
            MPI_Finalize();
            return 1;
        }

        if (rank == 0)
        {
            std::cout << "\nRunning MPI with " << process_count << " process(es)...\n";
            if (process_count == 1)
            {
                std::cout << "Note: only one MPI process is active. Launch with\n"
                          << "  mpirun -np 4 ./build/filter_app\n"
                          << "to use multiple processes.\n";
            }
        }

        mpi::MpiTimings timings{};
        const int local_success = mpi::apply_low_pass_filter(
                                      input,
                                      kernel_size,
                                      alpha,
                                      output,
                                      error,
                                      &timings)
                                      ? 1
                                      : 0;

        int global_filter_success = 0;
        MPI_Allreduce(
            &local_success,
            &global_filter_success,
            1,
            MPI_INT,
            MPI_MIN,
            MPI_COMM_WORLD);

        int save_success = global_filter_success;

        if (rank == 0)
        {
            if (!global_filter_success)
            {
                std::cerr << "MPI filtering failed: " << error << '\n';
            }
            else if (!save_output_image(output_path, output, error))
            {
                save_success = 0;
                std::cerr << "Could not save output image: " << error << '\n';
            }
            else
            {
                std::cout << "\nImage processed successfully!\n"
                          << "Image dimensions: " << output.width << " x " << output.height << '\n'
                          << "Kernel size: " << kernel_size << '\n'
                          << "Blur strength: " << alpha << '\n'
                          << "MPI processes: " << process_count << '\n'
                          << "MPI filter time: " << timings.total_ms << " ms\n"
                          << "Output saved to: " << output_path << '\n';
            }
        }

        MPI_Bcast(&save_success, 1, MPI_INT, 0, MPI_COMM_WORLD);
        application_success = save_success;
    }
    else
    {
        // Sequential/OpenMP mode: rank 0 performs the work.
        if (rank == 0)
        {
            if (!image_io::load_image(input_path, input, error))
            {
                application_success = 0;
                std::cerr << "Could not load input image: " << error << '\n';
            }
            else
            {
                bool filter_success = false;

                if (implementation == 1)
                {
                    std::cout << "\nRunning Sequential implementation...\n";
                    filter_success = sequential::apply_low_pass_filter(
                        input, kernel_size, alpha, output, error);
                }
                else
                {
                    std::cout << "\nRunning OpenMP with " << thread_count << " thread(s)...\n";
                    omp_set_dynamic(0);
                    omp_set_num_threads(thread_count);
                    filter_success = openmp::apply_low_pass_filter(
                        input, kernel_size, alpha, output, error);
                }

                if (!filter_success)
                {
                    application_success = 0;
                    std::cerr << "Filtering failed: " << error << '\n';
                }
                else if (!save_output_image(output_path, output, error))
                {
                    application_success = 0;
                    std::cerr << "Could not save output image: " << error << '\n';
                }
                else
                {
                    std::cout << "\nImage processed successfully!\n"
                              << "Image dimensions: " << output.width << " x " << output.height << '\n'
                              << "Kernel size: " << kernel_size << '\n'
                              << "Blur strength: " << alpha << '\n';

                    if (implementation == 2)
                    {
                        std::cout << "OpenMP threads: " << thread_count << '\n';
                    }

                    std::cout << "Output saved to: " << output_path << '\n';
                }
            }
        }

        // Keep non-root ranks in sync if the program was launched with mpirun.
        MPI_Bcast(&application_success, 1, MPI_INT, 0, MPI_COMM_WORLD);
    }

    MPI_Finalize();
    return application_success ? 0 : 1;
}
