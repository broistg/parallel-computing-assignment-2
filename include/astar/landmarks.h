#pragma once
// ALT landmarks (A*, Landmarks, Triangle inequality): exact static shortest distances to and from K landmark nodes.  For a node v
// and target t, every landmark L gives two lower bounds on d(v,t):  d(L,t) - d(L,v)  and  d(v,L) - d(t,L).
//
// The distances are STATIC: time uses the free-flow edge time, distance uses the edge length.  The time-dependent edge cost is
// ceil(free_ms * multiplier / 1000) with multiplier >= 1000 (docs/SPEC_1_objectives.md), so free-flow time never exceeds the real
// cost and the bound stays admissible and consistent; it does not use the time of day, so it is weaker in rush hour than a
// time-dependent bound would be.  Integers only: the tables are identical on every platform (hash printed by the benches).
//
// Layout is node-major, table[(node * k + l) * 2 + {0: d(L,node), 1: d(node,L)}], so the 2k values of a node share cache lines.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <new>
#include <cstdint>
#include <queue>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "graph.h"

namespace astar {

// 64-byte aligned storage for the table: with k = 4 / 8 a node row is 32 / 64 bytes and then never straddles two cache lines.
template <class T>
struct CacheAlignedAllocator {
    using value_type = T;
    CacheAlignedAllocator() = default;
    template <class U> CacheAlignedAllocator(const CacheAlignedAllocator<U>&) {}
    T* allocate(size_t count) {
        const size_t bytes = (count * sizeof(T) + 63) / 64 * 64;
        void* p = std::aligned_alloc(64, bytes ? bytes : 64);
        if (!p) throw std::bad_alloc();
        return static_cast<T*>(p);
    }
    void deallocate(T* p, size_t) { std::free(p); }
    template <class U> bool operator==(const CacheAlignedAllocator<U>&) const { return true; }
    template <class U> bool operator!=(const CacheAlignedAllocator<U>&) const { return false; }
};

struct Landmarks {
    int k = 0;
    bool time_objective = true;
    std::vector<uint32_t> landmark_node;
    std::vector<int32_t, CacheAlignedAllocator<int32_t>> table;
    uint64_t hash = 0;
    double build_ms = 0;

    const int32_t* row(uint32_t node) const { return table.data() + size_t(node) * 2 * size_t(k); }

