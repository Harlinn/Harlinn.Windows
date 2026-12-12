# Harlinn.Common.Core benchmarks

Build `Harlinn.Common.Core.Benchmarks` in the Release x64 configuration for representative measurements. The project uses the repository's Google Benchmark library. Run the executable from `x64\Release`, with the Core and benchmark DLLs available on `PATH`.

List benchmarks with `Harlinn.Common.Core.Benchmarks.exe --benchmark_list_tests=true`. Select individual workloads with `--benchmark_filter=<regular-expression>`, and use `--benchmark_min_time=0.1` for a short smoke run. Google Benchmark reports elapsed time and throughput; results are not pass/fail unit tests.

The container benchmarks cover insertion and traversal for List, Vector, std::vector and boost::container::small_vector, using both 1,024 and 100,000 items. Queue benchmarks cover single-item and bulk producer/consumer workloads, and stream benchmarks cover small writes and overwrites. Timer and lock workloads exercise synchronization costs. The corresponding Boost.Test cases use bounded workloads to check correctness without performing billions of operations.
