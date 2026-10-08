#include "ahci/metrics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <limits>
#include <stdexcept>

namespace ahci {

namespace {

std::string safeName(std::string value) {
    for (char& c : value) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')) {
            c = '_';
        }
    }
    return value;
}

double fraction(std::uint64_t value, std::uint64_t total) {
    return total == 0 ? 0.0 : static_cast<double>(value) / static_cast<double>(total);
}

} // namespace

MetricCollector::MetricCollector(Seconds start_time,
                                 std::uint64_t initial_queue_bytes,
                                 bool initial_backlogged)
    : interval_start_(start_time),
      last_observation_time_(start_time),
      last_queue_bytes_(initial_queue_bytes),
      last_backlogged_(initial_backlogged),
      queue_peak_bytes_(initial_queue_bytes) {}

void MetricCollector::observeState(Seconds now,
                                   std::uint64_t queue_bytes,
                                   bool backlogged) {
    if (now < last_observation_time_) {
        throw std::logic_error("metric observation time moved backwards");
    }
    const Seconds elapsed = now - last_observation_time_;
    queue_byte_time_ += static_cast<double>(last_queue_bytes_) * elapsed;
    if (last_backlogged_) {
        backlogged_time_ += elapsed;
    }
    last_observation_time_ = now;
    last_queue_bytes_ = queue_bytes;
    last_backlogged_ = backlogged;
    queue_peak_bytes_ = std::max(queue_peak_bytes_, queue_bytes);
}

void MetricCollector::onArrival(std::uint32_t bytes) {
    arrived_bytes_ += bytes;
    ++arrived_packets_;
}

void MetricCollector::onService(std::uint32_t bytes) {
    served_bytes_ += bytes;
    ++departed_packets_;
}

void MetricCollector::onOverflow() { ++overflow_packets_; }
void MetricCollector::onAqmDrop() { ++aqm_drop_packets_; }
void MetricCollector::onEcnMark() { ++ecn_mark_packets_; }

RawIntervalMetrics MetricCollector::closeInterval(Seconds now,
                                                  std::uint64_t queue_bytes,
                                                  std::size_t queue_packets,
                                                  bool backlogged) {
    observeState(now, queue_bytes, backlogged);
    const Seconds interval = now - interval_start_;
    if (!(interval > 0.0)) {
        throw std::logic_error("cannot close a zero-length metric interval");
    }
    RawIntervalMetrics raw{
        interval_start_, now, arrived_bytes_, served_bytes_, queue_peak_bytes_, queue_bytes,
        arrived_packets_, departed_packets_, overflow_packets_, aqm_drop_packets_,
        ecn_mark_packets_, backlogged_time_, interval, queue_byte_time_ / interval,
        queue_packets, true, false
    };

    interval_start_ = now;
    last_observation_time_ = now;
    last_queue_bytes_ = queue_bytes;
    last_backlogged_ = backlogged;
    queue_byte_time_ = 0.0;
    backlogged_time_ = 0.0;
    queue_peak_bytes_ = queue_bytes;
    arrived_bytes_ = 0;
    served_bytes_ = 0;
    arrived_packets_ = 0;
    departed_packets_ = 0;
    overflow_packets_ = 0;
    aqm_drop_packets_ = 0;
    ecn_mark_packets_ = 0;
    return raw;
}

MetricsRecorder::MetricsRecorder(std::filesystem::path output_directory,
                                 std::string scenario,
                                 std::string algorithm,
                                 Seconds duration,
                                 double link_bandwidth_bytes_per_second,
                                 std::uint64_t queue_capacity_bytes,
                                 bool packet_trace_enabled)
    : output_directory_(std::move(output_directory)),
      scenario_(std::move(scenario)),
      algorithm_(std::move(algorithm)),
      duration_(duration),
      link_bandwidth_bytes_per_second_(link_bandwidth_bytes_per_second),
      queue_capacity_bytes_(queue_capacity_bytes),
      packet_trace_enabled_(packet_trace_enabled) {
    std::filesystem::create_directories(output_directory_);
    const std::string prefix = safeName(scenario_) + "-" + safeName(algorithm_);
    interval_csv_.open(output_directory_ / (prefix + "-intervals.csv"));
    if (!interval_csv_) {
        throw std::runtime_error("unable to open interval CSV");
    }
    interval_csv_ << std::setprecision(12);
    writeIntervalHeader();
    if (packet_trace_enabled_) {
        packet_csv_.open(output_directory_ / (prefix + "-packets.csv"));
        if (!packet_csv_) {
            throw std::runtime_error("unable to open packet CSV");
        }
        packet_csv_ << std::setprecision(12);
        writePacketHeader();
    }
}

