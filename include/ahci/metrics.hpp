#pragma once

#include "ahci/types.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace ahci {

class MetricCollector {
public:
    MetricCollector(Seconds start_time, std::uint64_t initial_queue_bytes, bool initial_backlogged);

    void observeState(Seconds now, std::uint64_t queue_bytes, bool backlogged);
    void onArrival(std::uint32_t bytes);
    void onService(std::uint32_t bytes);
    void onOverflow();
    void onAqmDrop();
    void onEcnMark();
    RawIntervalMetrics closeInterval(Seconds now,
                                     std::uint64_t queue_bytes,
                                     std::size_t queue_packets,
                                     bool backlogged);

private:
    Seconds interval_start_;
    Seconds last_observation_time_;
    std::uint64_t last_queue_bytes_;
    bool last_backlogged_;
    double queue_byte_time_{0.0};
    Seconds backlogged_time_{0.0};
    std::uint64_t queue_peak_bytes_{};
    std::uint64_t arrived_bytes_{};
    std::uint64_t served_bytes_{};
    std::uint64_t arrived_packets_{};
    std::uint64_t departed_packets_{};
    std::uint64_t overflow_packets_{};
    std::uint64_t aqm_drop_packets_{};
    std::uint64_t ecn_mark_packets_{};
};

class MetricsRecorder {
public:
    MetricsRecorder(std::filesystem::path output_directory,
                    std::string scenario,
                    std::string algorithm,
                    Seconds duration,
                    double link_bandwidth_bytes_per_second,
                    std::uint64_t queue_capacity_bytes,
                    bool packet_trace_enabled);

    void observeQueue(Seconds now, std::uint64_t queue_bytes);
    void onOfferedPacket();
    void addLinkBusyTime(Seconds duration);
    void onTransmit(const Packet& packet, Seconds completion_time, Seconds rtt);
    void onDecision(const PacketTrace& trace);
    void onInterval(const RawIntervalMetrics& raw, const AlgorithmIntervalTelemetry& telemetry);
    SummaryMetrics finalize();

    static void writeSummaryCsv(const std::filesystem::path& output_directory,
                                const std::vector<SummaryMetrics>& summaries);

private:
    void writeIntervalHeader();
    void writePacketHeader();

    std::filesystem::path output_directory_;
    std::string scenario_;
    std::string algorithm_;
    Seconds duration_;
    double link_bandwidth_bytes_per_second_;
    std::uint64_t queue_capacity_bytes_;
    bool packet_trace_enabled_;
    std::ofstream interval_csv_;
    std::ofstream packet_csv_;
    Seconds last_queue_time_{0.0};
    std::uint64_t last_queue_bytes_{0};
    double queue_byte_time_{0.0};
    std::uint64_t maximum_queue_bytes_{0};
    std::uint64_t offered_packets_{0};
    std::uint64_t transmitted_packets_{0};
    std::uint64_t transmitted_bytes_{0};
    Seconds link_busy_time_{0.0};
    std::uint64_t aqm_drops_{0};
    std::uint64_t overflow_drops_{0};
    std::uint64_t ecn_marks_{0};
    std::vector<double> rtts_;
    double ahci_sum_{0.0};
    std::uint64_t interval_count_{0};
    std::map<CongestionState, std::uint64_t> state_counts_;
};

} // namespace ahci
