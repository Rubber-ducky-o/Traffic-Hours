#include "benchmark.h"
#include "algorithm.h"

#include <iostream>
#include <vector>
#include <chrono>
#include <cmath>
#include <limits>
#include <queue>
#include <random>
#include <utility>
#include <algorithm>

struct Dijkstrabenchmark
{
  double travel_time;
  int vertices_explored;
};

Dijkstrabenchmark benchmark(const Graph& graph, int start,int goal)
{
  const double INF = std::numeric_limits<double>::infinity();

  std::vector<double> dist(graph.size(),INF);

  using QueueEntry = std::pair<double, int>;

  std::priority_queue<QueueEntry,std::vector<QueueEntry>,std::greater<QueueEntry>> pq;

  dist[start] = 0.0;
  pq.push({0.0,start});

  int explored = 0;

  while(!pq.empty())
  {
    auto [cost,current] = pq.top();
    pq.pop();

    if (cost > dist[current]) continue;

    ++explored;

    if (current == goal) return {cost,explored};

    for (const Edge& edge : graph.getNeighbors(current))
    {
      if (!std::isfinite(edge.travel_time) || edge.travel_time < 0) continue;

      double new_cost = cost + edge.travel_time;

      if (new_cost < dist[edge.destination])
      {
        dist[edge.destination] = new_cost;
        pq.push({new_cost,edge.destination});

      }
    }
  }
  return {INF,explored};

}

void runRoutingBenchmark(const Graph& graph)
{
    if (graph.size() < 2)
    {
        std::cerr << "Graph too small for benchmarking.\n";
        return;
    }


    std::cout << "\n =================== ROUTING BENCHMARK ====================\n";

    constexpr int TARGET_ROUTES = 100;
    constexpr int MAX_ATTEMPTS = 1000;

    std::mt19937 rng(42);
    std::uniform_int_distribution<int> random_vertex(0,graph.size() -1);

    std::vector<double> astar_times;
    std::vector<double> dijkstra_times;
    std::vector<int> dijkstra_explored;
    std::vector<int> astar_explored;

    int mismatches = 0;
    int unreachable = 0;
    int attempts = 0;

    while (static_cast<int>(astar_times.size()) < TARGET_ROUTES && attempts < MAX_ATTEMPTS)
    {
        ++attempts;

        int start = random_vertex(rng);
        int goal = random_vertex(rng);

        if (start == goal) continue;

        auto a_start = std::chrono::steady_clock::now();
        int a_explored = 0;
        Pathway astar_result = a_star(graph,start,goal,&a_explored);

        auto a_end = std::chrono::steady_clock::now();

        auto d_start = std::chrono::steady_clock::now();
        Dijkstrabenchmark dijkstra_result = benchmark(graph,start,goal);
        auto d_end = std::chrono::steady_clock::now();


        if (!std::isfinite(dijkstra_result.travel_time))
        {
        ++unreachable;
        continue;
        }
        double a_cost = astar_result.travel_time;
        double d_cost = dijkstra_result.travel_time;
        bool valid_astar_path = !astar_result.path.empty() && astar_result.path.front() == start && astar_result.path.back() == goal;

        if (!valid_astar_path ||
                !std::isfinite(a_cost) ||
                std::abs(a_cost - d_cost) >
                    1e-5 * std::max(1.0, std::abs(d_cost)))
            {
                ++mismatches;
                continue;
            }

        double a_ms =std::chrono::duration<double, std::milli>(a_end - a_start).count();

        double d_ms = std::chrono::duration<double, std::milli>(d_end - d_start).count();

        astar_times.push_back(a_ms);
        dijkstra_times.push_back(d_ms);
        dijkstra_explored.push_back(dijkstra_result.vertices_explored);
        astar_explored.push_back(a_explored);
        }

        auto average = [](const auto& values)
        {
            double sum = 0.0;
            for (auto value : values)
                sum += value;
            return sum / values.size();
        };

        auto median = [](std::vector<double> values)
        {
            std::sort(values.begin(), values.end());

            size_t n = values.size();
            if (n % 2 == 1)
                return values[n / 2];

            return (values[n / 2 - 1] + values[n / 2]) / 2.0;
        };

        std::cout << "Attempts: " << attempts << '\n';
        std::cout << "Unreachable pairs: " << unreachable << '\n';
        std::cout << "Route-cost mismatches: " << mismatches << '\n';
        std::cout << "Successful benchmark routes: "
                << astar_times.size() << '\n';

        if (!astar_times.empty())
        {
            std::cout << "A* average query: "
                    << average(astar_times) << " ms\n";

            std::cout << "Dijkstra average query: "
                    << average(dijkstra_times) << " ms\n";

            std::cout << "A* median query: "
                    << median(astar_times) << " ms\n";

            std::cout << "Dijkstra median query: "
                    << median(dijkstra_times) << " ms\n";

            std::cout << "Dijkstra average vertices explored: "
                    << average(dijkstra_explored) << '\n';

            std::cout << "A* average vertices explored: "<< average(astar_explored) << '\n';

        }
    std::cout << "===========================================================\n";

}