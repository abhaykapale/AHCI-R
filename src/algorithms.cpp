#include "ahci/algorithms.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace ahci {

std::string toString(CongestionState state) {
    switch (state) {
    case CongestionState::Normal: return "NORMAL";
    case CongestionState::Warning: return "WARNING";
    case CongestionState::Congested: return "CONGESTED";
    case CongestionState::Severe: return "SEVERE";
    }
    return "UNKNOWN";
}

std::string toString(PacketAction action) {
    switch (action) {
    case PacketAction::Forward: return "FORWARD";
    case PacketAction::MarkEcn: return "MARK_ECN";
    case PacketAction::DropAqm: return "DROP_AQM";
    case PacketAction::DropOverflow: return "DROP_OVERFLOW";
    }
    return "UNKNOWN";
}

EWMA::EWMA(double alpha) : alpha_(alpha) {
    if (!(alpha > 0.0 && alpha <= 1.0)) {
        throw std::invalid_argument("EWMA alpha must be in (0,1]");
    }
}

double EWMA::update(double sample) {
    if (!std::isfinite(sample)) {
        throw std::invalid_argument("EWMA sample must be finite");
    }
    if (!initialized_) {
        value_ = sample;
        initialized_ = true;
    } else {
        value_ = alpha_ * sample + (1.0 - alpha_) * value_;
    }
    return value_;
}

double EWMA::updateWithTimeConstant(double sample, Seconds elapsed, Seconds time_constant) {
    if (!(elapsed >= 0.0) || !(time_constant > 0.0) || !std::isfinite(sample)) {
        throw std::invalid_argument("invalid time-aware EWMA input");
    }
    if (!initialized_) {
        value_ = sample;
        initialized_ = true;
        return value_;
    }
    const double alpha = 1.0 - std::exp(-elapsed / time_constant);
    value_ = alpha * sample + (1.0 - alpha) * value_;
    return value_;
}

void EWMA::reset() noexcept {
    initialized_ = false;
    value_ = 0.0;
}

FiniteQueue::FiniteQueue(std::uint64_t capacity_bytes) : capacity_bytes_(capacity_bytes) {
    if (capacity_bytes_ == 0) {
        throw std::invalid_argument("queue capacity must be positive");
    }
}

bool FiniteQueue::canFit(std::uint32_t bytes) const noexcept {
    return bytes <= capacity_bytes_ - bytes_;
}

bool FiniteQueue::enqueue(Packet packet) {
    if (!canFit(packet.size_bytes)) {
        return false;
    }
    bytes_ += packet.size_bytes;
    packets_.push_back(std::move(packet));
    return true;
}

Packet FiniteQueue::popFront() {
    if (packets_.empty()) {
        throw std::underflow_error("cannot dequeue from empty queue");
    }
    Packet packet = std::move(packets_.front());
    packets_.pop_front();
    bytes_ -= packet.size_bytes;
    return packet;
}

Packet& FiniteQueue::front() {
    if (packets_.empty()) {
        throw std::underflow_error("empty queue has no front packet");
    }
    return packets_.front();
}

const Packet& FiniteQueue::front() const {
    if (packets_.empty()) {
        throw std::underflow_error("empty queue has no front packet");
    }
    return packets_.front();
}

double MetricNormalizer::delayRisk(double filtered_sojourn,
                                   double target_delay,
                                   double severe_delay) {
    if (!(target_delay > 0.0) || !(severe_delay > target_delay)) {
        throw std::invalid_argument("invalid delay normalization bounds");
    }
    return clip01((filtered_sojourn - target_delay) / (severe_delay - target_delay));
}

double MetricNormalizer::rateRisk(double positive_deficit,
                                  double effective_capacity,
                                  double saturation) {
    if (!(effective_capacity > 0.0) || !(saturation > 0.0)) {
        throw std::invalid_argument("invalid rate normalization values");
    }
    return clip01(std::max(0.0, positive_deficit) / (effective_capacity * saturation));
}

double MetricNormalizer::timeToFill(double remaining_bytes, double positive_excess_rate) {
    if (positive_excess_rate <= 0.0) {
        return std::numeric_limits<double>::infinity();
    }
    return std::max(0.0, remaining_bytes) / positive_excess_rate;
}

double MetricNormalizer::smoothstep(double x) noexcept {
    const double bounded = clip01(x);
    return bounded * bounded * (3.0 - 2.0 * bounded);
}

