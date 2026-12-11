#pragma once

#include "ahci/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace ahci {

class TrafficGenerator {
public:
    explicit TrafficGenerator(std::uint64_t seed);

    [[nodiscard]] std::vector<Packet> generate(const Scenario& scenario,
                                               std::uint32_t packet_size_bytes,
                                               bool ecn_capable = true) const;

    [[nodiscard]] static Scenario makeScenario(const SimulationConfig& config,
                                               const std::string& scenario_name);

private:
    std::uint64_t seed_;
};

} // namespace ahci
