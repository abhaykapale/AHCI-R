#include "ahci/traffic.hpp"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>

namespace ahci {

TrafficGenerator::TrafficGenerator(std::uint64_t seed) : seed_(seed) {}

std::vector<Packet> TrafficGenerator::generate(const Scenario& scenario,
                                               std::uint32_t packet_size_bytes,
                                               bool ecn_capable) const {
    if (packet_size_bytes == 0 || !(scenario.duration > 0.0)) {
        throw std::invalid_argument("invalid traffic generation parameters");
    }
    std::mt19937_64 random(seed_);
    std::vector<Packet> packets;
    std::uint64_t next_id = 1;

    for (const TrafficSegment& segment : scenario.segments) {
        if (!(segment.end > segment.start) || segment.offered_rate_bytes_per_second < 0.0) {
            throw std::invalid_argument("invalid traffic segment");
        }
        if (segment.offered_rate_bytes_per_second == 0.0) {
            continue;
        }
        const double packets_per_second = segment.offered_rate_bytes_per_second /
                                          static_cast<double>(packet_size_bytes);
        std::exponential_distribution<double> interarrival(packets_per_second);
        Seconds now = segment.start;
        while (true) {
            now += interarrival(random);
            if (now >= segment.end || now >= scenario.duration) {
                break;
            }
            packets.push_back(Packet{next_id++, packet_size_bytes, now, 0.0, ecn_capable, false});
        }
    }
    std::sort(packets.begin(), packets.end(), [](const Packet& lhs, const Packet& rhs) {
        if (lhs.created_at != rhs.created_at) {
            return lhs.created_at < rhs.created_at;
        }
        return lhs.id < rhs.id;
    });
    return packets;
}

Scenario TrafficGenerator::makeScenario(const SimulationConfig& config,
                                        const std::string& scenario_name) {
    const double base = config.traffic_intensity * config.linkBytesPerSecond();
    Scenario scenario{scenario_name, config.duration, {}};

    if (scenario_name == "steady") {
        scenario.segments.push_back({0.0, config.duration, base});
    } else if (scenario_name == "burst") {
        const Seconds burst_start = std::clamp(config.burst_start, 0.0, config.duration);
        const Seconds burst_end = std::clamp(burst_start + config.burst_duration,
                                             burst_start, config.duration);
        if (burst_start > 0.0) {
            scenario.segments.push_back({0.0, burst_start, base});
        }
        if (burst_end > burst_start) {
            scenario.segments.push_back({burst_start, burst_end,
                                         base * config.burst_multiplier});
        }
        if (burst_end < config.duration) {
            scenario.segments.push_back({burst_end, config.duration, base});
        }
    } else if (scenario_name == "sustained") {
        scenario.segments.push_back({0.0, config.duration,
                                     base * std::max(1.25, config.burst_multiplier)});
    } else if (scenario_name == "changing") {
        const Seconds quarter = config.duration / 4.0;
        scenario.segments = {
            {0.0, quarter, 0.55 * base},
            {quarter, 2.0 * quarter, 1.45 * base},
            {2.0 * quarter, 3.0 * quarter, 0.70 * base},
            {3.0 * quarter, config.duration, 1.20 * base}
        };
    } else {
        throw std::invalid_argument("unknown scenario: " + scenario_name);
    }
    return scenario;
}

} // namespace ahci
