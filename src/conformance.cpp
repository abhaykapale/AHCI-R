#include "ahci/algorithms.hpp"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

struct Comparison {
    const char* metric;
    double expected;
    double actual;
    double tolerance;
};

bool writeComparisons(std::ostream& output,
                      const Comparison* comparisons,
                      std::size_t count) {
    bool all_passed = true;
    output << std::setprecision(15)
           << "metric,hand_calculated,cpp_value,absolute_error,tolerance,pass\n";
    for (std::size_t i = 0; i < count; ++i) {
        const double error = std::abs(comparisons[i].expected - comparisons[i].actual);
        const bool passed = error <= comparisons[i].tolerance;
        all_passed = all_passed && passed;
        output << comparisons[i].metric << ',' << comparisons[i].expected << ','
               << comparisons[i].actual << ',' << error << ','
               << comparisons[i].tolerance << ',' << (passed ? "PASS" : "FAIL") << '\n';
    }
    return all_passed;
}

} // namespace

int main(int argc, char** argv) {
    try {
        ahci::AHCIConfig config;
        constexpr std::uint64_t buffer_bytes = 100'000;
        constexpr double capacity_bytes_per_second = 10'000'000.0;
        ahci::AHCIEngine engine(config, buffer_bytes, capacity_bytes_per_second);

        ahci::RawIntervalMetrics raw;
        raw.interval_start = 0.0;
        raw.interval_end = 0.005;
        raw.arrived_bytes = 100'000;
        raw.served_bytes = 50'000;
        raw.arrived_packets = 64;
        raw.departed_packets = 64;
        raw.queue_peak_bytes = 80'000;
        raw.queue_end_bytes = 80'000;
        raw.backlogged_time = 0.005;
        raw.valid_counter_time = 0.005;
        raw.mean_queue_bytes = 60'000.0;
        raw.queue_packets_end = 64;

        engine.onSojournSample(0.0225, raw.interval_end);
        const ahci::QueueSnapshot queue{80'000, buffer_bytes, 64,
                                        capacity_bytes_per_second};
        const ahci::AHCITrace trace = engine.update(raw, queue, raw.interval_end);

        const double confidence = 1.0 - std::exp(-2.0);
        const double expected_score = 1.0 - (1.0 - 0.5) *
                                            (1.0 - 0.5 * confidence);
        // The unconstrained increment is about 0.08047, so the approved
        // upward slew limit clips the deployed probability to 0.05.
        const Comparison comparisons[] = {
            {"raw_arrival_rate_Bps", 20'000'000.0, trace.raw_arrival_rate, 1e-6},
            {"raw_service_rate_Bps", 10'000'000.0, trace.raw_service_rate, 1e-6},
            {"filtered_arrival_rate_Bps", 20'000'000.0, trace.filtered_arrival_rate, 1e-6},
            {"filtered_service_rate_Bps", 10'000'000.0, trace.filtered_service_rate, 1e-6},
            {"filtered_sojourn_s", 0.0225, trace.filtered_sojourn, 1e-12},
            {"delay_error", 0.5, trace.delay_error, 1e-12},
            {"delay_risk", 0.5, trace.delay_risk, 1e-12},
            {"rate_deficit_Bps", 10'000'000.0, trace.rate_deficit, 1e-6},
            {"rate_risk", 1.0, trace.rate_risk, 1e-12},
            {"confidence_target", confidence, trace.rate_confidence_target, 1e-12},
            {"confidence", confidence, trace.rate_confidence, 1e-12},
            {"remaining_buffer_bytes", 20'000.0, trace.remaining_buffer_bytes, 1e-9},
            {"time_to_fill_s", 0.002, trace.time_to_fill, 1e-12},
            {"headroom_urgency", 1.0, trace.headroom_urgency, 1e-12},
            {"feedforward_evidence", confidence, trace.feedforward_evidence, 1e-12},
            {"ahci_score", expected_score, trace.ahci_score, 1e-12},
            {"controller_probability", 0.05, trace.controller_probability, 1e-12},
            {"effective_probability", 0.05, trace.effective_probability, 1e-12},
            {"state_code_SEVERE", 3.0,
             static_cast<double>(trace.state == ahci::CongestionState::Severe ? 3 : -1), 0.0}
        };

        std::unique_ptr<std::ofstream> file;
        std::ostream* destination = &std::cout;
        if (argc == 2) {
            file = std::make_unique<std::ofstream>(argv[1]);
            if (!*file) {
                throw std::runtime_error("unable to open conformance CSV output");
            }
            destination = file.get();
        } else if (argc > 2) {
            throw std::invalid_argument("usage: ahci_conformance [output.csv]");
        }

        const bool passed = writeComparisons(*destination, comparisons,
                                             sizeof(comparisons) / sizeof(comparisons[0]));
        if (!passed) {
            std::cerr << "AHCI conformance check failed\n";
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
