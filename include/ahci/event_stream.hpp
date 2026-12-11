#pragma once

#include "ahci/types.hpp"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>

namespace ahci {

// Write-only observer for the visualization data layer. It does not own the
// stream and never participates in AQM state transitions or random decisions.
class JsonEventStream {
public:
    explicit JsonEventStream(std::ostream& output);

    void simulationStart(const SimulationConfig& config,
                         const Scenario& scenario,
                         const std::string& algorithm,
                         std::size_t offered_packet_count);
    void intervalUpdate(const std::string& scenario,
                        const RawIntervalMetrics& raw,
                        const AlgorithmIntervalTelemetry& telemetry,
                        std::uint64_t queue_capacity_bytes);
    void packetDecision(const PacketTrace& trace);
    void simulationEnd(const SummaryMetrics& summary, Seconds simulation_time);

private:
    std::ostream& output_;
};

} // namespace ahci
