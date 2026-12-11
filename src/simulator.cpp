#include "ahci/simulator.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace ahci {

namespace {

constexpr double kTimeEpsilon = 1e-12;

std::uint64_t stableHash(const std::string& value) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char byte : value) {
        hash ^= static_cast<std::uint64_t>(byte);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::uint64_t algorithmSeed(std::uint64_t base,
                            const std::string& scenario,
                            const std::string& algorithm) {
    return base ^ stableHash(scenario + ":" + algorithm);
}

bool sameTime(Seconds lhs, Seconds rhs) {
    return std::abs(lhs - rhs) <= kTimeEpsilon;
}

} // namespace

Router::Router(const SimulationConfig& config,
               const Scenario& scenario,
               std::unique_ptr<IAqmAlgorithm> algorithm,
               JsonEventStream* event_stream)
    : config_(config),
      scenario_(scenario),
      algorithm_(std::move(algorithm)),
      queue_(config.queue_capacity_bytes),
      collector_(0.0, 0, false),
      recorder_(config.output_directory,
                scenario.name,
                algorithm_->name(),
                scenario.duration,
                config.linkBytesPerSecond(),
                config.queue_capacity_bytes,
                config.packet_trace_enabled),
      event_stream_(event_stream),
      next_control_tick_(config.ahci.control_interval) {
    if (!(scenario_.duration > 0.0) || !(config_.linkBytesPerSecond() > 0.0)) {
        throw std::invalid_argument("invalid router simulation configuration");
    }
}

QueueSnapshot Router::snapshot() const {
    return QueueSnapshot{queue_.bytes(), queue_.capacityBytes(), queue_.size(),
                         config_.linkBytesPerSecond()};
}

bool Router::backlogged() const noexcept {
    return !queue_.empty() || packet_in_service_.has_value();
}

void Router::observeState(Seconds now) {
    collector_.observeState(now, queue_.bytes(), backlogged());
    recorder_.observeQueue(now, queue_.bytes());
}

void Router::recordDecision(const Packet& packet,
                            const AQMDecision& decision,
                            Seconds now,
                            std::uint64_t queue_bytes_before,
                            const std::string& decision_point) {
    const PacketTrace trace{
        scenario_.name, algorithm_->name(), packet.id, now, decision.action,
        decision.probability, decision.random_draw, queue_bytes_before,
        decision_point, packet.size_bytes, packet.created_at
    };
    recorder_.onDecision(trace);
    if (event_stream_ != nullptr) {
        event_stream_->packetDecision(trace);
    }
}

void Router::startServiceIfPossible(Seconds now) {
    while (!packet_in_service_.has_value() && !queue_.empty()) {
        observeState(now);
        Packet& candidate = queue_.front();
        const Seconds sojourn = std::max(0.0, now - candidate.enqueue_time);
        AQMDecision decision = algorithm_->onDequeue(candidate, snapshot(), sojourn, now);
        const std::uint64_t bytes_before = queue_.bytes();

        if (decision.action == PacketAction::DropAqm) {
            Packet dropped = queue_.popFront();
            collector_.onAqmDrop();
            recordDecision(dropped, decision, now, bytes_before, "dequeue");
            observeState(now);
            continue;
        }

        Packet outgoing = queue_.popFront();
        if (decision.action == PacketAction::MarkEcn) {
            outgoing.marked = true;
            collector_.onEcnMark();
            recordDecision(outgoing, decision, now, bytes_before, "dequeue");
        }
        algorithm_->onSuccessfulDequeue(outgoing, sojourn, now);
        packet_in_service_ = std::move(outgoing);
        service_completion_time_ = now +
            static_cast<double>(packet_in_service_->size_bytes) / config_.linkBytesPerSecond();
        recorder_.addLinkBusyTime(std::max(
            0.0, std::min(service_completion_time_, scenario_.duration) - now));
        observeState(now);
    }
}

