#pragma once

#include "ahci/algorithms.hpp"
#include "ahci/core.hpp"
#include "ahci/event_stream.hpp"
#include "ahci/metrics.hpp"
#include "ahci/traffic.hpp"

#include <memory>
#include <vector>

namespace ahci {

class Router {
public:
    Router(const SimulationConfig& config,
           const Scenario& scenario,
           std::unique_ptr<IAqmAlgorithm> algorithm,
           JsonEventStream* event_stream = nullptr);

    SummaryMetrics run(const std::vector<Packet>& offered_packets);

private:
    [[nodiscard]] QueueSnapshot snapshot() const;
    [[nodiscard]] bool backlogged() const noexcept;
    void observeState(Seconds now);
    void startServiceIfPossible(Seconds now);
    void completeService(Seconds now);
    void processArrival(Packet packet, Seconds now);
    void processControlTick(Seconds now);
    void recordDecision(const Packet& packet,
                        const AQMDecision& decision,
                        Seconds now,
                        std::uint64_t queue_bytes_before,
                        const std::string& decision_point);

    SimulationConfig config_;
    Scenario scenario_;
    std::unique_ptr<IAqmAlgorithm> algorithm_;
    FiniteQueue queue_;
    MetricCollector collector_;
    MetricsRecorder recorder_;
    JsonEventStream* event_stream_{};
    std::optional<Packet> packet_in_service_;
    Seconds service_completion_time_{std::numeric_limits<double>::infinity()};
    Seconds next_control_tick_{};
};

class Simulator {
public:
    explicit Simulator(SimulationConfig config);

    std::vector<SummaryMetrics> run(const std::vector<std::string>& scenario_names,
                                    const std::vector<std::string>& algorithm_names);

private:
    SimulationConfig config_;
};

} // namespace ahci