double MetricNormalizer::headroomUrgency(double time_to_fill,
                                         double hard_horizon,
                                         double guard_horizon) {
    if (!(hard_horizon >= 0.0) || !(guard_horizon > hard_horizon)) {
        throw std::invalid_argument("invalid headroom horizons");
    }
    if (!std::isfinite(time_to_fill)) {
        return 0.0;
    }
    return smoothstep((guard_horizon - time_to_fill) / (guard_horizon - hard_horizon));
}

AdaptiveWeightController::AdaptiveWeightController(double alpha,
                                                   double slew,
                                                   double arrival_sample_target,
                                                   double service_sample_target)
    : alpha_(alpha),
      slew_(slew),
      arrival_sample_target_(arrival_sample_target),
      service_sample_target_(service_sample_target) {
    if (!(alpha_ > 0.0 && alpha_ <= 1.0) || !(slew_ > 0.0 && slew_ <= 1.0) ||
        !(arrival_sample_target_ > 0.0) || !(service_sample_target_ > 0.0)) {
        throw std::invalid_argument("invalid adaptive authority configuration");
    }
}

double AdaptiveWeightController::update(const ReliabilityInput& input) {
    if (input.hard_failure) {
        target_ = 0.0;
        authority_ = 0.0;
        initialized_ = true;
        return authority_;
    }
    if (!(input.interval > 0.0)) {
        throw std::invalid_argument("reliability interval must be positive");
    }
    const double c_a = 1.0 - std::exp(-static_cast<double>(input.arrival_samples) /
                                      arrival_sample_target_);
    const double c_s = 1.0 - std::exp(-static_cast<double>(input.service_samples) /
                                      service_sample_target_);
    const double c_t = clip01(input.valid_counter_time / input.interval);
    const double c_b = std::sqrt(clip01(input.backlogged_time / input.interval));
    target_ = clip01(c_t * std::sqrt(c_a * c_s) * c_b);

    if (!initialized_) {
        authority_ = target_;
        initialized_ = true;
        return authority_;
    }
    const double candidate = authority_ + alpha_ * (target_ - authority_);
    authority_ += std::clamp(candidate - authority_, -slew_, slew_);
    authority_ = clip01(authority_);
    return authority_;
}

void CongestionStateMachine::setState(CongestionState state) noexcept {
    state_ = state;
    safe_dwell_ = 0;
    entry_dwell_ = 0;
}

CongestionState CongestionStateMachine::update(double filtered_delay,
                                               double target_delay,
                                               double severe_delay,
                                               double feedforward,
                                               double time_to_fill,
                                               double hard_horizon,
                                               double guard_horizon,
                                               double queue_fraction,
                                               double hard_queue_fraction,
                                               double release_queue_fraction,
                                               bool overflow) {
    const bool severe = filtered_delay >= severe_delay || time_to_fill <= hard_horizon ||
                        queue_fraction >= hard_queue_fraction || overflow;
    if (severe) {
        setState(CongestionState::Severe);
        return state_;
    }

    if (state_ == CongestionState::Severe) {
        const bool safe = filtered_delay < 0.8 * severe_delay && time_to_fill > guard_horizon &&
                          queue_fraction < release_queue_fraction;
        safe_dwell_ = safe ? safe_dwell_ + 1U : 0U;
        if (safe_dwell_ >= 3U) {
            setState(CongestionState::Congested);
        }
        return state_;
    }

    if (filtered_delay >= target_delay) {
        entry_dwell_ += 1U;
        if (entry_dwell_ >= 2U) {
            setState(CongestionState::Congested);
        }
        return state_;
    }

    if (state_ == CongestionState::Congested) {
        const bool safe = filtered_delay < 0.8 * target_delay;
        safe_dwell_ = safe ? safe_dwell_ + 1U : 0U;
        if (safe_dwell_ >= 3U) {
            setState(CongestionState::Warning);
        }
        return state_;
    }

    const bool warning = feedforward >= 0.1 || filtered_delay >= 0.8 * target_delay;
    if (warning) {
        setState(CongestionState::Warning);
        return state_;
    }

    if (state_ == CongestionState::Warning) {
        safe_dwell_ += 1U;
        if (safe_dwell_ >= 3U) {
            setState(CongestionState::Normal);
        }
    } else {
        state_ = CongestionState::Normal;
    }
    return state_;
}

