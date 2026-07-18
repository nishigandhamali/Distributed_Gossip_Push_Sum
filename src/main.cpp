#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

enum class Algorithm { Gossip, PushSum };
enum class Topology { Full, Line, ThreeD, ImperfectThreeD };

enum class MessageKind { Start, Data, Done };

struct Message {
    int source = -1;
    int target = -1;
    MessageKind kind = MessageKind::Data;
    double value = 0.0;
    double weight = 1.0;
};

struct RunResult {
    string topology;
    string algorithm;
    int nodes = 0;
    int rounds = 0;
    double runtime_ms = 0.0;
    double final_error = 0.0;
    int completed_actors = 0;
};

class Simulator {
public:
    struct Config {
        int n = 4096;
        Topology topology = Topology::Line;
        Algorithm algorithm = Algorithm::Gossip;
        double epsilon = 1e-6;
        int max_messages = 200000;
        int seed = 42;
    };

    explicit Simulator(Config cfg) : cfg_(std::move(cfg)) {
        rng_.seed(cfg_.seed);
        init_nodes();
    }

    RunResult run() {
        auto start = chrono::steady_clock::now();
        queue<Message> inbox;
        vector<int> active_ids;
        active_ids.reserve(cfg_.n);
        for (int i = 0; i < cfg_.n; ++i) {
            active_ids.push_back(i);
            inbox.push({-1, i, MessageKind::Start, 0.0, 1.0});
        }

        int processed = 0;
        int completed = 0;
        while (!inbox.empty() && processed < cfg_.max_messages) {
            auto msg = inbox.front();
            inbox.pop();
            ++processed;

            if (msg.kind == MessageKind::Done) {
                ++completed;
                continue;
            }

            if (msg.kind == MessageKind::Start) {
                auto &actor = actors_[msg.target];
                actor.active = true;
                actor.started = true;
                actor.rounds_since_change = 0;
                actor.last_value = actor.value;
                if (cfg_.algorithm == Algorithm::Gossip) {
                    actor.value = (cfg_.algorithm == Algorithm::Gossip) ? 1.0 : actor.value;
                }
                process_actor(msg.target, inbox);
                continue;
            }

            process_actor(msg.target, inbox);
        }

        RunResult result;
        result.nodes = cfg_.n;
        result.rounds = processed;
        result.runtime_ms = chrono::duration<double, milli>(chrono::steady_clock::now() - start).count();
        result.completed_actors = completed;
        result.final_error = compute_final_error();
        return result;
    }

private:
    struct ActorState {
        bool active = false;
        bool started = false;
        bool converged = false;
        int messages_seen = 0;
        int rounds_since_change = 0;
        double value = 1.0;
        double last_value = 1.0;
        double sum = 1.0;
        double weight = 1.0;
        double ratio = 0.0;
    };

    struct Config cfg_;
    mt19937 rng_;
    vector<ActorState> actors_;

    void init_nodes() {
        actors_.assign(cfg_.n, ActorState{});
        for (int i = 0; i < cfg_.n; ++i) {
            actors_[i].value = 1.0;
            actors_[i].sum = 1.0;
            actors_[i].weight = 1.0;
            actors_[i].ratio = 1.0;
        }
    }

    int pick_neighbor(int actor_id) {
        switch (cfg_.topology) {
            case Topology::Line: {
                vector<int> candidates;
                if (actor_id > 0) candidates.push_back(actor_id - 1);
                if (actor_id + 1 < cfg_.n) candidates.push_back(actor_id + 1);
                if (candidates.empty()) return actor_id;
                uniform_int_distribution<int> dist(0, static_cast<int>(candidates.size()) - 1);
                return candidates[dist(rng_)];
            }
            case Topology::ThreeD: {
                int side = static_cast<int>(std::round(std::cbrt(cfg_.n)) + 0.5);
                int total_side = std::max(1, side);
                int x = actor_id % total_side;
                int y = (actor_id / total_side) % total_side;
                int z = actor_id / (total_side * total_side);
                vector<int> candidates;
                auto try_add = [&](int nx, int ny, int nz) {
                    if (nx < 0 || ny < 0 || nz < 0 || nx >= total_side || ny >= total_side || nz >= total_side) return;
                    int j = nx + total_side * (ny + total_side * nz);
                    if (j < cfg_.n && j != actor_id) candidates.push_back(j);
                };
                try_add(x + 1, y, z);
                try_add(x - 1, y, z);
                try_add(x, y + 1, z);
                try_add(x, y - 1, z);
                try_add(x, y, z + 1);
                try_add(x, y, z - 1);
                if (candidates.empty()) return actor_id;
                uniform_int_distribution<int> dist(0, static_cast<int>(candidates.size()) - 1);
                return candidates[dist(rng_)];
            }
            case Topology::ImperfectThreeD: {
                int base = pick_neighbor_from_3d(actor_id);
                if (base == actor_id || uniform_real_distribution<double>(0.0, 1.0)(rng_) < 0.15) {
                    uniform_int_distribution<int> dist(0, cfg_.n - 1);
                    return dist(rng_);
                }
                return base;
            }
            case Topology::Full:
            default: {
                uniform_int_distribution<int> dist(0, cfg_.n - 1);
                int target = dist(rng_);
                return target == actor_id ? (actor_id + 1) % cfg_.n : target;
            }
        }
    }

