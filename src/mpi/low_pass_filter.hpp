
#pragma once

#include <string>
#include "image.hpp"

namespace mpi
{

    struct MpiTimings
    {
        double total_ms = 0.0;
        double broadcast_ms = 0.0;
        double scatter_ms = 0.0;
        double halo_ms = 0.0;
        double compute_ms = 0.0;
        double gather_ms = 0.0;
        double communication_ms = 0.0;
    };

    bool apply_low_pass_filter(
        const image_io::Image &root_input,
        int kernel_size,
        double alpha,
        image_io::Image &root_output,
        std::string &error,
        MpiTimings *timings = nullptr);

}