void Router::completeService(Seconds now) {
    if (!packet_in_service_.has_value()) {
        throw std::logic_error("service completion without a packet");
    }
    observeState(now);
    Packet packet = std::move(*packet_in_service_);
    packet_in_service_.reset();
    service_completion_time_ = std::numeric_limits<double>::infinity();
    collector_.onService(packet.size_bytes);
    const Seconds synthetic_rtt = 2.0 * config_.one_way_propagation_delay +
                                  (now - packet.created_at);
    recorder_.onTransmit(packet, now, synthetic_rtt);
    observeState(now);
    startServiceIfPossible(now);
}

void Router::processArrival(Packet packet, Seconds now) {
    observeState(now);
    recorder_.onOfferedPacket();
    collector_.onArrival(packet.size_bytes);
    const std::uint64_t bytes_before = queue_.bytes();

    if (!queue_.canFit(packet.size_bytes)) {
        collector_.onOverflow();
        const AQMDecision overflow{PacketAction::DropOverflow, 1.0,
                                   std::numeric_limits<double>::quiet_NaN()};
        recordDecision(packet, overflow, now, bytes_before, "arrival");
        observeState(now);
        return;
    }

    AQMDecision decision = algorithm_->onArrival(packet, snapshot(), now);
    if (decision.action == PacketAction::DropAqm) {
        collector_.onAqmDrop();
        recordDecision(packet, decision, now, bytes_before, "arrival");
        observeState(now);
        return;
    }
    if (decision.action == PacketAction::MarkEcn) {
        packet.marked = true;
        collector_.onEcnMark();
        recordDecision(packet, decision, now, bytes_before, "arrival");
    } else {
        recordDecision(packet, decision, now, bytes_before, "arrival");
    }

    packet.enqueue_time = now;
    if (!queue_.enqueue(std::move(packet))) {
        throw std::logic_error("queue capacity changed between check and enqueue");
    }
    observeState(now);
    startServiceIfPossible(now);
}

void Router::processControlTick(Seconds now) {
    observeState(now);
    const RawIntervalMetrics raw = collector_.closeInterval(
        now, queue_.bytes(), queue_.size(), backlogged());
    const AlgorithmIntervalTelemetry telemetry = algorithm_->onInterval(raw, snapshot(), now);
    recorder_.onInterval(raw, telemetry);
    if (event_stream_ != nullptr) {
        event_stream_->intervalUpdate(
            scenario_.name, raw, telemetry, config_.queue_capacity_bytes);
    }
}

SummaryMetrics Router::run(const std::vector<Packet>& offered_packets) {
    if (event_stream_ != nullptr) {
        event_stream_->simulationStart(
            config_, scenario_, algorithm_->name(), offered_packets.size());
    }
    std::size_t arrival_index = 0;
    const Seconds infinity = std::numeric_limits<double>::infinity();

    while (true) {
        const Seconds next_arrival = arrival_index < offered_packets.size()
            ? offered_packets[arrival_index].created_at
            : infinity;
        const Seconds next_departure = service_completion_time_;
        const Seconds next_tick = next_control_tick_ <= scenario_.duration + kTimeEpsilon
            ? next_control_tick_
            : infinity;
        const Seconds next_event = std::min({next_arrival, next_departure, next_tick,
                                             scenario_.duration});

        if (next_event > scenario_.duration + kTimeEpsilon) {
            break;
        }

        // Deterministic tie order: completed service, control tick, then arrivals.
        if (sameTime(next_departure, next_event) && next_departure <= scenario_.duration) {
            completeService(next_departure);
        }
        if (sameTime(next_tick, next_event) &&
            next_tick <= scenario_.duration + kTimeEpsilon) {
            processControlTick(std::min(next_tick, scenario_.duration));
            next_control_tick_ += config_.ahci.control_interval;
        }
        while (arrival_index < offered_packets.size() &&
               sameTime(offered_packets[arrival_index].created_at, next_event) &&
               offered_packets[arrival_index].created_at <= scenario_.duration) {
            processArrival(offered_packets[arrival_index], next_event);
            ++arrival_index;
        }

        if (sameTime(next_event, scenario_.duration)) {
            break;
        }
    }

    observeState(scenario_.duration);
    SummaryMetrics summary = recorder_.finalize();
    if (event_stream_ != nullptr) {
        event_stream_->simulationEnd(summary, scenario_.duration);
    }
    return summary;
}