void MetricsRecorder::writeIntervalHeader() {
    interval_csv_
        << "scenario,algorithm,time_s,interval_start_s,arrived_packets,arrived_bytes,"
           "departed_packets,served_bytes,aqm_drops,overflow_drops,ecn_marks,"
           "mean_queue_bytes,peak_queue_bytes,end_queue_bytes,end_queue_packets,"
           "backlogged_time_s,valid_counter_time_s,queue_fraction,"
           "raw_arrival_Bps,raw_service_Bps,filtered_arrival_Bps,filtered_service_Bps,"
           "filtered_sojourn_s,delay_error,delay_risk,rate_deficit_Bps,rate_risk,"
           "confidence_target,confidence,remaining_buffer_bytes,time_to_fill_s,"
           "headroom_urgency,feedforward,ahci_score,controller_probability,"
           "effective_probability,state,hard_safety,work_conserving_guard\n";
}

void MetricsRecorder::writePacketHeader() {
    packet_csv_ << "scenario,algorithm,packet_id,time_s,action,probability,random_draw,"
                   "queue_bytes_before\n";
}

void MetricsRecorder::observeQueue(Seconds now, std::uint64_t queue_bytes) {
    if (now < last_queue_time_) {
        throw std::logic_error("queue observation time moved backwards");
    }
    queue_byte_time_ += static_cast<double>(last_queue_bytes_) * (now - last_queue_time_);
    last_queue_time_ = now;
    last_queue_bytes_ = queue_bytes;
    maximum_queue_bytes_ = std::max(maximum_queue_bytes_, queue_bytes);
}

void MetricsRecorder::onOfferedPacket() { ++offered_packets_; }

void MetricsRecorder::addLinkBusyTime(Seconds duration) {
    if (duration < 0.0) {
        throw std::invalid_argument("link busy duration cannot be negative");
    }
    link_busy_time_ += duration;
}

void MetricsRecorder::onTransmit(const Packet& packet, Seconds, Seconds rtt) {
    ++transmitted_packets_;
    transmitted_bytes_ += packet.size_bytes;
    rtts_.push_back(rtt);
}

void MetricsRecorder::onDecision(const PacketTrace& trace) {
    switch (trace.action) {
    case PacketAction::DropAqm: ++aqm_drops_; break;
    case PacketAction::DropOverflow: ++overflow_drops_; break;
    case PacketAction::MarkEcn: ++ecn_marks_; break;
    case PacketAction::Forward: break;
    }
    if (packet_trace_enabled_) {
        packet_csv_ << trace.scenario << ',' << trace.algorithm << ',' << trace.packet_id << ','
                    << trace.time << ',' << toString(trace.action) << ',' << trace.probability << ',';
        if (std::isfinite(trace.random_draw)) {
            packet_csv_ << trace.random_draw;
        }
        packet_csv_ << ',' << trace.queue_bytes_before << '\n';
    }
}

void MetricsRecorder::onInterval(const RawIntervalMetrics& raw,
                                 const AlgorithmIntervalTelemetry& telemetry) {
    ++interval_count_;
    ++state_counts_[telemetry.state];
    ahci_sum_ += telemetry.algorithm == "AHCI-R" ? telemetry.score : 0.0;
    const AHCITrace& h = telemetry.ahci;
    interval_csv_
        << scenario_ << ',' << algorithm_ << ',' << telemetry.time << ',' << raw.interval_start << ','
        << raw.arrived_packets << ',' << raw.arrived_bytes << ',' << raw.departed_packets << ','
        << raw.served_bytes << ',' << raw.aqm_drop_packets << ',' << raw.overflow_packets << ','
        << raw.ecn_mark_packets << ',' << raw.mean_queue_bytes << ',' << raw.queue_peak_bytes << ','
        << raw.queue_end_bytes << ',' << raw.queue_packets_end << ',' << raw.backlogged_time << ','
        << raw.valid_counter_time << ','
        << static_cast<double>(raw.queue_end_bytes) / static_cast<double>(queue_capacity_bytes_) << ','
        << h.raw_arrival_rate << ',' << h.raw_service_rate << ','
        << h.filtered_arrival_rate << ',' << h.filtered_service_rate << ','
        << h.filtered_sojourn << ',' << h.delay_error << ',' << h.delay_risk << ','
        << h.rate_deficit << ',' << h.rate_risk << ',' << h.rate_confidence_target << ','
        << h.rate_confidence << ',' << h.remaining_buffer_bytes << ',';
    if (std::isfinite(h.time_to_fill)) {
        interval_csv_ << h.time_to_fill;
    }
    interval_csv_ << ',' << h.headroom_urgency << ',' << h.feedforward_evidence << ','
                  << telemetry.score << ',' << h.controller_probability << ','
                  << telemetry.probability << ',' << toString(telemetry.state) << ','
                  << (h.hard_safety ? 1 : 0) << ',' << (h.work_conserving_guard ? 1 : 0) << '\n';
}

