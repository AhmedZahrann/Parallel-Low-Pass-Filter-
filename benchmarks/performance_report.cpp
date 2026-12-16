#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{

    constexpr std::size_t RUN_COUNT = 7;
    const std::string SHARED_CSV = "results/benchmarks/shared_benchmark.csv";
    const std::string MPI_CSV = "results/benchmarks/mpi_benchmark.csv";
    const std::string DEFAULT_OUTPUT = "results/benchmarks/performance_analysis.csv";

    struct CsvTable
    {
        std::unordered_map<std::string, std::size_t> columns;
        std::vector<std::vector<std::string>> rows;
    };

    struct ReportRow
    {
        std::string dataset;
        std::string width;
        std::string height;
        std::string implementation;
        int workers = 1;
        std::string kernel;
        std::string alpha;
        std::array<std::string, RUN_COUNT> runs{};
        double median_ms = 0.0;
        double sequential_baseline_ms = 0.0;
        double speedup = 0.0;
        double efficiency_percent = 0.0;
        std::string broadcast_ms;
        std::string scatter_ms;
        std::string halo_ms;
        std::string compute_ms;
        std::string gather_ms;
        std::string communication_ms;
        std::string communication_percent;
        std::string correctness;
    };

    std::string trim(std::string value)
    {
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos)
        {
            return {};
        }
        const auto last = value.find_last_not_of(" \t\r\n");
        return value.substr(first, last - first + 1);
    }

    // The benchmark CSVs contain simple unquoted fields, so comma splitting is sufficient.
    std::vector<std::string> split_csv_line(const std::string &line)
    {
        std::vector<std::string> fields;
        std::stringstream stream(line);
        std::string field;
        while (std::getline(stream, field, ','))
        {
            fields.push_back(trim(field));
        }
        if (!line.empty() && line.back() == ',')
        {
            fields.emplace_back();
        }
        return fields;
    }

    bool read_csv(const std::string &path, CsvTable &table, std::string &error)
    {
        std::ifstream input(path);
        if (!input.is_open())
        {
            error = "Cannot open input CSV: " + path;
            return false;
        }

        std::string line;
        if (!std::getline(input, line))
        {
            error = "CSV is empty: " + path;
            return false;
        }

        const auto headers = split_csv_line(line);
        for (std::size_t i = 0; i < headers.size(); ++i)
        {
            table.columns[headers[i]] = i;
        }

        std::size_t line_number = 1;
        while (std::getline(input, line))
        {
            ++line_number;
            if (trim(line).empty())
            {
                continue;
            }
            auto fields = split_csv_line(line);
            if (fields.size() < headers.size())
            {
                error = "Malformed CSV row in " + path + " at line " +
                        std::to_string(line_number) + ".";
                return false;
            }
            table.rows.push_back(std::move(fields));
        }

        if (table.rows.empty())
        {
            error = "CSV contains a header but no data rows: " + path;
            return false;
        }
        return true;
    }

    bool require_columns(
        const CsvTable &table,
        const std::vector<std::string> &required,
        const std::string &path,
        std::string &error)
    {
        for (const auto &name : required)
        {
            if (table.columns.find(name) == table.columns.end())
            {
                error = "Required column '" + name + "' is missing from " + path;
                return false;
            }
        }
        return true;
    }

    const std::string &field(
        const CsvTable &table,
        const std::vector<std::string> &row,
        const std::string &column)
    {
        return row.at(table.columns.at(column));
    }

    bool parse_double(const std::string &value, double &number)
    {
        try
        {
            std::size_t used = 0;
            number = std::stod(value, &used);
            return used == value.size() && std::isfinite(number);
        }
        catch (...)
        {
            return false;
        }
    }

    bool parse_positive_int(const std::string &value, int &number)
    {
        try
        {
            std::size_t used = 0;
            const long parsed = std::stol(value, &used);
            if (used != value.size() || parsed <= 0 || parsed > 1000000)
            {
                return false;
            }
            number = static_cast<int>(parsed);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool get_number(
        const CsvTable &table,
        const std::vector<std::string> &row,
        const std::string &column,
        double &value,
        std::string &error,
        const std::string &path)
    {
        if (!parse_double(field(table, row, column), value))
        {
            error = "Invalid numeric value in column '" + column + "' in " + path;
            return false;
        }
        return true;
    }

    bool build_shared_rows(
        const CsvTable &shared,
        std::vector<ReportRow> &report_rows,
        std::map<std::string, double> &baselines,
        std::string &error)
    {
        std::vector<std::string> required = {
            "dataset", "width", "height", "implementation", "workers",
            "kernel", "alpha", "median_ms"};
        for (std::size_t i = 1; i <= RUN_COUNT; ++i)
        {
            required.push_back("run" + std::to_string(i) + "_ms");
        }
        if (!require_columns(shared, required, SHARED_CSV, error))
        {
            return false;
        }

        // First pass: identify the measured Sequential median for each image.
        for (const auto &row : shared.rows)
        {
            if (field(shared, row, "implementation") != "Sequential")
            {
                continue;
            }

            double baseline = 0.0;
            if (!get_number(shared, row, "median_ms", baseline, error, SHARED_CSV) || baseline <= 0.0)
            {
                if (error.empty())
                    error = "Sequential median must be positive in " + SHARED_CSV;
                return false;
            }
            const std::string dataset = field(shared, row, "dataset");
            if (baselines.find(dataset) != baselines.end())
            {
                error = "More than one Sequential baseline row found for " + dataset;
                return false;
            }
            baselines[dataset] = baseline;
        }

        if (baselines.empty())
        {
            error = "No Sequential baseline rows were found in " + SHARED_CSV;
            return false;
        }

        // Second pass: create Sequential and OpenMP report rows.
        for (const auto &row : shared.rows)
        {
            ReportRow out;
            out.dataset = field(shared, row, "dataset");
            out.width = field(shared, row, "width");
            out.height = field(shared, row, "height");
            out.implementation = field(shared, row, "implementation");
            out.kernel = field(shared, row, "kernel");
            out.alpha = field(shared, row, "alpha");

            if (!parse_positive_int(field(shared, row, "workers"), out.workers))
            {
                error = "Invalid worker count in " + SHARED_CSV;
                return false;
            }
            const auto baseline_it = baselines.find(out.dataset);
            if (baseline_it == baselines.end())
            {
                error = "No Sequential baseline found for dataset " + out.dataset;
                return false;
            }
            out.sequential_baseline_ms = baseline_it->second;
            if (!get_number(shared, row, "median_ms", out.median_ms, error, SHARED_CSV) || out.median_ms <= 0.0)
            {
                if (error.empty())
                    error = "Median execution time must be positive in " + SHARED_CSV;
                return false;
            }
            for (std::size_t i = 0; i < RUN_COUNT; ++i)
            {
                out.runs[i] = field(shared, row, "run" + std::to_string(i + 1) + "_ms");
                double run_value = 0.0;
                if (!parse_double(out.runs[i], run_value) || run_value <= 0.0)
                {
                    error = "Invalid run time in " + SHARED_CSV + " for " + out.dataset;
                    return false;
                }
            }
            out.speedup = out.sequential_baseline_ms / out.median_ms;
            out.efficiency_percent = out.speedup / static_cast<double>(out.workers) * 100.0;
            out.correctness = shared.columns.count("correctness")
                ? field(shared, row, "correctness") : "Not recorded in shared CSV";
            report_rows.push_back(std::move(out));
        }
        return true;
    }

    bool append_mpi_rows(
        const CsvTable &mpi,
        std::vector<ReportRow> &report_rows,
        const std::map<std::string, double> &baselines,
        std::string &error)
    {
        std::vector<std::string> required = {
            "dataset", "width", "height", "processes", "kernel", "alpha",
            "sequence_median_ms", "mpi_median_ms", "broadcast_median_ms",
            "scatter_median_ms", "halo_median_ms", "compute_median_ms",
            "gather_median_ms", "communication_median_ms", "communication_percent",
            "correctness"};
        for (std::size_t i = 1; i <= RUN_COUNT; ++i)
        {
            required.push_back("total_run" + std::to_string(i) + "_ms");
        }
        if (!require_columns(mpi, required, MPI_CSV, error))
        {
            return false;
        }

        for (const auto &row : mpi.rows)
        {
            ReportRow out;
            out.dataset = field(mpi, row, "dataset");
            out.width = field(mpi, row, "width");
            out.height = field(mpi, row, "height");
            out.implementation = "MPI";
            out.kernel = field(mpi, row, "kernel");
            out.alpha = field(mpi, row, "alpha");

            if (!parse_positive_int(field(mpi, row, "processes"), out.workers))
            {
                error = "Invalid MPI process count in " + MPI_CSV;
                return false;
            }

            const auto baseline_it = baselines.find(out.dataset);
            if (baseline_it == baselines.end())
            {
                error = "No matching Sequential baseline for MPI dataset " + out.dataset;
                return false;
            }
            out.sequential_baseline_ms = baseline_it->second;

            double mpi_csv_baseline = 0.0;
            if (!get_number(mpi, row, "sequence_median_ms", mpi_csv_baseline, error, MPI_CSV))
            {
                return false;
            }
            const double allowed_difference = std::max(0.001, out.sequential_baseline_ms * 0.00001);
            if (std::abs(mpi_csv_baseline - out.sequential_baseline_ms) > allowed_difference)
            {
                error = "Baseline mismatch for " + out.dataset + ". The MPI CSV uses " +
                        std::to_string(mpi_csv_baseline) + " ms, while the shared CSV uses " +
                        std::to_string(out.sequential_baseline_ms) +
                        " ms. Rerun the MPI benchmark before generating a combined report.";
                return false;
            }

            if (!get_number(mpi, row, "mpi_median_ms", out.median_ms, error, MPI_CSV) || out.median_ms <= 0.0)
            {
                if (error.empty())
                    error = "MPI median must be positive in " + MPI_CSV;
                return false;
            }
            for (std::size_t i = 0; i < RUN_COUNT; ++i)
            {
                out.runs[i] = field(mpi, row, "total_run" + std::to_string(i + 1) + "_ms");
                double run_value = 0.0;
                if (!parse_double(out.runs[i], run_value) || run_value <= 0.0)
                {
                    error = "Invalid MPI run time in " + MPI_CSV + " for " + out.dataset;
                    return false;
                }
            }

            out.speedup = out.sequential_baseline_ms / out.median_ms;
            out.efficiency_percent = out.speedup / static_cast<double>(out.workers) * 100.0;
            out.broadcast_ms = field(mpi, row, "broadcast_median_ms");
            out.scatter_ms = field(mpi, row, "scatter_median_ms");
            out.halo_ms = field(mpi, row, "halo_median_ms");
            out.compute_ms = field(mpi, row, "compute_median_ms");
            out.gather_ms = field(mpi, row, "gather_median_ms");
            out.communication_ms = field(mpi, row, "communication_median_ms");
            out.communication_percent = field(mpi, row, "communication_percent");
            out.correctness = field(mpi, row, "correctness");
            report_rows.push_back(std::move(out));
        }
        return true;
    }

    std::string csv_escape(const std::string &value)
    {
        if (value.find_first_of(",\"\r\n") == std::string::npos)
        {
            return value;
        }
        std::string escaped = "\"";
        for (char ch : value)
        {
            if (ch == '"')
                escaped += '"';
            escaped += ch;
        }
        escaped += '"';
        return escaped;
    }

    void write_row(std::ofstream &output, const ReportRow &r)
    {
        output << csv_escape(r.dataset) << ','
               << r.width << ',' << r.height << ','
               << csv_escape(r.implementation) << ','
               << r.workers << ',' << r.kernel << ',' << r.alpha;

        for (const auto &run : r.runs)
        {
            output << ',' << run;
        }

        output << ',' << r.median_ms
               << ',' << r.sequential_baseline_ms
               << ',' << r.speedup
               << ',' << r.efficiency_percent
               << ',' << r.broadcast_ms
               << ',' << r.scatter_ms
               << ',' << r.halo_ms
               << ',' << r.compute_ms
               << ',' << r.gather_ms
               << ',' << r.communication_ms
               << ',' << r.communication_percent
               << ',' << csv_escape(r.correctness)
               << '\n';
    }

} // namespace

int main()
{
    std::cout << "\n==============================================\n"
              << "       HPC PERFORMANCE REPORT GENERATOR\n"
              << "==============================================\n"
              << "This combines the existing Sequential/OpenMP and MPI benchmark CSV files.\n\n";

    std::string output_path;
    std::cout << "Output CSV path [" << DEFAULT_OUTPUT << "]: " << std::flush;
    if (!std::getline(std::cin, output_path))
    {
        std::cerr << "Unable to read output path.\n";
        return 1;
    }
    output_path = trim(output_path);
    if (output_path.empty())
    {
        output_path = DEFAULT_OUTPUT;
    }

    std::string error;
    CsvTable shared;
    CsvTable mpi;
    if (!read_csv(SHARED_CSV, shared, error))
    {
        std::cerr << "\nERROR: " << error << '\n';
        return 1;
    }
    if (!read_csv(MPI_CSV, mpi, error))
    {
        std::cerr << "\nERROR: " << error << '\n';
        return 1;
    }

    std::vector<ReportRow> report_rows;
    std::map<std::string, double> baselines;
    if (!build_shared_rows(shared, report_rows, baselines, error) ||
        !append_mpi_rows(mpi, report_rows, baselines, error))
    {
        std::cerr << "\nERROR: " << error << '\n';
        return 1;
    }

    // Organize the output by dataset, then Sequential, OpenMP and MPI.
    const std::vector<std::string> dataset_order = [&]()
    {
        std::vector<std::string> names;
        for (const auto &entry : baselines)
            names.push_back(entry.first);
        std::sort(names.begin(), names.end(), [](const std::string &a, const std::string &b)
                  {
            auto parse_area = [](const std::string &s)
            {
                const auto x = s.find('x');
                if (x == std::string::npos) return 0LL;
                try { return std::stoll(s.substr(0, x)) * std::stoll(s.substr(x + 1)); }
                catch (...) { return 0LL; }
            };
            return parse_area(a) < parse_area(b); });
        return names;
    }();

    std::vector<ReportRow> ordered;
    for (const auto &dataset : dataset_order)
    {
        for (const auto &implementation : {std::string("Sequential"), std::string("OpenMP"), std::string("MPI")})
        {
            std::vector<ReportRow> matches;
            for (const auto &r : report_rows)
            {
                if (r.dataset == dataset && r.implementation == implementation)
                    matches.push_back(r);
            }
            std::sort(matches.begin(), matches.end(), [](const ReportRow &a, const ReportRow &b)
                      { return a.workers < b.workers; });
            ordered.insert(ordered.end(), matches.begin(), matches.end());
        }
    }

    const std::filesystem::path destination(output_path);
    if (!destination.parent_path().empty())
    {
        std::error_code fs_error;
        std::filesystem::create_directories(destination.parent_path(), fs_error);
        if (fs_error)
        {
            std::cerr << "\nERROR: Cannot create output directory: " << fs_error.message() << '\n';
            return 1;
        }
    }

    std::ofstream output(output_path, std::ios::trunc);
    if (!output.is_open())
    {
        std::cerr << "\nERROR: Cannot create output file: " << output_path << '\n';
        return 1;
    }

    output << std::fixed << std::setprecision(6);
    output << "Dataset,Width,Height,Implementation,Workers,Kernel,Alpha"
           << ",Run1_ms,Run2_ms,Run3_ms,Run4_ms,Run5_ms,Run6_ms,Run7_ms"
           << ",Median_execution_ms,Sequential_baseline_ms,Speedup_x,Efficiency_percent"
           << ",Broadcast_ms,Scatter_ms,Halo_exchange_ms,Computation_ms,Gather_ms"
           << ",Communication_total_ms,Communication_percent,Correctness\n";

    for (const auto &r : ordered)
    {
        write_row(output, r);
    }
    output.close();

    if (!output)
    {
        std::cerr << "\nERROR: A problem occurred while writing: " << output_path << '\n';
        return 1;
    }

    std::cout << "\nPerformance report generated successfully.\n"
              << "Rows: " << ordered.size() << '\n'
              << "Sequential baselines checked against the MPI CSV.\n"
              << "Output: " << output_path << "\n\n"
              << "The CSV can be opened directly in Microsoft Excel, Apple Numbers, or Google Sheets.\n";

    return 0;
}