DropDecisionEngine::DropDecisionEngine(std::uint64_t seed, bool ecn_enabled)
    : ecn_enabled_(ecn_enabled), random_(seed) {}

AQMDecision DropDecisionEngine::decide(const Packet& packet, double probability) {
    probability = clip01(probability);
    if (probability <= 0.0) {
        return {PacketAction::Forward, 0.0, std::numeric_limits<double>::quiet_NaN()};
    }
    const double draw = unit_(random_);
    if (draw >= probability) {
        return {PacketAction::Forward, probability, draw};
    }
    if (ecn_enabled_ && packet.ecn_capable) {
        return {PacketAction::MarkEcn, probability, draw};
    }
    return {PacketAction::DropAqm, probability, draw};
}

AHCIEngine::AHCIEngine(AHCIConfig config,
                       std::uint64_t buffer_capacity_bytes,
                       double nominal_capacity_bytes_per_second)
    : config_(config),
      buffer_capacity_bytes_(buffer_capacity_bytes),
      nominal_capacity_bytes_per_second_(nominal_capacity_bytes_per_second),
      arrival_rate_filter_(1.0 - std::exp(-config.control_interval / config.rate_time_constant)),
      service_rate_filter_(1.0 - std::exp(-config.control_interval / config.rate_time_constant)),
      delay_filter_(0.5),
      authority_controller_(config.confidence_alpha,
                            config.confidence_slew,
                            config.arrival_sample_target,
                            config.service_sample_target) {
    if (buffer_capacity_bytes_ == 0 || !(nominal_capacity_bytes_per_second_ > 0.0) ||
        !(config_.control_interval > 0.0) || !(config_.target_delay > 0.0) ||
        !(config_.severe_delay > config_.target_delay) ||
        !(config_.delay_time_constant > 0.0) || !(config_.rate_time_constant > 0.0)) {
        throw std::invalid_argument("invalid AHCI configuration");
    }
}

void AHCIEngine::onSojournSample(double sojourn, Seconds now) {
    const Seconds elapsed = have_sojourn_sample_
        ? std::max(0.0, now - last_sojourn_sample_time_)
        : config_.delay_time_constant;
    delay_filter_.updateWithTimeConstant(std::max(0.0, sojourn), elapsed,
                                         config_.delay_time_constant);
    last_sojourn_sample_time_ = now;
    have_sojourn_sample_ = true;
}

