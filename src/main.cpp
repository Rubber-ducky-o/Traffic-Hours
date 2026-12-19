#include <iostream>
#include <vector>
#include <ctime>
#include <chrono>
#include <cmath>
#include <limits>
#include <queue>
#include <random>
#include <utility>
#include <filesystem>
#include <algorithm>

#include "parser.h"
#include "osm_parser.h"
#include "algorithm.h"
#include "traffic_modifier.h"
#include "graph_cache.h"
#include "route_utils.h"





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



int main(){

    std::vector<Station> stations = loadStation("data/d07_text_meta_2026_08_25.txt");

    std::cout << "Station loaded: " << stations.size() << '\n';

    std::vector<TrafficObservation> observations = loadTraffic("data/d07_text_station_5min_2026_10_02.txt");

    std::cout << "Traffic observations loaded: " <<observations.size() <<'\n';

    HistoricalData historical = buildHistoricalData(observations);

    Graph graph;

    std::filesystem::create_directories("cache");

    auto graph_start = std::chrono::steady_clock::now();

    const std::string cach_file = "cache/norwalk_graph.bin";

    if (loadGraphCache(cach_file,graph))
    {
      std::cout << "Loaded graph from cache\n";
    }
    else
    {
      std::cout << "Building graph from OSM . . .\n";
      readOSM("sample_osm/norwalk_expanded.osm",graph);
      if (!saveGraphCache(cach_file,graph))
      {
        std::cerr << "Warning : failed to save graph cache\n";
      }
      else
      {
        std::cout << "Graph cache save\n";
      }

    }
    size_t edge_count = 0;
    for (int i =0; i <graph.size(); ++i)
    {
      edge_count += graph.getNeighbors(i).size();
    }
    std::cout <<"TOTAL DIRECTED EDGES: " <<edge_count << '\n';

    auto graph_end = std::chrono::steady_clock::now();
    std::cout << "GRAPH LOADING TIME: " << std::chrono::duration<double>(graph_end - graph_start).count() << " seconds\n";

    std::cout << "Graph contains " << graph.size() <<" vertices\n";

    std::string timestamp = "10/02/2026 00:00:00";
    auto traffic_start = std::chrono::steady_clock::now();

    auto mappings = buildStationMappings(graph,stations);

    applyHistoricalTrafficCached(graph,mappings,historical,timestamp);

    auto traffic_end = std::chrono::steady_clock::now();

    std::cout << "Historical traffic processing time: "<< std::chrono::duration<double>(traffic_end - traffic_start).count() << " seconds\n";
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
    bool found = false;

    for (int source =0; source < graph.size() && !found; ++ source)
    {
        for (const Edge& edge : graph.getNeighbors(source))
        {
            if (edge.road_ref == "I 5")
            {
                auto begin = graph[source].getcoords();
                auto end = graph[edge.destination].getcoords();

                std::cout << "\nTEST I-5 EDGE\n";

                std::cout << "Source: " << source
                        << " | Coordinates: "<< begin.first
                        << ", " << begin.second << '\n';

                std::cout << "Destination: "<< edge.destination
                        << " | Coordinates: "<< end.first
                        << ", " <<end.second << '\n';

                std::cout << "Travel time: " << edge.travel_time << '\n';

                found = true;
                break;
            }
        }
    }

std::cout << "\nSEARCHING FOR SR-91 EDGE\n";
bool found_91 = false;

for (int source = 0;source < graph.size() && !found_91; ++source)
{
  for (const Edge& edge : graph.getNeighbors(source))
  {
    if (normalizeRoute(edge.road_ref) != "91") continue;

    auto begin = graph[source].getcoords();
    auto end = graph[edge.destination].getcoords();

    std::cout << "SR-91 EDGE\n";
    std::cout << "Source: " <<source
          << " | " << begin.first
          << ", " << begin.second << '\n';

    std::cout << "Destination: " << edge.destination
          << " | " << end.first
          << ", " << end.second << '\n';


    std::cout << "Travel time: " << edge.travel_time << '\n';

    found_91 = true;
    break;
  }
}

if (!found_91) std::cout << "No SR-91 edges found.\n";

std::cout << "\nSR-91 COMPONENT DIRECTIO TEST\n";

auto components_91 = analyzeRoadComponents(graph,"SR-91");

for (const auto& component : components_91)
{
  bool contains_source = false;
  bool contains_destination = false;

  for (int vertex : component.vertices)
  {
    if (vertex == 10) contains_source = true;
    if (vertex == 98) contains_destination = true;

    std::cout << "\nSR-91 COMPONENT SUMMARY\n";
    int east_count = 0;
    int west_count = 0;
    int unknown_count = 0;

    for (const auto& component : components_91)
    {
      if (component.direction == "East") ++east_count;
      else if (component.direction == "West") ++west_count;
      else
        ++unknown_count;
    }

    std::cout << "Eastbound components: " << east_count << '\n';
    std::cout << "Westbound components: " << west_count << '\n';
    std::cout << "Unknown components: " << unknown_count << '\n';

  }

  if (contains_source && contains_destination)
  {
    std::cout << "SR-91 segment 10 -> 98\n";
    std::cout << "Official direction: " << component.direction << '\n';
    std::cout << "Component vertices: " << component.vertices.size() << '\n';

    break;
  }

}


   // Edge* test_edge = graph.getEdge(1395,2021);

    //if (test_edge != nullptr)
    //{
    //    std::cout << "\nHISTORICAL TRAFFIC EDGE TEST\n";
      //  std::cout << "Edge: 1395 -> 2021\n";
        //std::cout << "Base travel time: "
        //    <<test_edge->base_travel_time << " minutes\n";
        //std::cout << "Historical travel time: "
          //  << test_edge->travel_time << " minutes\n";

        //auto test_route = a_star(graph,1395,2021);

        //std::cout << "A* travel time: "<< test_route.travel_time << " minutes\n";
        //std::cout << "A* path: ";

        //for (int vertex : test_route.path)
        //{
         //   std::cout << vertex << " ";
       // }
     //   std::cout << '\n';

   // }

    //Pathway long_route = a_star(graph,360,51);
    //std::cout << "\nMulti-Edge I-5 TEST\n";
    //std::cout << "Path: ";

    //for (int vertex : long_route.path)
    //{
      //  std::cout << vertex << " ";

    //}

    //double base_time = 0.0;
    //double historical_time = 0.0;

    //for (size_t i = 0;i + 1< long_route.path.size(); ++i)
    //{
      //  Edge* e = graph.getEdge(long_route.path[i],long_route.path[i+1]);

        //if (e != nullptr)
        //{
          //  base_time +=e->base_travel_time;
           // historical_time += e->travel_time;
        //}


    //}

   // std::cout << "\nBase travel time: "<<base_time << " minutes\n";

//    std::cout << "Historical travel time: " << historical_time << " minutes\n";

  //  std::cout << "A* reported time: "<< long_route.travel_time << " minutes\n";


    std::cout << "\nSYNTHETIC CLOSURE INTEGRATION TEST\n";

    Edge* target = graph.getEdge(0,77310);

    auto source_coords = graph[0].getcoords();
    auto destination_coords = graph[77310].getcoords();

    std::cout << "ACTUAL EDGE DIRECTION: "
        <<determinedirection(source_coords.first,source_coords.second,destination_coords.first,destination_coords.second)
        << '\n';

    if (target != nullptr)
    {
        double original_time = target->travel_time;

        auto begin = graph[0].getcoords();
        auto end = graph[77310].getcoords();
        constexpr double OFFSET = 0.00005;

        ClosureData test_closure("I-5", begin.first + OFFSET,begin.second+ OFFSET,end.first+ OFFSET,end.second+ OFFSET,"South",{1,2},4,0LL,4102444800LL);

        std::vector<ClosureData> test_closures = {test_closure};

        long long test_epoch = static_cast<long long>(std::time(nullptr));

        applyActiveClosures(graph,test_closures,test_epoch);

        std::cout << "Original time: " << original_time << '\n';
        std::cout << "After closure: " << target->travel_time <<'\n';

        Pathway result = a_star(graph,0,77310);

        std::cout << "A* travel time: "<< result.travel_time<<'\n';
        target->travel_time = original_time;

        std::cout << "\nDUPLICATE CLOSURE TEST\n";

        std::vector<ClosureData> duplicate_closures = {test_closure,test_closure};



        applyActiveClosures(graph,duplicate_closures,test_epoch);


        std::cout << "Original time: " << original_time << '\n';
        std::cout << "Expected time: " << original_time *2  << '\n';
        std::cout << "Actual time: " << target->travel_time << '\n';

        target->travel_time = original_time;

        std::cout << "\nOVERLAPPING CLOSURE TEST\n";

        ClosureData overlapping_closure = test_closure;

        overlapping_closure.lanes_closed = {2,3};

        std::vector<ClosureData> overlapping_closures = {test_closure,overlapping_closure};


        applyActiveClosures(graph,overlapping_closures,test_epoch);


        std::cout << "Original time: " << original_time << '\n';
        std::cout << "Expected time: " << original_time * 4 << '\n';
        std::cout << "Actual time: " << target->travel_time << '\n';

        target->travel_time = original_time;




        std::cout << "\nCOMBINED FULL CLOSURE TEST\n";

        ClosureData remaining_closure = test_closure;

        remaining_closure.lanes_closed = {3,4};


        std::vector<ClosureData> full_closures = {test_closure,remaining_closure};


        applyActiveClosures(graph,full_closures,test_epoch);

        std::cout << "Actual time: " << target->travel_time << '\n';

        std::cout << "Test passed: " << std::boolalpha << std::isinf(target->travel_time) << '\n';

        target->travel_time= original_time;


        std::cout << "\nREPEATED CLOSURE UPDATE TEST\n";

        applyActiveClosures(graph,{test_closure},test_epoch);
        double first_update = target->travel_time;

        applyActiveClosures(graph,{test_closure},test_epoch);
        double second_update = target->travel_time;

        std::cout << "First Update: " << first_update << '\n';
        std::cout << "Second Update: " << second_update << '\n';
        std::cout << "Test passed: " << (std::abs(first_update - original_time * 2.0) < 1e-9 && std::abs(first_update - second_update) < 1e-9) << '\n';



        std::cout << "\nExpired Closure TEST\n";

        applyActiveClosures(graph,{test_closure},test_closure.end_epoch +1);

        std::cout << "Expected time: " << original_time << '\n';
        std::cout << "Actual time: " << target->travel_time << '\n';
        std::cout << "Test passed: " << (std::abs(target->travel_time - original_time) < 1e-9) << '\n';

        std::cout << "\nPOINT CLOSURE TEST\n";

        ClosureData point_closure = test_closure;

        double mid_lat = (begin.first + end.first) /2.0;
        double mid_lon = (begin.second + end.second) / 2.0;

        point_closure.begin_lat = mid_lat;
        point_closure.begin_lon = mid_lon;

        point_closure.end_lat = mid_lat;
        point_closure.end_lon = mid_lon;

        applyActiveClosures(graph,{point_closure},test_epoch);

        std::cout << "Expected time: " << original_time * 2.0 << '\n';
        std::cout << "Actual time: "<<target->travel_time << '\n';
        std::cout << "Test passed: " << (std::abs(target->travel_time - original_time * 2.0) < 1e-9) << '\n';

        std::cout << "\nBOUNDARY CROSSING TEST\n";

        Graph boundary_graph;
        int a = boundary_graph.addVertex("A",33.9000,-118.0728);
        int b = boundary_graph.addVertex("B",33.9000,-118.0250);
        int c = boundary_graph.addVertex("C",33.9000,-117.9772);

        boundary_graph.addEdge(a,b,3.0,3.0,60,"Freeway","SR-91");
        boundary_graph.addEdge(b,c,3.0,3.0,60,"Freeway","SR-91");

        ClosureData boundary_closure("SR-91",33.9000,-118.1000,33.9000,-117.9500,"East",{1,2},4,0LL,4102444800LL);

        for (const auto& vertex : boundary_graph.getData())
        {
          auto coords = vertex.getcoords();

          std::cout << "Vertex: "<<vertex.id << " | Latitude: "<<coords.first
          << " | Longitude: "<< coords.second << '\n';

          for (const auto& edge : vertex.adj)
          {
            std::cout << "Edge: "<<vertex.id << " -> "<< edge.destination
            << " | Route: "<<edge.road_ref << '\n';
          }

        }


        auto boundary_components = analyzeRoadComponents(boundary_graph,"SR-91");

        std::cout << "Components found: "<<boundary_components.size() << '\n';

        for (const auto& component : boundary_components)
        {
          std::cout << "Route: " << component.road_ref << " | Direction: " << component.direction << " | Vertices: " << component.vertices.size() << '\n';
        }

        std::cout << "Direct start snap: " << findNearbyVertexRouteDirection(boundary_graph,33.9000,-118.0728,MAX_SNAP_DISTANCE,"SR-91","East") << '\n';
        std::cout << "Direct end snap: " << findNearbyVertexRouteDirection(boundary_graph,33.9000,-117.9772,MAX_SNAP_DISTANCE,"SR-91","East") << '\n';



        applyActiveClosures(boundary_graph,{boundary_closure},test_epoch);

        double ab = boundary_graph.getEdge(a,b)->travel_time;
        double bc = boundary_graph.getEdge(b,c)->travel_time;
        std::cout << "A -> B: "<< ab << '\n';
        std::cout << "B -> C: "<< bc << '\n';

        std::cout << "Test passed: " << (std::abs(ab - 6.0) < 1e-9 && std::abs(bc - 6.0) < 1e-9) << '\n';


        std::cout << "\nUNSUPPORTED ROUTE TEST\n";
        ClosureData unsupported_closure = boundary_closure;
        unsupported_closure.route = "I-605";

        applyActiveClosures(boundary_graph,{unsupported_closure},test_epoch);

        std::cout << "Test passed: "<< (std::abs(boundary_graph.getEdge(a,b)->travel_time - 3.0) < 1e-9 && std::abs(boundary_graph.getEdge(b,c)->travel_time - 3.0) < 1e-9) << '\n';

    }

    std::cout << "OSM graph loaded successfully\n";

    std::cout << "\nI-605 COMPONENT TEST\n";

    auto components605 = analyzeRoadComponents(graph,"I-605");

    std::cout << "Components found: "<< components605.size() << '\n';

    for (const auto& component : components605)
    {
      std::cout << "Route: "<<component.road_ref << " | Direction: "<< component.direction
      << " | Vertices: " << component.vertices.size() << '\n';
    }



    double start_lat = 33.8801;
    double start_lon = -118.021;

    double goal_lat = 33.8834;
    double goal_lon = -118.027;

    int start = findNearbyVertex(graph,start_lat,start_lon,MAX_SNAP_DISTANCE);

    int goal = findNearbyVertex(graph,goal_lat,goal_lon,MAX_SNAP_DISTANCE);

    if (start == -1 || goal ==  -1)
    {
        std::cerr << "Could not map start or goal onto graph.\n";
        return 1;
    }

    Pathway route = a_star(graph,start,goal);

    double total_distance = 0.0;

    for (size_t i =0; i+ 1 < route.path.size(); i++)
    {
        int src = route.path[i];
        int dest = route.path[i+1];
        Edge* edge = graph.getEdge(src,dest);

        if (edge !=nullptr)
        {
            total_distance += edge->distance;
        }

    }

    std::cout << "\nHistorical Traffic Route:\n";
    for(int vertex : route.path)
    {
        std::cout << vertex << " ";
    }

    std::cout << "\nTotal distance: "
            << total_distance
            << " miles\n";

    std::cout << "Travel time: "
            << route.travel_time
            << " minutes\n";


    std::vector<ClosureData> closures = grabbing_data();

    std::cout << "\nClosures received: "
            << closures.size()
            << '\n';

    for (size_t i =0; i < closures.size() && i < 5; ++i)
    {
        const auto& closure = closures[i];

        std::cout << "Closure " << i
                << " | Route: " << closure.route
                << " | Begin: " << closure.begin_lat
                << ", " << closure.begin_lon
                << " | End: " << closure.end_lat
                << ", " << closure.end_lon
                << '\n';
    }


    if (closures.empty())
    {
        std::cout << "No closure data recieved.\n";
        return 0;
    }

    long long departure_epoch = static_cast<long long>(std::time(nullptr));

    applyActiveClosures(graph,closures,departure_epoch);


    Pathway adjusted_route = a_star(graph,start,goal);

    total_distance = 0.0;

    for (size_t i =0; i+ 1 < adjusted_route.path.size(); i++)
    {
        int source = adjusted_route.path[i];
        int destination = adjusted_route.path[i+1];
        Edge * edge = graph.getEdge(source, destination);

        if (edge != nullptr)
        {
            total_distance += edge->distance;
        }
    }

    std::cout << "\nHistorical Traffic + Closures Route:\n";

    for (int vertex : adjusted_route.path)
    {
        std::cout << vertex << " ";
    }

    std::cout << "\nTotal distance: "
            << total_distance
            << " miles\n";

    std::cout << "Adjusted travel time: "
            << adjusted_route.travel_time
            << " minutes\n";

    return 0;
}