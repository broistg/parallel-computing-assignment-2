#pragma once
// Heuristic h(v, t): estimate of the remaining cost from v to the target, possibly dynamic
// (depends on the arrival-time bucket) and uncertain (noisy / inflated).
//   noise_permille = 0, inflation_percent = 100  -> admissible and consistent ("exact mode")
//   noise_permille > 0       deterministic noise in [-noise, +noise] permille per (node, 15-min bucket, seed)
//   inflation_percent > 100  weighted A* inflation
// With noise or inflation active, h may overestimate: the search stays correct (nodes are reopened)
// but only "relaxed" (quality is measured against the golden file).  See docs/SPEC_1_objectives.md.

#include <algorithm>
#include <climits>

#include "graph.h"
#include "landmarks.h"

namespace astar {

enum class Objective { Time, Distance };

constexpr int64_t kNoiseBucketMs = 900000;  // noise changes every 15 min, independent of the speed profile

struct HeuristicConfig {
    int noise_permille = 0;
    int inflation_percent = 100;
    uint64_t noise_seed = 1;
    // Optional ALT landmark bound (landmarks.h), off by default: h = max(great-circle bound, landmark bound); noise and inflation
    // apply on top.  alt_time / alt_dist are used by the time / distance objective; alt_active = landmarks used per query.
    const Landmarks* alt_time = nullptr;
    const Landmarks* alt_dist = nullptr;
    int alt_active = 4;
    // alt_only (default, since 29 Nov): h = landmark bound alone (no great-circle bound, no trigonometry per call).  Still admissible and
    // consistent; it may be lower than the base bound where the landmarks are uninformative.  false = max(great-circle, landmark) (the
    // first version, 1.2-1.5x slower per call).  Ignored without alt_time / alt_dist.
    bool alt_only = true;
    bool is_exact() const { return noise_permille == 0 && inflation_percent <= 100; }
};

inline uint64_t mix_bits(uint64_t x) {  // 64-bit finalizer used as a cheap deterministic hash
    x ^= x >> 33; x *= 0xff51afd7ed558ccdULL;
    x ^= x >> 33; x *= 0xc4ceb9fe1a85ec53ULL;
    x ^= x >> 33;
    return x;
}

class Heuristic {
public:
    // source (optional) selects the alt_active landmarks with the best bound at the source; without it all landmarks are used.
    Heuristic(const Graph& graph, uint32_t target, Objective objective, HeuristicConfig config, uint32_t source = UINT32_MAX)
        : graph_(&graph), target_(target), objective_(objective), config_(config) {
        alt_ = objective == Objective::Time ? config.alt_time : config.alt_dist;
        if (!alt_) return;
        const int k = alt_->k;
        const int32_t* t = alt_->row(target);
        target_row_ = t;
        int order[64];
        const int usable = std::min(k, 64);
        for (int l = 0; l < usable; ++l) order[l] = l;
        int keep = usable;
        if (source != UINT32_MAX && config.alt_active > 0 && config.alt_active < usable) {
            const int32_t* s = alt_->row(source);
            int32_t score[64];
            for (int l = 0; l < usable; ++l) score[l] = std::max(t[2 * l] - s[2 * l], s[2 * l + 1] - t[2 * l + 1]);
            std::stable_sort(order, order + usable, [&](int a, int b) { return score[a] > score[b]; });
            keep = config.alt_active;
        }
        n_active_ = keep;
        for (int i = 0; i < keep; ++i) active_[i] = order[i];
    }

    // arrival_ms = absolute arrival time at `node` in ms (ignored for Objective::Distance)
    int64_t operator()(uint32_t node, int64_t arrival_ms) const {
        if (node == target_) return 0;
        int64_t estimate;
        if (alt_ && config_.alt_only) {
            estimate = alt_bound(node);
        } else {
            estimate = straight_line_dm(node);
            if (objective_ == Objective::Time) estimate = estimate * 360 / int64_t(graph_->max_speed_kmh);  // ms at top speed, free flow
            if (alt_) estimate = std::max(estimate, alt_bound(node));
        }
        if (config_.is_exact()) return estimate;
        estimate = estimate * config_.inflation_percent / 100;
        if (config_.noise_permille > 0) {
            uint64_t bucket = objective_ == Objective::Time ? uint64_t((arrival_ms % kDayMs) / kNoiseBucketMs) : 0;
            uint64_t hash = mix_bits((uint64_t(node) << 20) ^ (bucket << 48) ^ config_.noise_seed);
            int64_t noise = int64_t(hash % uint64_t(2 * config_.noise_permille + 1)) - config_.noise_permille;
            estimate = estimate * (1000 + noise) / 1000;
        }
        return estimate < 0 ? 0 : estimate;
    }

private:
    // Largest lower bound on d(node, target) over the active landmarks (static free-flow time or length; never negative).
    int64_t alt_bound(uint32_t node) const {
        const int32_t* v = alt_->row(node);
        const int32_t* t = target_row_;
        int32_t best = 0;
        for (int i = 0; i < n_active_; ++i) {
            const int l = active_[i];
            best = std::max(best, std::max(t[2 * l] - v[2 * l], v[2 * l + 1] - t[2 * l + 1]));
        }
        return best;
    }
    // floor of the great-circle distance in dm, with a small guard against rounding up
    int64_t straight_line_dm(uint32_t node) const { return int64_t(graph_->great_circle_m(node, target_) * 10.0 * (1.0 - 1e-9)); }

    const Graph* graph_;
    uint32_t target_;
    Objective objective_;
    HeuristicConfig config_;
    const Landmarks* alt_ = nullptr;
    const int32_t* target_row_ = nullptr;
    int n_active_ = 0;
    int active_[64];
};

}  // namespace astar
