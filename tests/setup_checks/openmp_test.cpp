#include <iostream>
#include <omp.h>

int main() {

    #pragma omp parallel
    {
        int thread_id = omp_get_thread_num();
        int total_threads = omp_get_num_threads();

        #pragma omp critical
        {
            std::cout << "Hello from thread "
                      << thread_id
                      << " out of "
                      << total_threads
                      << " threads!"
                      << std::endl;
        }
    }

    return 0;
}

