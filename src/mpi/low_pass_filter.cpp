
#include "low_pass_filter.hpp"

#include <mpi.h>

#include <algorithm>
#include <cmath>
#include <climits>
#include <cstddef>
#include <limits>
#include <vector>

namespace mpi
{

    bool apply_low_pass_filter(
        const image_io::Image &root_input,
        int kernel_size,
        double alpha,
        image_io::Image &root_output,
        std::string &error,
        MpiTimings *timings)
    {
        {
            const double total_start = MPI_Wtime();

            double broadcast_seconds = 0.0;
            double scatter_seconds = 0.0;
            double halo_seconds = 0.0;
            double compute_seconds = 0.0;
            double gather_seconds = 0.0;

            double stage_start = 0.0;

            int rank;
            int process_count;

            MPI_Comm_rank(MPI_COMM_WORLD, &rank);
            MPI_Comm_size(MPI_COMM_WORLD, &process_count);

            // =========================================
            // 1. Distribute configuration from root.
            // =========================================

            stage_start = MPI_Wtime();

            MPI_Bcast(
                &kernel_size, 1, MPI_INT, 0, MPI_COMM_WORLD);

            MPI_Bcast(
                &alpha, 1, MPI_DOUBLE, 0, MPI_COMM_WORLD);

            broadcast_seconds += MPI_Wtime() - stage_start;

            // =========================================
            // 2. Root validates and broadcasts metadata.
            // =========================================

            int metadata[3] = {0, 0, 0};
            int input_valid = 1;

            if (rank == 0)
            {

                if (!root_input.is_valid())
                {

                    input_valid = 0;
                    error = "Root input image is invalid.";
                }
                else
                {

                    metadata[0] = root_input.width;
                    metadata[1] = root_input.height;
                    metadata[2] = root_input.channels;
                }
            }

            // Measure input_valid broadcast
            stage_start = MPI_Wtime();

            MPI_Bcast(
                &input_valid, 1, MPI_INT, 0, MPI_COMM_WORLD);

            broadcast_seconds += MPI_Wtime() - stage_start;

            // All processes receive the same validation result.
            if (!input_valid)
            {

                if (rank != 0)
                {
                    error = "Root failed to load a valid image.";
                }

                return false;
            }

            // Measure metadata broadcast
            stage_start = MPI_Wtime();

            MPI_Bcast(
                metadata, 3, MPI_INT, 0, MPI_COMM_WORLD);

            broadcast_seconds += MPI_Wtime() - stage_start;

            const int width = metadata[0];
            const int height = metadata[1];
            const int channels = metadata[2];

            // =========================================
            // 3. Validate parameters.
            // =========================================

            if (kernel_size <= 0 || kernel_size % 2 == 0)
            {

                error = "Kernel size must be a positive odd number.";
                return false;
            }

            if (!std::isfinite(alpha) || alpha < 0.0 || alpha > 1.0)
            {

                error = "Alpha must be between 0 and 1.";
                return false;
            }

            if (process_count > height)
            {

                error = "Number of MPI processes cannot exceed image height.";
                return false;
            }

            const int radius = kernel_size / 2;

            // =========================================
            // 4. Calculate image and communication sizes.
            // =========================================

            const std::size_t row_bytes =
                static_cast<std::size_t>(width) * channels;

            const std::size_t total_bytes =
                row_bytes * static_cast<std::size_t>(height);

            // MPI_Scatterv and MPI_Gatherv use int counts
            // and displacements in this implementation.

            if (row_bytes > static_cast<std::size_t>(INT_MAX) ||
                total_bytes > static_cast<std::size_t>(INT_MAX))
            {

                error = "Image is too large for MPI int counts.";
                return false;
            }

            const int min_local_rows = height / process_count;

            // For multiple processes, each process must own
            // enough rows to send its complete halo to a neighbor.

            if (process_count > 1 && min_local_rows < radius)
            {

                error = "Too many processes for the selected kernel size.";
                return false;
            }

            const std::size_t halo_bytes =
                static_cast<std::size_t>(radius) * row_bytes;

            if (halo_bytes > static_cast<std::size_t>(INT_MAX))
            {

                error = "MPI halo message is too large.";
                return false;
            }

            const std::size_t max_local_rows =
                static_cast<std::size_t>(height / process_count) + (height % process_count != 0 ? 1 : 0);

            const std::size_t max_size =
                std::numeric_limits<std::size_t>::max();

            if (static_cast<std::size_t>(radius) >
                (max_size - max_local_rows) / 2)
            {

                error = "Halo dimensions overflow.";
                return false;
            }

            const std::size_t max_extended_rows =
                max_local_rows + 2 * static_cast<std::size_t>(radius);

            if (row_bytes != 0 &&
                max_extended_rows > max_size / row_bytes)
            {

                error = "Extended image dimensions overflow.";
                return false;
            }

            const int halo_count = static_cast<int>(halo_bytes);

            const double kernel_area =
                static_cast<double>(kernel_size) * kernel_size;

            // =========================================
            // 5. Calculate row distribution.
            // =========================================

            std::vector<int> row_counts(process_count);
            std::vector<int> row_starts(process_count);

            std::vector<int> byte_counts(process_count);
            std::vector<int> byte_displacements(process_count);

            const int base_rows = height / process_count;
            const int remainder = height % process_count;

            int next_row = 0;

            for (int p = 0; p < process_count; ++p)
            {

                // First 'remainder' processes receive one extra row.
                const int rows =
                    base_rows + (p < remainder ? 1 : 0);

                row_counts[p] = rows;
                row_starts[p] = next_row;

                const std::size_t bytes =
                    static_cast<std::size_t>(rows) * row_bytes;

                const std::size_t displacement =
                    static_cast<std::size_t>(next_row) * row_bytes;

                byte_counts[p] = static_cast<int>(bytes);
                byte_displacements[p] = static_cast<int>(displacement);

                next_row += rows;
            }

            const int local_rows = row_counts[rank];

            // =========================================
            // 6. Scatter original image rows.
            // =========================================

            std::vector<unsigned char> local_owned(
                static_cast<std::size_t>(byte_counts[rank]));

            const unsigned char *send_buffer =
                (rank == 0) ? root_input.pixels.data() : nullptr;
            stage_start = MPI_Wtime();

            MPI_Scatterv(
                send_buffer,
                byte_counts.data(),
                byte_displacements.data(),
                MPI_UNSIGNED_CHAR,

                local_owned.data(),
                byte_counts[rank],
                MPI_UNSIGNED_CHAR,

                0,
                MPI_COMM_WORLD);
            scatter_seconds = MPI_Wtime() - stage_start;

            // =========================================
            // 7. Prepare local image with halo rows.
            // =========================================

            const std::size_t extended_rows =
                static_cast<std::size_t>(local_rows) + 2 * static_cast<std::size_t>(radius);

            std::vector<unsigned char> extended(
                extended_rows * row_bytes, 0);

            // Copy owned rows into the center.
            std::copy(
                local_owned.begin(),
                local_owned.end(),
                extended.begin() + static_cast<std::size_t>(radius) * row_bytes);

            const int previous =
                (rank == 0) ? MPI_PROC_NULL : rank - 1;

            const int next =
                (rank == process_count - 1)
                    ? MPI_PROC_NULL
                    : rank + 1;

            // =========================================
            // 8. Exchange halo rows.
            // =========================================

            stage_start = MPI_Wtime();
            if (radius > 0 && process_count > 1)
            {

                // Send our first rows to the previous process.
                // Receive the next process's first rows
                // as our bottom halo.

                MPI_Sendrecv(
                    local_owned.data(),
                    halo_count,
                    MPI_UNSIGNED_CHAR,
                    previous,
                    100,

                    extended.data() + (static_cast<std::size_t>(radius) + local_rows) * row_bytes,
                    halo_count,
                    MPI_UNSIGNED_CHAR,
                    next,
                    100,

                    MPI_COMM_WORLD,
                    MPI_STATUS_IGNORE);

                // Send our last rows to the next process.
                // Receive the previous process's last rows
                // as our top halo.

                MPI_Sendrecv(
                    local_owned.data() + static_cast<std::size_t>(local_rows - radius) * row_bytes,
                    halo_count,
                    MPI_UNSIGNED_CHAR,
                    next,
                    101,

                    extended.data(),
                    halo_count,
                    MPI_UNSIGNED_CHAR,
                    previous,
                    101,

                    MPI_COMM_WORLD,
                    MPI_STATUS_IGNORE);
            }
            halo_seconds = MPI_Wtime() - stage_start;

            // =========================================
            // 9. Handle global image boundaries.
            // =========================================

            // First process replicates the first image row.
            if (rank == 0)
            {

                for (int h = 0; h < radius; ++h)
                {

                    std::copy_n(
                        local_owned.data(),
                        row_bytes,
                        extended.data() + static_cast<std::size_t>(h) * row_bytes);
                }
            }

            // Last process replicates the last image row.
            if (rank == process_count - 1)
            {

                const unsigned char *last_owned_row =
                    local_owned.data() + static_cast<std::size_t>(local_rows - 1) * row_bytes;

                for (int h = 0; h < radius; ++h)
                {

                    std::copy_n(
                        last_owned_row,
                        row_bytes,
                        extended.data() + (static_cast<std::size_t>(radius) + local_rows + h) * row_bytes);
                }
            }

            // =========================================
            // 10. Filter locally owned rows.
            // =========================================

            std::vector<unsigned char> local_output(
                static_cast<std::size_t>(byte_counts[rank]));

            stage_start = MPI_Wtime();
            for (int local_y = 0; local_y < local_rows; ++local_y)
            {

                const int center_y = local_y + radius;

                for (int x = 0; x < width; ++x)
                {

                    const std::size_t output_index =
                        static_cast<std::size_t>(local_y) * row_bytes + static_cast<std::size_t>(x) * channels;

                    const std::size_t center_index =
                        static_cast<std::size_t>(center_y) * row_bytes + static_cast<std::size_t>(x) * channels;

                    for (int c = 0; c < 3; ++c)
                    {

                        double sum = 0.0;

                        for (int dy = -radius; dy <= radius; ++dy)
                        {

                            const int neighbor_y = center_y + dy;

                            for (int dx = -radius; dx <= radius; ++dx)
                            {

                                const int neighbor_x =
                                    static_cast<int>(
                                        std::clamp(
                                            static_cast<long long>(x) + dx,
                                            0LL,
                                            static_cast<long long>(width - 1)));

                                const std::size_t neighbor_index =
                                    static_cast<std::size_t>(neighbor_y) * row_bytes + static_cast<std::size_t>(neighbor_x) * channels + c;

                                sum += extended[neighbor_index];
                            }
                        }

                        const double blurred_value =
                            sum / kernel_area;

                        const double original_value =
                            extended[center_index + c];

                        const double blended_value =
                            (1.0 - alpha) * original_value + alpha * blurred_value;

                        const long rounded_value =
                            static_cast<long>(blended_value + 0.5);

                        local_output[output_index + c] =
                            static_cast<unsigned char>(
                                std::clamp(rounded_value, 0L, 255L));
                    }

                    // Preserve the original alpha channel.
                    local_output[output_index + 3] =
                        extended[center_index + 3];
                }
            }
            compute_seconds = MPI_Wtime() - stage_start;

            // =========================================
            // 11. Prepare final image on root.
            // =========================================

            if (rank == 0)
            {

                root_output.width = width;
                root_output.height = height;
                root_output.channels = channels;

                root_output.pixels.resize(total_bytes);
            }

            // =========================================
            // 12. Gather processed rows.
            // =========================================

            unsigned char *receive_buffer =
                (rank == 0) ? root_output.pixels.data() : nullptr;
            stage_start = MPI_Wtime();

            MPI_Gatherv(
                local_output.data(),
                byte_counts[rank],
                MPI_UNSIGNED_CHAR,

                receive_buffer,
                byte_counts.data(),
                byte_displacements.data(),
                MPI_UNSIGNED_CHAR,

                0,
                MPI_COMM_WORLD);
            gather_seconds = MPI_Wtime() - stage_start;

            // Measure total time on this process.
            const double total_seconds =
                MPI_Wtime() - total_start;

            // Communication time on this process.
            const double communication_seconds =
                broadcast_seconds +
                scatter_seconds +
                halo_seconds +
                gather_seconds;

            // Collect local measurements.
            const double local_metrics[7] = {
                total_seconds,
                broadcast_seconds,
                scatter_seconds,
                halo_seconds,
                compute_seconds,
                gather_seconds,
                communication_seconds};

            double maximum_metrics[7] = {0.0};

            // Obtain the maximum time across all processes.
            MPI_Reduce(
                local_metrics,
                maximum_metrics,
                7,
                MPI_DOUBLE,
                MPI_MAX,
                0,
                MPI_COMM_WORLD);

            // Only rank 0 receives and stores the final timings.
            if (rank == 0 && timings != nullptr)
            {

                timings->total_ms =
                    maximum_metrics[0] * 1000.0;

                timings->broadcast_ms =
                    maximum_metrics[1] * 1000.0;

                timings->scatter_ms =
                    maximum_metrics[2] * 1000.0;

                timings->halo_ms =
                    maximum_metrics[3] * 1000.0;

                timings->compute_ms =
                    maximum_metrics[4] * 1000.0;

                timings->gather_ms =
                    maximum_metrics[5] * 1000.0;

                timings->communication_ms =
                    maximum_metrics[6] * 1000.0;
            }

            error.clear();

            return true;
        }
    }
}
