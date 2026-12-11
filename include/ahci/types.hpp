#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace ahci {

using Seconds = double;

enum class CongestionState { Normal, Warning, Congested, Severe };
enum class PacketAction { Forward, MarkEcn, DropAqm, DropOverflow };

[[nodiscard]] std::string toString(CongestionState state);
[[nodiscard]] std::string toString(PacketAction action);

struct Packet {
    std::uint64_t id{};
    std::uint32_t size_bytes{1200};
    Seconds created_at{};
    Seconds enqueue_time{};
    bool ecn_capable{true};
    bool marked{false};
};

struct QueueSnapshot {
    std::uint64_t bytes{};
    std::uint64_t capacity_bytes{};
    std::size_t packets{};
    double link_bandwidth_bytes_per_second{};

    [[nodiscard]] double fraction() const noexcept {
        return capacity_bytes == 0
            ? 0.0
            : static_cast<double>(bytes) / static_cast<double>(capacity_bytes);
    }
};

struct TrafficSegment {
    Seconds start{};
    Seconds end{};
    double offered_rate_bytes_per_second{};
};

struct Scenario {
    std::string name;
    Seconds duration{};
    std::vector<TrafficSegment> segments;
};

struct RawIntervalMetrics {
    Seconds interval_start{};
    Seconds interval_end{};
    std::uint64_t arrived_bytes{};
    std::uint64_t served_bytes{};
    std::uint64_t queue_peak_bytes{};
    std::uint64_t queue_end_bytes{};
    std::uint64_t arrived_packets{};
    std::uint64_t departed_packets{};
    std::uint64_t overflow_packets{};
    std::uint64_t aqm_drop_packets{};
    std::uint64_t ecn_mark_packets{};
    Seconds backlogged_time{};
    Seconds valid_counter_time{};
    double mean_queue_bytes{};
    std::size_t queue_packets_end{};
    bool counters_valid{true};
    bool capacity_reconfigured{false};
};

struct AHCITrace {
    Seconds time{};
    double raw_arrival_rate{};
    double raw_service_rate{};
    double filtered_arrival_rate{};
    double filtered_service_rate{};
    double filtered_sojourn{};
    double delay_error{};
    double delay_risk{};
    double rate_deficit{};
    double rate_risk{};
    double rate_confidence_target{};
    double rate_confidence{};
    double remaining_buffer_bytes{};
    double time_to_fill{std::numeric_limits<double>::infinity()};
    double headroom_urgency{};
    double feedforward_evidence{};
    double ahci_score{};
    double controller_probability{};
    double effective_probability{};
    CongestionState state{CongestionState::Normal};
    bool hard_safety{};
    bool work_conserving_guard{};
};

struct REDTrace {
    double average_queue_bytes{};
    double minimum_threshold_bytes{};
    double maximum_threshold_bytes{};
    double maximum_probability{};
    double probability{};
};

struct CoDelTrace {
    double sojourn{};
    bool dropping{};
    Seconds target{};
    Seconds interval{};
    Seconds first_above_time{};
    Seconds next_drop_time{};
    std::uint64_t drop_count{};
};

struct PIETrace {
    double queue_delay{};
    double previous_delay{};
    double probability{};
    double target_delay{};
    bool updated{};
    CongestionState state{CongestionState::Normal};
};

struct AlgorithmIntervalTelemetry {
    std::string algorithm;
    Seconds time{};
    double score{};
    double probability{};
    CongestionState state{CongestionState::Normal};
    AHCITrace ahci{};
    std::optional<REDTrace> red;
    std::optional<CoDelTrace> codel;
    std::optional<PIETrace> pie;
};

struct AQMDecision {
    PacketAction action{PacketAction::Forward};
    double probability{};
    double random_draw{std::numeric_limits<double>::quiet_NaN()};
};

struct PacketTrace {
    std::string scenario;
    std::string algorithm;
    std::uint64_t packet_id{};
    Seconds time{};
    PacketAction action{PacketAction::Forward};
    double probability{};
    double random_draw{std::numeric_limits<double>::quiet_NaN()};
    std::uint64_t queue_bytes_before{};
    std::string decision_point{"arrival"};
    std::uint32_t packet_size_bytes{};
    Seconds packet_created_at{};
};

struct SummaryMetrics {
    std::string scenario;
    std::string algorithm;
    std::uint64_t offered_packets{};
    std::uint64_t transmitted_packets{};
    std::uint64_t aqm_drops{};
    std::uint64_t overflow_drops{};
    std::uint64_t ecn_marks{};
    double throughput_mbps{};
    double packet_loss_rate{};
    double average_rtt_ms{};
    double p95_rtt_ms{};
    double average_queue_occupancy{};
    double maximum_queue_occupancy{};
    double link_utilization{};
    double mean_ahci_score{};
    double state_normal_fraction{};
    double state_warning_fraction{};
    double state_congested_fraction{};
    double state_severe_fraction{};
};

struct AHCIConfig {
    Seconds control_interval{0.005};
    Seconds target_delay{0.015};
    Seconds severe_delay{0.030};
    Seconds delay_time_constant{0.0075};
    Seconds rate_time_constant{0.005};
    double confidence_alpha{0.25};
    double confidence_slew{0.25};
    double arrival_sample_target{32.0};
    double service_sample_target{32.0};
    double rate_risk_saturation{1.0};
    double feedforward_cap{0.5};
    double gain_integral{0.015};
    double gain_proportional{0.12};
    double gain_feedforward{0.015};
    double error_max{4.0};
    double probability_max{0.50};
    double upward_slew{0.05};
    double downward_slew{0.02};
    double idle_decay{0.02};
    double feedforward_minimum{0.05};
    double hard_queue_fraction{0.98};
    double release_queue_fraction{0.90};
    double safety_probability{0.10};
};

struct SimulationConfig {
    std::uint64_t seed{20260924};
    Seconds duration{10.0};
    std::uint64_t queue_capacity_bytes{256000};
    double link_bandwidth_mbps{100.0};
    Seconds one_way_propagation_delay{0.020};
    double traffic_intensity{0.90};
    double burst_multiplier{2.0};
    Seconds burst_start{3.0};
    Seconds burst_duration{0.5};
    std::uint32_t packet_size_bytes{1200};
    bool ecn_enabled{false};
    bool packet_trace_enabled{false};
    bool json_stream_enabled{false};
    std::string json_stream_path{"-"};
    std::string scenario_name{"steady"};
    std::string output_directory{"output"};
    AHCIConfig ahci{};

    [[nodiscard]] double linkBytesPerSecond() const noexcept {
        return link_bandwidth_mbps * 1'000'000.0 / 8.0;
    }
};

} // namespace ahci