SummaryMetrics MetricsRecorder::finalize() {
    observeQueue(duration_, last_queue_bytes_);
    std::sort(rtts_.begin(), rtts_.end());
    double average_rtt = 0.0;
    for (double rtt : rtts_) {
        average_rtt += rtt;
    }
    if (!rtts_.empty()) {
        average_rtt /= static_cast<double>(rtts_.size());
    }
    double p95 = 0.0;
    if (!rtts_.empty()) {
        const std::size_t index = static_cast<std::size_t>(
            std::ceil(0.95 * static_cast<double>(rtts_.size()))) - 1U;
        p95 = rtts_[std::min(index, rtts_.size() - 1U)];
    }
    const std::uint64_t total_drops = aqm_drops_ + overflow_drops_;
    const double transmitted_bytes = static_cast<double>(transmitted_bytes_);
    const double intervals = static_cast<double>(interval_count_);
    return SummaryMetrics{
        scenario_, algorithm_, offered_packets_, transmitted_packets_, aqm_drops_, overflow_drops_,
        ecn_marks_, transmitted_bytes * 8.0 / duration_ / 1'000'000.0,
        fraction(total_drops, offered_packets_), average_rtt * 1000.0, p95 * 1000.0,
        queue_byte_time_ / duration_ / static_cast<double>(queue_capacity_bytes_),
        static_cast<double>(maximum_queue_bytes_) / static_cast<double>(queue_capacity_bytes_),
        std::clamp(link_busy_time_ / duration_, 0.0, 1.0),
        interval_count_ == 0 ? 0.0 : ahci_sum_ / intervals,
        interval_count_ == 0 ? 0.0 : static_cast<double>(state_counts_[CongestionState::Normal]) / intervals,
        interval_count_ == 0 ? 0.0 : static_cast<double>(state_counts_[CongestionState::Warning]) / intervals,
        interval_count_ == 0 ? 0.0 : static_cast<double>(state_counts_[CongestionState::Congested]) / intervals,
        interval_count_ == 0 ? 0.0 : static_cast<double>(state_counts_[CongestionState::Severe]) / intervals
    };
}

void MetricsRecorder::writeSummaryCsv(const std::filesystem::path& output_directory,
                                      const std::vector<SummaryMetrics>& summaries) {
    std::filesystem::create_directories(output_directory);
    std::ofstream out(output_directory / "summary.csv");
    if (!out) {
        throw std::runtime_error("unable to open summary CSV");
    }
    out << std::setprecision(12)
        << "scenario,algorithm,offered_packets,transmitted_packets,aqm_drops,overflow_drops,"
           "drop_count,ecn_marks,throughput_mbps,packet_loss_rate,average_rtt_ms,p95_rtt_ms,"
           "average_queue_occupancy,max_queue_occupancy,link_utilization,mean_ahci_score,"
           "state_normal_fraction,state_warning_fraction,state_congested_fraction,"
           "state_severe_fraction\n";
    for (const auto& s : summaries) {
        out << s.scenario << ',' << s.algorithm << ',' << s.offered_packets << ','
            << s.transmitted_packets << ',' << s.aqm_drops << ',' << s.overflow_drops << ','
            << s.aqm_drops + s.overflow_drops << ',' << s.ecn_marks << ',' << s.throughput_mbps << ','
            << s.packet_loss_rate << ',' << s.average_rtt_ms << ',' << s.p95_rtt_ms << ','
            << s.average_queue_occupancy << ',' << s.maximum_queue_occupancy << ','
            << s.link_utilization << ',' << s.mean_ahci_score << ',' << s.state_normal_fraction << ','
            << s.state_warning_fraction << ',' << s.state_congested_fraction << ','
            << s.state_severe_fraction << '\n';
    }
}

} // namespace ahci
