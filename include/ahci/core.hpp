#pragma once

#include "ahci/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>

namespace ahci {

[[nodiscard]] inline double clip01(double value) noexcept {
    return std::clamp(value, 0.0, 1.0);
}

class EWMA {
public:
    explicit EWMA(double alpha = 0.5);

    double update(double sample);
    double updateWithTimeConstant(double sample, Seconds elapsed, Seconds time_constant);
    void reset() noexcept;
    [[nodiscard]] bool initialized() const noexcept { return initialized_; }
    [[nodiscard]] double value() const noexcept { return value_; }

private:
    double alpha_;
    bool initialized_{false};
    double value_{0.0};
};

class FiniteQueue {
public:
    explicit FiniteQueue(std::uint64_t capacity_bytes);

    [[nodiscard]] bool canFit(std::uint32_t bytes) const noexcept;
    bool enqueue(Packet packet);
    Packet popFront();
    [[nodiscard]] Packet& front();
    [[nodiscard]] const Packet& front() const;
    [[nodiscard]] bool empty() const noexcept { return packets_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return packets_.size(); }
    [[nodiscard]] std::uint64_t bytes() const noexcept { return bytes_; }
    [[nodiscard]] std::uint64_t capacityBytes() const noexcept { return capacity_bytes_; }

private:
    std::uint64_t capacity_bytes_;
    std::uint64_t bytes_{0};
    std::deque<Packet> packets_;
};

class MetricNormalizer {
public:
    [[nodiscard]] static double delayRisk(double filtered_sojourn,
                                          double target_delay,
                                          double severe_delay);
    [[nodiscard]] static double rateRisk(double positive_deficit,
                                         double effective_capacity,
                                         double saturation);
    [[nodiscard]] static double timeToFill(double remaining_bytes,
                                           double positive_excess_rate);
    [[nodiscard]] static double headroomUrgency(double time_to_fill,
                                                double hard_horizon,
                                                double guard_horizon);
    [[nodiscard]] static double smoothstep(double x) noexcept;
};

struct ReliabilityInput {
    std::uint64_t arrival_samples{};
    std::uint64_t service_samples{};
    Seconds backlogged_time{};
    Seconds valid_counter_time{};
    Seconds interval{};
    bool hard_failure{false};
};

// The approved revised design removed general five-metric weight adaptation.
// This component adapts only the bounded authority/confidence of the
// rate-deficit feed-forward term.
class AdaptiveWeightController {
public:
    AdaptiveWeightController(double alpha,
                             double slew,
                             double arrival_sample_target,
                             double service_sample_target);

    double update(const ReliabilityInput& input);
    [[nodiscard]] double target() const noexcept { return target_; }
    [[nodiscard]] double authority() const noexcept { return authority_; }

private:
    double alpha_;
    double slew_;
    double arrival_sample_target_;
    double service_sample_target_;
    bool initialized_{false};
    double target_{0.0};
    double authority_{0.0};
};

class CongestionStateMachine {
public:
    CongestionState update(double filtered_delay,
                           double target_delay,
                           double severe_delay,
                           double feedforward,
                           double time_to_fill,
                           double hard_horizon,
                           double guard_horizon,
                           double queue_fraction,
                           double hard_queue_fraction,
                           double release_queue_fraction,
                           bool overflow);

    [[nodiscard]] CongestionState state() const noexcept { return state_; }

private:
    void setState(CongestionState state) noexcept;
    CongestionState state_{CongestionState::Normal};
    unsigned safe_dwell_{0};
    unsigned entry_dwell_{0};
};

class DropDecisionEngine {
public:
    DropDecisionEngine(std::uint64_t seed, bool ecn_enabled);

    AQMDecision decide(const Packet& packet, double probability);

private:
    bool ecn_enabled_;
    std::mt19937_64 random_;
    std::uniform_real_distribution<double> unit_{0.0, 1.0};
};

} // namespace ahci