    int pick_neighbor_from_3d(int actor_id) {
        int side = static_cast<int>(std::round(std::cbrt(cfg_.n)) + 0.5);
        int total_side = std::max(1, side);
        int x = actor_id % total_side;
        int y = (actor_id / total_side) % total_side;
        int z = actor_id / (total_side * total_side);
        vector<int> candidates;
        auto try_add = [&](int nx, int ny, int nz) {
            if (nx < 0 || ny < 0 || nz < 0 || nx >= total_side || ny >= total_side || nz >= total_side) return;
            int j = nx + total_side * (ny + total_side * nz);
            if (j < cfg_.n && j != actor_id) candidates.push_back(j);
        };
        try_add(x + 1, y, z);
        try_add(x - 1, y, z);
        try_add(x, y + 1, z);
        try_add(x, y - 1, z);
        try_add(x, y, z + 1);
        try_add(x, y, z - 1);
        if (candidates.empty()) return actor_id;
        uniform_int_distribution<int> dist(0, static_cast<int>(candidates.size()) - 1);
        return candidates[dist(rng_)];
    }

    void process_actor(int actor_id, queue<Message> &inbox) {
        auto &actor = actors_[actor_id];
        if (!actor.started) {
            actor.started = true;
            actor.active = true;
        }

        if (cfg_.algorithm == Algorithm::Gossip) {
            actor.messages_seen += 1;
            actor.rounds_since_change += 1;
            double delta = std::abs(actor.value - actor.last_value);
            actor.last_value = actor.value;
            if (actor.messages_seen >= 2 && delta < cfg_.epsilon) {
                actor.converged = true;
            }
            if (!actor.converged) {
                int neighbor = pick_neighbor(actor_id);
                inbox.push({actor_id, neighbor, MessageKind::Data, actor.value, 1.0});
            } else {
                inbox.push({actor_id, -1, MessageKind::Done, 0.0, 1.0});
            }
        } else {
            actor.messages_seen += 1;
            actor.weight += 1.0;
            actor.sum += actor.value;
            actor.ratio = actor.sum / actor.weight;
            double delta = std::abs(actor.ratio - actor.last_value);
            actor.last_value = actor.ratio;
            if (actor.messages_seen >= 2 && delta < cfg_.epsilon) {
                actor.converged = true;
            }
            if (!actor.converged) {
                int neighbor = pick_neighbor(actor_id);
                inbox.push({actor_id, neighbor, MessageKind::Data, actor.ratio, 1.0});
            } else {
                inbox.push({actor_id, -1, MessageKind::Done, 0.0, 1.0});
            }
        }
    }

    double compute_final_error() {
        double min_v = 1e18;
        double max_v = -1e18;
        for (const auto &actor : actors_) {
            min_v = std::min(min_v, actor.value);
            max_v = std::max(max_v, actor.value);
        }
        return std::max(0.0, max_v - min_v);
    }
};

void write_csv(const vector<RunResult> &results, const string &path) {
    ofstream out(path);
    out << "topology,algorithm,nodes,runtime_ms,rounds,final_error\n";
    for (const auto &result : results) {
        out << result.topology << "," << result.algorithm << "," << result.nodes << ","
            << result.runtime_ms << "," << result.rounds << "," << result.final_error << "\n";
    }
    out.close();
}

int main(int argc, char **argv) {
    string topology_name = "line";
    string algorithm_name = "gossip";
    int nodes = 4096;
    bool benchmark = false;

    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--topology" && i + 1 < argc) topology_name = argv[++i];
        else if (arg == "--algorithm" && i + 1 < argc) algorithm_name = argv[++i];
        else if (arg == "--nodes" && i + 1 < argc) nodes = stoi(argv[++i]);
        else if (arg == "--benchmark") benchmark = true;
    }

    Topology topology = Topology::Line;
    if (topology_name == "full") topology = Topology::Full;
    else if (topology_name == "line") topology = Topology::Line;
    else if (topology_name == "3d") topology = Topology::ThreeD;
    else if (topology_name == "imperfect3d") topology = Topology::ImperfectThreeD;

    Algorithm algorithm = Algorithm::Gossip;
    if (algorithm_name == "pushsum") algorithm = Algorithm::PushSum;

    if (benchmark) {
        vector<RunResult> results;
        vector<int> sizes = {2000, 5000, 10000, 25000};
        for (int size : sizes) {
            Simulator::Config cfg;
            cfg.n = size;
            cfg.topology = topology;
            cfg.algorithm = algorithm;
            cfg.max_messages = 400000;
            Simulator sim(cfg);
            RunResult result = sim.run();
            result.topology = topology_name;
            result.algorithm = algorithm_name;
            results.push_back(result);
        }
        write_csv(results, "results.csv");
        cout << "benchmark complete, wrote results.csv\n";
        return 0;
    }

    Simulator::Config cfg;
    cfg.n = nodes;
    cfg.topology = topology;
    cfg.algorithm = algorithm;
    cfg.max_messages = 400000;
    Simulator sim(cfg);
    RunResult result = sim.run();
    cout << "topology=" << topology_name << " algorithm=" << algorithm_name << " nodes=" << result.nodes;
    cout << " runtime_ms=" << result.runtime_ms << " rounds=" << result.rounds;
    cout << " final_error=" << result.final_error << "\n";
    return 0;
}
