#include "ahci/simulator.hpp"

#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using ahci::SimulationConfig;

std::vector<std::string> split(const std::string& value) {
    std::vector<std::string> result;
    std::stringstream stream(value);
    std::string item;
    while (std::getline(stream, item, ',')) {
        if (!item.empty()) {
            result.push_back(item);
        }
    }
    return result;
}

double number(const std::string& value, const std::string& option) {
    std::size_t used = 0;
    const double parsed = std::stod(value, &used);
    if (used != value.size()) {
        throw std::invalid_argument("invalid value for " + option + ": " + value);
    }
    return parsed;
}

std::uint64_t integer(const std::string& value, const std::string& option) {
    std::size_t used = 0;
    const auto parsed = std::stoull(value, &used);
    if (used != value.size()) {
        throw std::invalid_argument("invalid value for " + option + ": " + value);
    }
    return parsed;
}

void printHelp() {
    std::cout <<
R"(AHCI-R C++20 validation simulator

Usage: ahci_sim [options]

Core options:
  --seed N                    Deterministic seed (default 20260924)
  --duration S                Scenario duration in seconds
  --queue-bytes N             Finite queue capacity
  --bandwidth-mbps X          Link bandwidth
  --propagation-ms X          One-way propagation delay
  --intensity X               Base offered load as fraction of bandwidth
  --packet-size N             Fixed packet size in bytes
  --scenario LIST             steady,burst,sustained,changing,all
  --algorithm LIST            AHCI-R,RED,CoDel,PIE,all
  --output DIR                CSV output directory
  --burst-multiplier X        Burst offered-load multiplier
  --burst-start S             Burst start time
  --burst-duration S          Burst duration
  --ecn                       Mark ECN-capable packets instead of AQM drop
  --packet-trace              Emit per-decision packet CSV files
  --stream-json               Emit JSON Lines events to standard output
  --stream-json-file PATH     Emit JSON Lines events to PATH

AHCI-R options:
  --control-ms X              Control interval
  --target-ms X               Target local sojourn delay
  --severe-ms X               Severe local sojourn delay
  --ahci-kp X                 Delay-change controller gain
  --ahci-ki X                 Delay-error controller gain
  --ahci-kf X                 Feed-forward controller gain
  --ahci-pmax X               Maximum ordinary probability
  --ahci-eta X                Maximum predictive contribution to AHCI

Example:
  ahci_sim --scenario all --algorithm all --seed 42 --duration 20 \
           --bandwidth-mbps 100 --queue-bytes 256000 --output output
)";
}

void validate(const SimulationConfig& c) {
    if (!(c.duration > 0.0) || c.queue_capacity_bytes == 0 ||
        !(c.link_bandwidth_mbps > 0.0) || !(c.one_way_propagation_delay >= 0.0) ||
        !(c.traffic_intensity >= 0.0) || c.packet_size_bytes == 0 ||
        !(c.ahci.control_interval > 0.0) || !(c.ahci.target_delay > 0.0) ||
        !(c.ahci.severe_delay > c.ahci.target_delay) ||
        !(c.ahci.feedforward_cap >= 0.0 && c.ahci.feedforward_cap <= 1.0) ||
        !(c.ahci.probability_max >= 0.0 && c.ahci.probability_max <= 1.0)) {
        throw std::invalid_argument("configuration contains invalid or inconsistent values");
    }
}

} // namespace

