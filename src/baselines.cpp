#include "ahci/algorithms.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace ahci {

RED::RED(const SimulationConfig& config, std::uint64_t decision_seed)
    : min_threshold_bytes_(0.20 * static_cast<double>(config.queue_capacity_bytes)),
      max_threshold_bytes_(0.80 * static_cast<double>(config.queue_capacity_bytes)),
      decision_engine_(decision_seed, config.ecn_enabled) {}

AQMDecision RED::onArrival(const Packet& packet, const QueueSnapshot& queue, Seconds) {
    const double average = average_queue_.update(static_cast<double>(queue.bytes));
    if (average <= min_threshold_bytes_) {
        last_probability_ = 0.0;
    } else if (average >= max_threshold_bytes_) {
        last_probability_ = 1.0;
    } else {
        last_probability_ = max_probability_ *
            (average - min_threshold_bytes_) / (max_threshold_bytes_ - min_threshold_bytes_);
    }
    return decision_engine_.decide(packet, last_probability_);
}

AQMDecision RED::onDequeue(const Packet&, const QueueSnapshot&, Seconds, Seconds) { return {}; }

AlgorithmIntervalTelemetry RED::onInterval(const RawIntervalMetrics&,
                                            const QueueSnapshot&,
                                            Seconds now) {
    AlgorithmIntervalTelemetry telemetry{
        name(), now, 0.0, last_probability_, CongestionState::Normal, {},
        std::nullopt, std::nullopt, std::nullopt};
    telemetry.red = REDTrace{
        average_queue_.initialized() ? average_queue_.value() : 0.0,
        min_threshold_bytes_, max_threshold_bytes_, max_probability_, last_probability_};
    return telemetry;
}

CoDel::CoDel(const SimulationConfig& config, std::uint64_t decision_seed)
    : decision_engine_(decision_seed, config.ecn_enabled) {}

AQMDecision CoDel::onArrival(const Packet&, const QueueSnapshot&, Seconds) { return {}; }

AQMDecision CoDel::onDequeue(const Packet& packet,
                             const QueueSnapshot& queue,
                             Seconds sojourn,
                             Seconds now) {
    last_sojourn_ = sojourn;
    const bool ok_to_drop = sojourn >= target_ && queue.packets > 1;
    if (!ok_to_drop) {
        first_above_time_ = 0.0;
        dropping_ = false;
        return {};
    }

    if (first_above_time_ == 0.0) {
        first_above_time_ = now + interval_;
        return {};
    }
    if (now < first_above_time_) {
        return {};
    }

    if (!dropping_) {
        dropping_ = true;
        drop_count_ = 1;
        next_drop_time_ = now + interval_;
        return decision_engine_.decide(packet, 1.0);
    }
    if (now >= next_drop_time_) {
        ++drop_count_;
        next_drop_time_ = now + interval_ / std::sqrt(static_cast<double>(drop_count_));
        return decision_engine_.decide(packet, 1.0);
    }
    return {};
}

AlgorithmIntervalTelemetry CoDel::onInterval(const RawIntervalMetrics&,
                                              const QueueSnapshot&,
                                              Seconds now) {
    const double score = clip01(last_sojourn_ / target_ - 1.0);
    const double probability = dropping_ ? 1.0 : 0.0;
    AlgorithmIntervalTelemetry telemetry{
        name(), now, score, probability,
        dropping_ ? CongestionState::Congested : CongestionState::Normal, {},
        std::nullopt, std::nullopt, std::nullopt};
    telemetry.codel = CoDelTrace{
        last_sojourn_, dropping_, target_, interval_, first_above_time_,
        next_drop_time_, drop_count_};
    return telemetry;
}

PIE::PIE(const SimulationConfig& config, std::uint64_t decision_seed)
    : link_bandwidth_bytes_per_second_(config.linkBytesPerSecond()),
      decision_engine_(decision_seed, config.ecn_enabled) {}

AQMDecision PIE::onArrival(const Packet& packet, const QueueSnapshot& queue, Seconds) {
    if ((previous_delay_ < target_delay_ / 2.0 && probability_ < 0.2) || queue.packets <= 2) {
        return {};
    }
    return decision_engine_.decide(packet, probability_);
}

AQMDecision PIE::onDequeue(const Packet&, const QueueSnapshot&, Seconds, Seconds) { return {}; }

AlgorithmIntervalTelemetry PIE::onInterval(const RawIntervalMetrics&,
                                            const QueueSnapshot& queue,
                                            Seconds now) {
    const double delay = static_cast<double>(queue.bytes) / link_bandwidth_bytes_per_second_;
    const double previous_delay = previous_delay_;
    const bool updated = now - last_update_time_ + 1e-12 >= update_interval_;
    if (updated) {
        const double adjustment = alpha_ * (delay - target_delay_) +
                                  beta_ * (delay - previous_delay_);
        probability_ = clip01(probability_ + adjustment);
        if (delay == 0.0 && previous_delay_ == 0.0) {
            probability_ *= 0.98;
        }
        previous_delay_ = delay;
        last_update_time_ = now;
    }
    const double score = clip01(delay / target_delay_ - 1.0);
    const CongestionState state = delay >= 2.0 * target_delay_
        ? CongestionState::Severe
        : (delay >= target_delay_ ? CongestionState::Congested : CongestionState::Normal);
    AlgorithmIntervalTelemetry telemetry{
        name(), now, score, probability_, state, {},
        std::nullopt, std::nullopt, std::nullopt};
    telemetry.pie = PIETrace{
        delay, previous_delay, probability_, target_delay_, updated, state};
    return telemetry;
}

std::unique_ptr<IAqmAlgorithm> makeAlgorithm(const std::string& name,
                                             const SimulationConfig& config,
                                             std::uint64_t seed) {
    if (name == "AHCI" || name == "AHCI-R" || name == "ahci") {
        return std::make_unique<AHCIAlgorithm>(config, seed);
    }
    if (name == "RED" || name == "red") {
        return std::make_unique<RED>(config, seed);
    }
    if (name == "CoDel" || name == "codel") {
        return std::make_unique<CoDel>(config, seed);
    }
    if (name == "PIE" || name == "pie") {
        return std::make_unique<PIE>(config, seed);
    }
    throw std::invalid_argument("unknown AQM algorithm: " + name);
}

} // namespace ahci