AHCITrace AHCIEngine::update(const RawIntervalMetrics& raw,
                             const QueueSnapshot& queue,
                             Seconds now) {
    const double interval = raw.interval_end - raw.interval_start;
    if (!(interval > 0.0)) {
        throw std::invalid_argument("AHCI interval must be positive");
    }

    const double raw_arrival = static_cast<double>(raw.arrived_bytes) / interval;
    const double raw_service = static_cast<double>(raw.served_bytes) / interval;
    const double filtered_arrival = arrival_rate_filter_.update(raw_arrival);
    const double filtered_service = service_rate_filter_.update(raw_service);

    if (queue.bytes == 0 && delay_filter_.initialized()) {
        delay_filter_.updateWithTimeConstant(0.0, interval, config_.delay_time_constant);
    }
    const double filtered_delay = delay_filter_.initialized() ? delay_filter_.value() : 0.0;

    const ReliabilityInput reliability{
        raw.arrived_packets,
        raw.departed_packets,
        raw.backlogged_time,
        raw.valid_counter_time,
        interval,
        !raw.counters_valid || raw.capacity_reconfigured
    };
    const double confidence = authority_controller_.update(reliability);

    const double deficit = filtered_arrival - filtered_service;
    const double positive_deficit = std::max(0.0, deficit);
    const double rate_risk = MetricNormalizer::rateRisk(
        positive_deficit, nominal_capacity_bytes_per_second_, config_.rate_risk_saturation);
    const double remaining = std::max(
        0.0, static_cast<double>(buffer_capacity_bytes_) -
             static_cast<double>(raw.queue_peak_bytes));
    const double fill_time = MetricNormalizer::timeToFill(remaining, positive_deficit);
    const double hard_horizon = config_.control_interval;
    const double guard_horizon = 3.0 * config_.control_interval;
    const double headroom = MetricNormalizer::headroomUrgency(
        fill_time, hard_horizon, guard_horizon);
    const double feedforward = clip01(confidence * rate_risk * headroom);
    const double delay_risk = MetricNormalizer::delayRisk(
        filtered_delay, config_.target_delay, config_.severe_delay);
    const double score = clip01(1.0 - (1.0 - delay_risk) *
                                      (1.0 - config_.feedforward_cap * feedforward));

    const double error = std::clamp(
        (filtered_delay - config_.target_delay) / config_.target_delay,
        -1.0, config_.error_max);
    const double delta_error = error - previous_error_;
    double delta_probability = config_.gain_integral * error +
                               config_.gain_proportional * delta_error +
                               config_.gain_feedforward * feedforward;
    if ((probability_ <= 0.0 && delta_probability < 0.0) ||
        (probability_ >= config_.probability_max && delta_probability > 0.0)) {
        delta_probability = 0.0;
    }
    delta_probability = std::clamp(delta_probability,
                                   -config_.downward_slew,
                                   config_.upward_slew);
    probability_ = std::clamp(probability_ + delta_probability,
                              0.0, config_.probability_max);

    if (queue.bytes == 0 && filtered_delay < config_.target_delay / 2.0) {
        probability_ *= (1.0 - config_.idle_decay);
        if (probability_ < 1e-9) {
            probability_ = 0.0;
        }
    }

    const double peak_fraction = static_cast<double>(raw.queue_peak_bytes) /
                                 static_cast<double>(buffer_capacity_bytes_);
    if (peak_fraction >= config_.hard_queue_fraction || raw.overflow_packets > 0) {
        safety_latched_ = true;
    } else if (queue.fraction() < config_.release_queue_fraction) {
        safety_latched_ = false;
    }
    if (safety_latched_) {
        probability_ = std::max(probability_, config_.safety_probability);
    }

    const bool work_guard = filtered_delay < config_.target_delay / 2.0 &&
                            feedforward < config_.feedforward_minimum &&
                            queue.packets <= 2;
    const double effective_probability = work_guard ? 0.0 : probability_;
    const CongestionState state = state_machine_.update(
        filtered_delay, config_.target_delay, config_.severe_delay, feedforward,
        fill_time, hard_horizon, guard_horizon, peak_fraction,
        config_.hard_queue_fraction, config_.release_queue_fraction,
        raw.overflow_packets > 0);

    last_trace_ = AHCITrace{
        now,
        raw_arrival,
        raw_service,
        filtered_arrival,
        filtered_service,
        filtered_delay,
        error,
        delay_risk,
        deficit,
        rate_risk,
        authority_controller_.target(),
        confidence,
        remaining,
        fill_time,
        headroom,
        feedforward,
        score,
        probability_,
        effective_probability,
        state,
        safety_latched_,
        work_guard
    };
    previous_error_ = error;
    return last_trace_;
}

double AHCIEngine::effectiveProbability(const QueueSnapshot& queue) const {
    if (queue.fraction() >= config_.hard_queue_fraction) {
        return std::max(last_trace_.effective_probability, config_.safety_probability);
    }
    return last_trace_.effective_probability;
}

AHCIAlgorithm::AHCIAlgorithm(const SimulationConfig& config, std::uint64_t decision_seed)
    : engine_(config.ahci, config.queue_capacity_bytes, config.linkBytesPerSecond()),
      decision_engine_(decision_seed, config.ecn_enabled) {}

AQMDecision AHCIAlgorithm::onArrival(const Packet& packet,
                                     const QueueSnapshot& queue,
                                     Seconds) {
    return decision_engine_.decide(packet, engine_.effectiveProbability(queue));
}

AQMDecision AHCIAlgorithm::onDequeue(const Packet&, const QueueSnapshot&, Seconds, Seconds) {
    return {};
}

void AHCIAlgorithm::onSuccessfulDequeue(const Packet&, Seconds sojourn, Seconds now) {
    engine_.onSojournSample(sojourn, now);
}

AlgorithmIntervalTelemetry AHCIAlgorithm::onInterval(const RawIntervalMetrics& raw,
                                                     const QueueSnapshot& queue,
                                                     Seconds now) {
    const AHCITrace trace = engine_.update(raw, queue, now);
    return {name(), now, trace.ahci_score, trace.effective_probability, trace.state, trace,
            std::nullopt, std::nullopt, std::nullopt};
}

} // namespace ahci
