#include "ahci/algorithms.hpp"
#include "ahci/core.hpp"
#include "ahci/simulator.hpp"
#include "ahci/traffic.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testEwma() {
    ahci::EWMA ewma(0.5);
    require(std::abs(ewma.update(0.2) - 0.2) < 1e-12, "EWMA initialization failed");
    require(std::abs(ewma.update(1.0) - 0.6) < 1e-12, "EWMA update failed");
}

void testNormalizer() {
    require(ahci::MetricNormalizer::delayRisk(0.010, 0.015, 0.030) == 0.0,
            "delay below target must have zero risk");
    require(ahci::MetricNormalizer::delayRisk(0.030, 0.015, 0.030) == 1.0,
            "severe delay must saturate risk");
    require(ahci::MetricNormalizer::headroomUrgency(0.020, 0.005, 0.015) == 0.0,
            "safe headroom must not create urgency");
    require(ahci::MetricNormalizer::headroomUrgency(0.004, 0.005, 0.015) == 1.0,
            "imminent fill must saturate urgency");
}

void testFiniteQueue() {
    ahci::FiniteQueue queue(2000);
    ahci::Packet p{1, 1200, 0.0, 0.0, true, false};
    require(queue.enqueue(p), "first packet should fit");
    require(!queue.enqueue(p), "second packet should overflow byte capacity");
    require(queue.popFront().id == 1 && queue.empty(), "queue pop failed");
}

void testDeterministicTraffic() {
    ahci::SimulationConfig config;
    config.duration = 0.2;
    config.traffic_intensity = 0.5;
    const auto scenario = ahci::TrafficGenerator::makeScenario(config, "steady");
    ahci::TrafficGenerator a(42);
    ahci::TrafficGenerator b(42);
    const auto pa = a.generate(scenario, 1200);
    const auto pb = b.generate(scenario, 1200);
    require(pa.size() == pb.size(), "same seed produced different packet counts");
    for (std::size_t i = 0; i < pa.size(); ++i) {
        require(pa[i].id == pb[i].id && pa[i].created_at == pb[i].created_at,
                "same seed produced different traffic");
    }
}

void testAhciBounds() {
    ahci::SimulationConfig config;
    ahci::AHCIEngine engine(config.ahci, config.queue_capacity_bytes,
                            config.linkBytesPerSecond());
    ahci::RawIntervalMetrics raw;
    raw.interval_start = 0.0;
    raw.interval_end = config.ahci.control_interval;
    raw.arrived_bytes = 120000;
    raw.served_bytes = 30000;
    raw.arrived_packets = 100;
    raw.departed_packets = 25;
    raw.queue_peak_bytes = config.queue_capacity_bytes - 1000;
    raw.queue_end_bytes = raw.queue_peak_bytes;
    raw.backlogged_time = config.ahci.control_interval;
    raw.valid_counter_time = config.ahci.control_interval;
    raw.queue_packets_end = 100;
    engine.onSojournSample(0.025, raw.interval_end);
    const ahci::QueueSnapshot queue{raw.queue_end_bytes, config.queue_capacity_bytes,
                                    raw.queue_packets_end, config.linkBytesPerSecond()};
    const auto trace = engine.update(raw, queue, raw.interval_end);
    require(trace.ahci_score >= 0.0 && trace.ahci_score <= 1.0, "AHCI out of bounds");
    require(trace.effective_probability >= 0.0 &&
            trace.effective_probability <= config.ahci.probability_max,
            "AHCI probability out of bounds");
}

void testConfidenceAndTelemetryState() {
    ahci::AdaptiveWeightController controller(0.25, 0.25, 32.0, 32.0);
    const double confidence = controller.update(
        ahci::ReliabilityInput{64, 64, 0.005, 0.005, 0.005, false});
    require(confidence > 0.0 && confidence <= 1.0, "valid rate confidence is not bounded");
    const double failed = controller.update(
        ahci::ReliabilityInput{64, 64, 0.005, 0.005, 0.005, true});
    require(failed == 0.0, "hard measurement failure must remove feed-forward authority");

    ahci::CongestionStateMachine machine;
    const auto state = machine.update(0.031, 0.015, 0.030, 0.0,
                                      1.0, 0.005, 0.015,
                                      0.2, 0.98, 0.90, false);
    require(state == ahci::CongestionState::Severe,
            "severe physical delay must be visible in telemetry state");
}

void testShortSimulation() {
    ahci::SimulationConfig config;
    config.duration = 0.10;
    config.traffic_intensity = 0.7;
    config.output_directory = "build/test-output";
    std::filesystem::remove_all(config.output_directory);
    ahci::Simulator simulator(config);
    const auto results = simulator.run({"steady"}, {"AHCI-R", "RED", "CoDel", "PIE"});
    require(results.size() == 4, "not all algorithms ran");
    const auto offered = results.front().offered_packets;
    for (const auto& result : results) {
        require(result.offered_packets == offered, "algorithms did not receive identical traffic");
        require(result.link_utilization >= 0.0 && result.link_utilization <= 1.000001,
                "invalid utilization");
    }
    require(std::filesystem::exists(std::filesystem::path(config.output_directory) / "summary.csv"),
            "summary CSV missing");
}

} // namespace

int main() {
    try {
        testEwma();
        testNormalizer();
        testFiniteQueue();
        testDeterministicTraffic();
        testAhciBounds();
        testConfidenceAndTelemetryState();
        testShortSimulation();
        std::cout << "all tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "test failure: " << error.what() << '\n';
        return 1;
    }
}