    // threads = 0: one per landmark, at most the hardware threads.  The result does not depend on the thread count.
    static Landmarks build(const Graph& graph, bool time_objective, int k, int threads = 0) {
        const auto started = std::chrono::steady_clock::now();
        const uint32_t n = graph.num_nodes;
        if (k < 1) throw std::runtime_error("landmarks: k must be >= 1");
        const std::vector<uint32_t>& weight = time_objective ? graph.edge_free_flow_ms : graph.edge_length_dm;

        // Reverse CSR: the edges that END at v, as (source, edge index) pairs.
        std::vector<uint32_t> rfirst(n + 1, 0), rsource(graph.num_edges), redge(graph.num_edges);
        for (uint32_t e = 0; e < graph.num_edges; ++e) rfirst[graph.edge_target[e] + 1]++;
        for (uint32_t v = 0; v < n; ++v) rfirst[v + 1] += rfirst[v];
        {
            std::vector<uint32_t> fill(rfirst.begin(), rfirst.end() - 1);
            for (uint32_t u = 0; u < n; ++u)
                for (uint32_t e = graph.first_edge[u]; e < graph.first_edge[u + 1]; ++e) {
                    uint32_t slot = fill[graph.edge_target[e]]++;
                    rsource[slot] = u;
                    redge[slot] = e;
                }
        }

        // Forward Dijkstra over the CSR (reverse = false) or over the reverse CSR (reverse = true).
        auto dijkstra = [&](uint32_t source, bool reverse, std::vector<uint32_t>& dist) {
            const uint32_t kInf = 0xffffffffu;
            dist.assign(n, kInf);
            using Item = std::pair<uint32_t, uint32_t>;  // (distance, node)
            std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
            dist[source] = 0;
            queue.push({0, source});
            while (!queue.empty()) {
                Item top = queue.top();
                queue.pop();
                if (top.first != dist[top.second]) continue;
                const uint32_t u = top.second;
                const uint32_t begin = reverse ? rfirst[u] : graph.first_edge[u], end = reverse ? rfirst[u + 1] : graph.first_edge[u + 1];
                for (uint32_t i = begin; i < end; ++i) {
                    const uint32_t v = reverse ? rsource[i] : graph.edge_target[i];
                    const uint32_t w = weight[reverse ? redge[i] : i];
                    const uint32_t candidate = top.first + w;
                    if (candidate < dist[v]) { dist[v] = candidate; queue.push({candidate, v}); }
                }
            }
        };

        // Farthest-point selection (deterministic: ties go to the lowest node id; the start is node 0, no floating point involved).
        Landmarks result;
        result.k = k;
        result.time_objective = time_objective;
        std::vector<std::vector<uint32_t>> forward;
        std::vector<uint32_t> nearest_landmark(n, 0xffffffffu), dist;
        {
            dijkstra(0, false, dist);
            uint32_t first = 0;
            for (uint32_t v = 1; v < n; ++v) if (dist[v] > dist[first]) first = v;
            result.landmark_node.push_back(first);
        }
        for (int chosen = 0; chosen < k; ++chosen) {
            dijkstra(result.landmark_node.back(), false, dist);
            for (uint32_t v = 0; v < n; ++v) {
                if (dist[v] == 0xffffffffu) throw std::runtime_error("landmarks: the graph is not strongly connected");
                nearest_landmark[v] = std::min(nearest_landmark[v], dist[v]);
            }
            forward.push_back(dist);
            if (chosen + 1 == k) break;
            uint32_t next = 0;
            for (uint32_t v = 1; v < n; ++v) if (nearest_landmark[v] > nearest_landmark[next]) next = v;
            if (nearest_landmark[next] == 0) throw std::runtime_error("landmarks: fewer than k distinct nodes");
            result.landmark_node.push_back(next);
        }

        // Reverse distances d(v, L): independent per landmark, computed in parallel.
        std::vector<std::vector<uint32_t>> backward(k);
        int workers = threads > 0 ? threads : int(std::max(1u, std::min<unsigned>(unsigned(k), std::thread::hardware_concurrency())));
        workers = std::min(workers, k);
        std::vector<std::thread> pool;
        for (int w = 0; w < workers; ++w)
            pool.emplace_back([&, w] {
                for (int l = w; l < k; l += workers) dijkstra(result.landmark_node[l], true, backward[l]);
            });
        for (std::thread& t : pool) t.join();

        result.table.resize(size_t(n) * 2 * size_t(k));
        uint64_t hash = 1469598103934665603ULL;
        auto mix = [&hash](uint32_t value) { for (int b = 0; b < 4; ++b) { hash ^= (value >> (8 * b)) & 0xff; hash *= 1099511628211ULL; } };
        for (int l = 0; l < k; ++l) mix(result.landmark_node[l]);
        for (uint32_t v = 0; v < n; ++v)
            for (int l = 0; l < k; ++l) {
                if (backward[l][v] == 0xffffffffu || forward[l][v] > 0x3fffffffu || backward[l][v] > 0x3fffffffu)
                    throw std::runtime_error("landmarks: distance out of range");
                result.table[(size_t(v) * k + l) * 2] = int32_t(forward[l][v]);
                result.table[(size_t(v) * k + l) * 2 + 1] = int32_t(backward[l][v]);
                mix(forward[l][v]);
                mix(backward[l][v]);
            }
        result.hash = hash;
        result.build_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        return result;
    }
};

}  // namespace astar
