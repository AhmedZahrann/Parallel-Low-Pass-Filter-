#include <iostream>
#include <mpi.h>

int main(int argc, char* argv[]) {

    MPI_Init(&argc, &argv);

    int rank;
    int total_processes;

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &total_processes);

    std::cout << "Hello from MPI process "
              << rank
              << " out of "
              << total_processes
              << " processes!"
              << std::endl;

    MPI_Finalize();

    return 0;
}
