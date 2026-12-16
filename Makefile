include platform.mk
CXX ?= g++
MPICXX ?= mpicxx
MPIEXEC ?= mpiexec
CXXFLAGS ?= -O2 -std=c++17
CPPFLAGS += -Isrc -Isrc/common -Ithird_party
OMP ?= -fopenmp
BASE = build/image.o build/stb.o build/seq.o
HEADERS = $(wildcard src/*/*.hpp third_party/*.h)
.PHONY: all test benchmark
all: build/filter_app
build:
	mkdir -p build
build/image.o: src/common/image.cpp $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/stb.o: src/common/stb_implementation.cpp $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/seq.o: src/sequential/low_pass_filter.cpp $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/omp.o: src/openmp/low_pass_filter.cpp $(HEADERS) | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(OMP) -c $< -o $@
build/mpi.o: src/mpi/low_pass_filter.cpp $(HEADERS) | build
	$(MPICXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/filter_app: src/filter_app.cpp $(BASE) build/omp.o build/mpi.o
	$(MPICXX) $(CPPFLAGS) $(CXXFLAGS) $(OMP) $^ -o $@
build/sequential_test: tests/sequential_filter_test.cpp $(BASE)
	$(CXX) $(CPPFLAGS) -Isrc/sequential $(CXXFLAGS) $^ -o $@
build/openmp_test: tests/openmp_filter_test.cpp $(BASE) build/omp.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(OMP) $^ -o $@
build/mpi_test: tests/mpi_filter_test.cpp $(BASE) build/mpi.o
	$(MPICXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
build/shared_%: benchmarks/shared_benchmark.cpp $(BASE) build/omp.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(OMP) -DBLUR_ALPHA=$* $^ -o $@
build/mpi_%: benchmarks/mpi_benchmark.cpp $(BASE) build/mpi.o
	$(MPICXX) $(CPPFLAGS) $(CXXFLAGS) -DBLUR_ALPHA=$* $^ -o $@
build/performance_report: benchmarks/performance_report.cpp | build
	$(CXX) $(CXXFLAGS) $< -o $@
build/io_test: tests/image_io_test.cpp $(BASE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
test: build/io_test build/sequential_test build/openmp_test build/mpi_test
	mkdir -p build/check/results/images
	ln -sfn ../../data build/check/data
	cd build/check && ../io_test && ../sequential_test
	cd build/check && ! ../openmp_test nonexistent.png
	cd build/check && OMP_NUM_THREADS=2 ../openmp_test
	set -e; cd build/check; for img in data/input/*.png; do for n in 1 2 4 8; do \
	  echo "Checking $$img with $$n workers"; \
	  OMP_DYNAMIC=FALSE OMP_NUM_THREADS=$$n ../openmp_test "$$img"; \
	  $(MPIEXEC) -n $$n ../mpi_test "$$img"; \
	done; done
benchmark:
	bash benchmarks/scripts/run_performance_analysis.sh