Simulator::Simulator(SimulationConfig config) : config_(std::move(config)) {}

std::vector<SummaryMetrics> Simulator::run(const std::vector<std::string>& scenario_names,
                                           const std::vector<std::string>& algorithm_names) {
    std::vector<SummaryMetrics> summaries;
    std::filesystem::create_directories(config_.output_directory);
    std::unique_ptr<std::ofstream> event_file;
    std::unique_ptr<JsonEventStream> event_stream;
    if (config_.json_stream_enabled) {
        if (config_.json_stream_path == "-") {
            event_stream = std::make_unique<JsonEventStream>(std::cout);
        } else {
            const std::filesystem::path event_path(config_.json_stream_path);
            if (!event_path.parent_path().empty()) {
                std::filesystem::create_directories(event_path.parent_path());
            }
            event_file = std::make_unique<std::ofstream>(event_path);
            if (!*event_file) {
                throw std::runtime_error("unable to open JSON event stream");
            }
            event_stream = std::make_unique<JsonEventStream>(*event_file);
        }
    }
    {
        std::ofstream metadata(std::filesystem::path(config_.output_directory) / "run-config.csv");
        if (!metadata) {
            throw std::runtime_error("unable to open run configuration CSV");
        }
        metadata << std::setprecision(12)
                 << "parameter,value\n"
                 << "seed," << config_.seed << '\n'
                 << "duration_s," << config_.duration << '\n'
                 << "queue_capacity_bytes," << config_.queue_capacity_bytes << '\n'
                 << "link_bandwidth_mbps," << config_.link_bandwidth_mbps << '\n'
                 << "one_way_propagation_delay_s," << config_.one_way_propagation_delay << '\n'
                 << "traffic_intensity," << config_.traffic_intensity << '\n'
                 << "packet_size_bytes," << config_.packet_size_bytes << '\n'
                 << "control_interval_s," << config_.ahci.control_interval << '\n'
                 << "target_delay_s," << config_.ahci.target_delay << '\n'
                 << "severe_delay_s," << config_.ahci.severe_delay << '\n'
                 << "gain_proportional," << config_.ahci.gain_proportional << '\n'
                 << "gain_integral," << config_.ahci.gain_integral << '\n'
                 << "gain_feedforward," << config_.ahci.gain_feedforward << '\n'
                 << "probability_max," << config_.ahci.probability_max << '\n'
                 << "feedforward_cap," << config_.ahci.feedforward_cap << '\n'
                 << "ecn_enabled," << (config_.ecn_enabled ? 1 : 0) << '\n';
    }

    for (const std::string& scenario_name : scenario_names) {
        Scenario scenario = TrafficGenerator::makeScenario(config_, scenario_name);
        TrafficGenerator generator(config_.seed);
        const std::vector<Packet> offered = generator.generate(
            scenario, config_.packet_size_bytes, true);

        for (const std::string& algorithm_name : algorithm_names) {
            const std::uint64_t seed = algorithmSeed(config_.seed, scenario_name, algorithm_name);
            auto algorithm = makeAlgorithm(algorithm_name, config_, seed);
            Router router(config_, scenario, std::move(algorithm), event_stream.get());
            summaries.push_back(router.run(offered));
        }
    }
    MetricsRecorder::writeSummaryCsv(config_.output_directory, summaries);
    return summaries;
}

} // namespace ahci
