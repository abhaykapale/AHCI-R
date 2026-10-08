#include "ahci/event_stream.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace ahci {

namespace {

std::string quoted(const std::string& value) {
    std::ostringstream out;
    out << '"';
    for (const unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (c < 0x20U) {
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                    << static_cast<unsigned>(c) << std::dec;
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    out << '"';
    return out.str();
}

void numberOrNull(std::ostream& out, double value) {
    if (std::isfinite(value)) {
        out << value;
    } else {
        out << "null";
    }
}

void nullableNumber(std::ostream& out, const std::optional<double>& value) {
    if (value.has_value()) {
        numberOrNull(out, *value);
    } else {
        out << "null";
    }
}

void nullableInteger(std::ostream& out, const std::optional<std::uint64_t>& value) {
    if (value.has_value()) {
        out << *value;
    } else {
        out << "null";
    }
}

void nullableBool(std::ostream& out, const std::optional<bool>& value) {
    if (value.has_value()) {
        out << (*value ? "true" : "false");
    } else {
        out << "null";
    }
}

void nullableString(std::ostream& out, const std::optional<std::string>& value) {
    if (value.has_value()) {
        out << quoted(*value);
    } else {
        out << "null";
    }
}

} // namespace

JsonEventStream::JsonEventStream(std::ostream& output) : output_(output) {
    output_.imbue(std::locale::classic());
    output_ << std::setprecision(17);
}

void JsonEventStream::simulationStart(const SimulationConfig& config,
                                      const Scenario& scenario,
                                      const std::string& algorithm,
                                      std::size_t offered_packet_count) {
    output_ << "{\"event_type\":\"simulation_start\",\"schema_version\":1,\"simulation_time\":0"
            << ",\"scenario\":" << quoted(scenario.name)
            << ",\"algorithm\":" << quoted(algorithm)
            << ",\"seed\":" << config.seed
            << ",\"duration\":" << scenario.duration
            << ",\"offered_packet_count\":" << offered_packet_count
            << ",\"packet_size_bytes\":" << config.packet_size_bytes
            << ",\"queue_capacity_bytes\":" << config.queue_capacity_bytes
            << ",\"link_bandwidth_bytes_per_second\":" << config.linkBytesPerSecond()
            << ",\"one_way_propagation_delay\":" << config.one_way_propagation_delay
            << ",\"control_interval\":" << config.ahci.control_interval
            << "}\n";
    if (!output_) {
        throw std::runtime_error("unable to write JSON event stream");
    }
}

void JsonEventStream::intervalUpdate(const std::string& scenario,
                                     const RawIntervalMetrics& raw,
                                     const AlgorithmIntervalTelemetry& telemetry,
                                     std::uint64_t queue_capacity_bytes) {
    const bool is_ahci = telemetry.algorithm == "AHCI-R";
    const AHCITrace& h = telemetry.ahci;
    const auto ahciNumber = [&](double value) -> std::optional<double> {
        return is_ahci ? std::optional<double>{value} : std::nullopt;
    };
    const double queue_fraction = queue_capacity_bytes == 0
        ? 0.0
        : static_cast<double>(raw.queue_end_bytes) /
          static_cast<double>(queue_capacity_bytes);

    output_ << "{\"event_type\":\"interval_update\",\"schema_version\":1"
            << ",\"simulation_time\":" << telemetry.time
            << ",\"scenario\":" << quoted(scenario)
            << ",\"algorithm\":" << quoted(telemetry.algorithm)
            << ",\"time\":" << telemetry.time
            << ",\"interval_start\":" << raw.interval_start
            << ",\"interval_end\":" << raw.interval_end
            << ",\"arrived_packets\":" << raw.arrived_packets
            << ",\"arrived_bytes\":" << raw.arrived_bytes
            << ",\"departed_packets\":" << raw.departed_packets
            << ",\"served_bytes\":" << raw.served_bytes
            << ",\"mean_queue_bytes\":" << raw.mean_queue_bytes
            << ",\"peak_queue_bytes\":" << raw.queue_peak_bytes;

    output_ << ",\"raw_arrival_rate\":";
    nullableNumber(output_, ahciNumber(h.raw_arrival_rate));
    output_ << ",\"raw_service_rate\":";
    nullableNumber(output_, ahciNumber(h.raw_service_rate));
    output_ << ",\"filtered_arrival_rate\":";
    nullableNumber(output_, ahciNumber(h.filtered_arrival_rate));
    output_ << ",\"filtered_service_rate\":";
    nullableNumber(output_, ahciNumber(h.filtered_service_rate));
    output_ << ",\"filtered_sojourn\":";
    nullableNumber(output_, ahciNumber(h.filtered_sojourn));
    output_ << ",\"delay_error\":";
    nullableNumber(output_, ahciNumber(h.delay_error));
    output_ << ",\"delay_risk\":";
    nullableNumber(output_, ahciNumber(h.delay_risk));
    output_ << ",\"rate_deficit\":";
    nullableNumber(output_, ahciNumber(h.rate_deficit));
    output_ << ",\"rate_risk\":";
    nullableNumber(output_, ahciNumber(h.rate_risk));
    output_ << ",\"confidence_target\":";
    nullableNumber(output_, ahciNumber(h.rate_confidence_target));
    output_ << ",\"confidence\":";
    nullableNumber(output_, ahciNumber(h.rate_confidence));
    output_ << ",\"remaining_buffer_bytes\":";
    nullableNumber(output_, ahciNumber(h.remaining_buffer_bytes));
    output_ << ",\"time_to_fill\":";
    nullableNumber(output_, ahciNumber(h.time_to_fill));
    output_ << ",\"headroom_urgency\":";
    nullableNumber(output_, ahciNumber(h.headroom_urgency));
    output_ << ",\"feedforward\":";
    nullableNumber(output_, ahciNumber(h.feedforward_evidence));
    output_ << ",\"ahci_score\":";
    nullableNumber(output_, is_ahci ? std::optional<double>{telemetry.score} : std::nullopt);
    output_ << ",\"controller_probability\":";
    nullableNumber(output_, ahciNumber(h.controller_probability));
    output_ << ",\"effective_probability\":";
    nullableNumber(output_, is_ahci ? std::optional<double>{telemetry.probability} : std::nullopt);
    output_ << ",\"state\":";
    nullableString(output_, telemetry.algorithm != "RED"
        ? std::optional<std::string>{toString(telemetry.state)} : std::nullopt);
    output_ << ",\"hard_safety\":";
    nullableBool(output_, is_ahci ? std::optional<bool>{h.hard_safety} : std::nullopt);
    output_ << ",\"work_conserving_guard\":";
    nullableBool(output_, is_ahci ? std::optional<bool>{h.work_conserving_guard}
                                  : std::nullopt);

    output_ << ",\"queue_bytes\":" << raw.queue_end_bytes
            << ",\"queue_packets\":" << raw.queue_packets_end
            << ",\"queue_fraction\":" << queue_fraction
            << ",\"aqm_drops\":" << raw.aqm_drop_packets
            << ",\"overflow_drops\":" << raw.overflow_packets
            << ",\"ecn_marks\":" << raw.ecn_mark_packets;

    output_ << ",\"red_average_queue_bytes\":";
    nullableNumber(output_, telemetry.red ? std::optional<double>{telemetry.red->average_queue_bytes}
                                          : std::nullopt);
    output_ << ",\"red_min_threshold_bytes\":";
    nullableNumber(output_, telemetry.red ? std::optional<double>{telemetry.red->minimum_threshold_bytes}
                                          : std::nullopt);
    output_ << ",\"red_max_threshold_bytes\":";
    nullableNumber(output_, telemetry.red ? std::optional<double>{telemetry.red->maximum_threshold_bytes}
                                          : std::nullopt);
    output_ << ",\"red_max_probability\":";
    nullableNumber(output_, telemetry.red ? std::optional<double>{telemetry.red->maximum_probability}
                                          : std::nullopt);
    output_ << ",\"red_probability\":";
    nullableNumber(output_, telemetry.red ? std::optional<double>{telemetry.red->probability}
                                          : std::nullopt);

    output_ << ",\"codel_sojourn\":";
    nullableNumber(output_, telemetry.codel ? std::optional<double>{telemetry.codel->sojourn}
                                            : std::nullopt);
    output_ << ",\"codel_dropping\":";
    nullableBool(output_, telemetry.codel ? std::optional<bool>{telemetry.codel->dropping}
                                          : std::nullopt);
    output_ << ",\"codel_target\":";
    nullableNumber(output_, telemetry.codel ? std::optional<double>{telemetry.codel->target}
                                            : std::nullopt);
    output_ << ",\"codel_interval\":";
    nullableNumber(output_, telemetry.codel ? std::optional<double>{telemetry.codel->interval}
                                            : std::nullopt);
    output_ << ",\"codel_first_above_time\":";
    nullableNumber(output_, telemetry.codel ? std::optional<double>{telemetry.codel->first_above_time}
                                            : std::nullopt);
    output_ << ",\"codel_next_drop_time\":";
    nullableNumber(output_, telemetry.codel ? std::optional<double>{telemetry.codel->next_drop_time}
                                            : std::nullopt);
    output_ << ",\"codel_drop_count\":";
    nullableInteger(output_, telemetry.codel ? std::optional<std::uint64_t>{telemetry.codel->drop_count}
                                             : std::nullopt);
    output_ << ",\"codel_probability\":";
    nullableNumber(output_, std::nullopt);

    output_ << ",\"pie_queue_delay\":";
    nullableNumber(output_, telemetry.pie ? std::optional<double>{telemetry.pie->queue_delay}
                                          : std::nullopt);
    output_ << ",\"pie_previous_delay\":";
    nullableNumber(output_, telemetry.pie ? std::optional<double>{telemetry.pie->previous_delay}
                                          : std::nullopt);
    output_ << ",\"pie_probability\":";
    nullableNumber(output_, telemetry.pie ? std::optional<double>{telemetry.pie->probability}
                                          : std::nullopt);
    output_ << ",\"pie_target_delay\":";
    nullableNumber(output_, telemetry.pie ? std::optional<double>{telemetry.pie->target_delay}
                                          : std::nullopt);
    output_ << ",\"pie_updated\":";
    nullableBool(output_, telemetry.pie ? std::optional<bool>{telemetry.pie->updated}
                                        : std::nullopt);
    output_ << ",\"pie_state\":";
    nullableString(output_, telemetry.pie
        ? std::optional<std::string>{toString(telemetry.pie->state)} : std::nullopt);
    output_ << "}\n";
    if (!output_) {
        throw std::runtime_error("unable to write JSON event stream");
    }
}

void JsonEventStream::packetDecision(const PacketTrace& trace) {
    output_ << "{\"event_type\":\"packet_decision\",\"schema_version\":1"
            << ",\"simulation_time\":" << trace.time
            << ",\"scenario\":" << quoted(trace.scenario)
            << ",\"algorithm\":" << quoted(trace.algorithm)
            << ",\"packet_id\":" << trace.packet_id
            << ",\"action\":" << quoted(toString(trace.action))
            << ",\"probability\":" << trace.probability
            << ",\"random_draw\":";
    numberOrNull(output_, trace.random_draw);
    output_ << ",\"queue_bytes_before\":" << trace.queue_bytes_before
            << ",\"decision_point\":" << quoted(trace.decision_point)
            << ",\"packet_size_bytes\":" << trace.packet_size_bytes
            << ",\"packet_created_at\":" << trace.packet_created_at
            << "}\n";
    if (!output_) {
        throw std::runtime_error("unable to write JSON event stream");
    }
}

void JsonEventStream::simulationEnd(const SummaryMetrics& summary,
                                    Seconds simulation_time) {
    output_ << "{\"event_type\":\"simulation_end\",\"schema_version\":1"
            << ",\"simulation_time\":" << simulation_time
            << ",\"scenario\":" << quoted(summary.scenario)
            << ",\"algorithm\":" << quoted(summary.algorithm)
            << ",\"offered_packets\":" << summary.offered_packets
            << ",\"transmitted_packets\":" << summary.transmitted_packets
            << ",\"throughput_mbps\":" << summary.throughput_mbps
            << ",\"packet_loss_rate\":" << summary.packet_loss_rate
            << ",\"average_rtt_ms\":" << summary.average_rtt_ms
            << ",\"p95_rtt_ms\":" << summary.p95_rtt_ms
            << ",\"average_queue_occupancy\":" << summary.average_queue_occupancy
            << ",\"maximum_queue_occupancy\":" << summary.maximum_queue_occupancy
            << ",\"link_utilization\":" << summary.link_utilization
            << ",\"aqm_drops\":" << summary.aqm_drops
            << ",\"overflow_drops\":" << summary.overflow_drops
            << ",\"ecn_marks\":" << summary.ecn_marks
            << "}\n";
    if (!output_) {
        throw std::runtime_error("unable to write JSON event stream");
    }
}

} // namespace ahci