int main(int argc, char** argv) {
    try {
        SimulationConfig config;
        std::vector<std::string> scenarios{"steady", "burst", "sustained", "changing"};
        std::vector<std::string> algorithms{"AHCI-R", "RED", "CoDel", "PIE"};

        for (int i = 1; i < argc; ++i) {
            const std::string option = argv[i];
            auto requireValue = [&]() -> std::string {
                if (i + 1 >= argc) {
                    throw std::invalid_argument("missing value after " + option);
                }
                return argv[++i];
            };

            if (option == "--help" || option == "-h") {
                printHelp();
                return EXIT_SUCCESS;
            } else if (option == "--seed") {
                config.seed = integer(requireValue(), option);
            } else if (option == "--duration") {
                config.duration = number(requireValue(), option);
            } else if (option == "--queue-bytes") {
                config.queue_capacity_bytes = integer(requireValue(), option);
            } else if (option == "--bandwidth-mbps") {
                config.link_bandwidth_mbps = number(requireValue(), option);
            } else if (option == "--propagation-ms") {
                config.one_way_propagation_delay = number(requireValue(), option) / 1000.0;
            } else if (option == "--intensity") {
                config.traffic_intensity = number(requireValue(), option);
            } else if (option == "--packet-size") {
                config.packet_size_bytes = static_cast<std::uint32_t>(integer(requireValue(), option));
            } else if (option == "--scenario") {
                const std::string value = requireValue();
                scenarios = value == "all" ?
                    std::vector<std::string>{"steady", "burst", "sustained", "changing"} :
                    split(value);
            } else if (option == "--algorithm") {
                const std::string value = requireValue();
                algorithms = value == "all" ?
                    std::vector<std::string>{"AHCI-R", "RED", "CoDel", "PIE"} :
                    split(value);
            } else if (option == "--output") {
                config.output_directory = requireValue();
            } else if (option == "--burst-multiplier") {
                config.burst_multiplier = number(requireValue(), option);
            } else if (option == "--burst-start") {
                config.burst_start = number(requireValue(), option);
            } else if (option == "--burst-duration") {
                config.burst_duration = number(requireValue(), option);
            } else if (option == "--ecn") {
                config.ecn_enabled = true;
            } else if (option == "--packet-trace") {
                config.packet_trace_enabled = true;
            } else if (option == "--stream-json") {
                config.json_stream_enabled = true;
                config.json_stream_path = "-";
            } else if (option == "--stream-json-file") {
                config.json_stream_enabled = true;
                config.json_stream_path = requireValue();
            } else if (option == "--control-ms") {
                config.ahci.control_interval = number(requireValue(), option) / 1000.0;
                config.ahci.rate_time_constant = config.ahci.control_interval;
            } else if (option == "--target-ms") {
                config.ahci.target_delay = number(requireValue(), option) / 1000.0;
                config.ahci.delay_time_constant = config.ahci.target_delay / 2.0;
            } else if (option == "--severe-ms") {
                config.ahci.severe_delay = number(requireValue(), option) / 1000.0;
            } else if (option == "--ahci-kp") {
                config.ahci.gain_proportional = number(requireValue(), option);
            } else if (option == "--ahci-ki") {
                config.ahci.gain_integral = number(requireValue(), option);
            } else if (option == "--ahci-kf") {
                config.ahci.gain_feedforward = number(requireValue(), option);
            } else if (option == "--ahci-pmax") {
                config.ahci.probability_max = number(requireValue(), option);
            } else if (option == "--ahci-eta") {
                config.ahci.feedforward_cap = number(requireValue(), option);
            } else {
                throw std::invalid_argument("unknown option: " + option);
            }
        }

        validate(config);
        ahci::Simulator simulator(config);
        const auto summaries = simulator.run(scenarios, algorithms);

        if (!(config.json_stream_enabled && config.json_stream_path == "-")) {
            std::cout << std::fixed << std::setprecision(4);
            std::cout << "scenario,algorithm,throughput_Mbps,loss_rate,avg_RTT_ms,p95_RTT_ms,"
                         "avg_queue,max_queue,utilization,drops\n";
            for (const auto& s : summaries) {
                std::cout << s.scenario << ',' << s.algorithm << ',' << s.throughput_mbps << ','
                          << s.packet_loss_rate << ',' << s.average_rtt_ms << ',' << s.p95_rtt_ms << ','
                          << s.average_queue_occupancy << ',' << s.maximum_queue_occupancy << ','
                          << s.link_utilization << ',' << s.aqm_drops + s.overflow_drops << '\n';
            }
            std::cout << "CSV traces written to " << config.output_directory << '\n';
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
