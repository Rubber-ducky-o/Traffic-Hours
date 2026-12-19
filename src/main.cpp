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
#include "benchmark.h"




int main(int argc,char * argv[]){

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

    if (argc > 1 && std::string(argv[1]) == "--benchmark")
    {
      runRoutingBenchmark(graph);
      return 0;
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