#pragma once

#include "ahci/core.hpp"
#include "ahci/types.hpp"

#include <memory>
#include <string>

namespace ahci {

class IAqmAlgorithm {
public:
    virtual ~IAqmAlgorithm() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    virtual AQMDecision onArrival(const Packet& packet,
                                  const QueueSnapshot& queue,
                                  Seconds now) = 0;
    virtual AQMDecision onDequeue(const Packet& packet,
                                  const QueueSnapshot& queue,
                                  Seconds sojourn,
                                  Seconds now) = 0;
    virtual void onSuccessfulDequeue(const Packet& packet, Seconds sojourn, Seconds now) = 0;
    virtual AlgorithmIntervalTelemetry onInterval(const RawIntervalMetrics& raw,
                                                  const QueueSnapshot& queue,
                                                  Seconds now) = 0;
};

class AHCIEngine {
public:
    AHCIEngine(AHCIConfig config,
               std::uint64_t buffer_capacity_bytes,
               double nominal_capacity_bytes_per_second);

    void onSojournSample(double sojourn, Seconds now);
    AHCITrace update(const RawIntervalMetrics& raw, const QueueSnapshot& queue, Seconds now);
    [[nodiscard]] double effectiveProbability(const QueueSnapshot& queue) const;
    [[nodiscard]] const AHCITrace& lastTrace() const noexcept { return last_trace_; }

private:
    AHCIConfig config_;
    std::uint64_t buffer_capacity_bytes_;
    double nominal_capacity_bytes_per_second_;
    EWMA arrival_rate_filter_;
    EWMA service_rate_filter_;
    EWMA delay_filter_;
    AdaptiveWeightController authority_controller_;
    CongestionStateMachine state_machine_;
    Seconds last_sojourn_sample_time_{0.0};
    bool have_sojourn_sample_{false};
    double probability_{0.0};
    double previous_error_{0.0};
    bool safety_latched_{false};
    AHCITrace last_trace_{};
};

class AHCIAlgorithm final : public IAqmAlgorithm {
public:
    AHCIAlgorithm(const SimulationConfig& config, std::uint64_t decision_seed);

    [[nodiscard]] std::string name() const override { return "AHCI-R"; }
    AQMDecision onArrival(const Packet& packet,
                          const QueueSnapshot& queue,
                          Seconds now) override;
    AQMDecision onDequeue(const Packet& packet,
                          const QueueSnapshot& queue,
                          Seconds sojourn,
                          Seconds now) override;
    void onSuccessfulDequeue(const Packet& packet, Seconds sojourn, Seconds now) override;
    AlgorithmIntervalTelemetry onInterval(const RawIntervalMetrics& raw,
                                          const QueueSnapshot& queue,
                                          Seconds now) override;

private:
    AHCIEngine engine_;
    DropDecisionEngine decision_engine_;
};

class RED final : public IAqmAlgorithm {
public:
    RED(const SimulationConfig& config, std::uint64_t decision_seed);

    [[nodiscard]] std::string name() const override { return "RED"; }
    AQMDecision onArrival(const Packet& packet,
                          const QueueSnapshot& queue,
                          Seconds now) override;
    AQMDecision onDequeue(const Packet&, const QueueSnapshot&, Seconds, Seconds) override;
    void onSuccessfulDequeue(const Packet&, Seconds, Seconds) override {}
    AlgorithmIntervalTelemetry onInterval(const RawIntervalMetrics& raw,
                                          const QueueSnapshot& queue,
                                          Seconds now) override;

private:
    double min_threshold_bytes_;
    double max_threshold_bytes_;
    double max_probability_{0.10};
    EWMA average_queue_{0.002};
    DropDecisionEngine decision_engine_;
    double last_probability_{0.0};
};

class CoDel final : public IAqmAlgorithm {
public:
    CoDel(const SimulationConfig& config, std::uint64_t decision_seed);

    [[nodiscard]] std::string name() const override { return "CoDel"; }
    AQMDecision onArrival(const Packet&, const QueueSnapshot&, Seconds) override;
    AQMDecision onDequeue(const Packet& packet,
                          const QueueSnapshot& queue,
                          Seconds sojourn,
                          Seconds now) override;
    void onSuccessfulDequeue(const Packet&, Seconds, Seconds) override {}
    AlgorithmIntervalTelemetry onInterval(const RawIntervalMetrics& raw,
                                          const QueueSnapshot& queue,
                                          Seconds now) override;

private:
    Seconds target_{0.005};
    Seconds interval_{0.100};
    Seconds first_above_time_{0.0};
    Seconds next_drop_time_{0.0};
    std::uint64_t drop_count_{0};
    bool dropping_{false};
    DropDecisionEngine decision_engine_;
    double last_sojourn_{0.0};
};

class PIE final : public IAqmAlgorithm {
public:
    PIE(const SimulationConfig& config, std::uint64_t decision_seed);

    [[nodiscard]] std::string name() const override { return "PIE"; }
    AQMDecision onArrival(const Packet& packet,
                          const QueueSnapshot& queue,
                          Seconds now) override;
    AQMDecision onDequeue(const Packet&, const QueueSnapshot&, Seconds, Seconds) override;
    void onSuccessfulDequeue(const Packet&, Seconds, Seconds) override {}
    AlgorithmIntervalTelemetry onInterval(const RawIntervalMetrics& raw,
                                          const QueueSnapshot& queue,
                                          Seconds now) override;

private:
    Seconds update_interval_{0.015};
    Seconds last_update_time_{0.0};
    double target_delay_{0.015};
    double alpha_{0.125};
    double beta_{1.25};
    double probability_{0.0};
    double previous_delay_{0.0};
    double link_bandwidth_bytes_per_second_;
    DropDecisionEngine decision_engine_;
};

[[nodiscard]] std::unique_ptr<IAqmAlgorithm>
makeAlgorithm(const std::string& name, const SimulationConfig& config, std::uint64_t seed);

} // namespace ahci
