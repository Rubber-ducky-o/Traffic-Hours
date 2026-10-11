#include <iostream>
#include <vector>
#include <ctime>
#include "parser.h"
#include "osm_parser.h"
#include "algorithm.h"
#include "traffic_modifier.h"


int main(){

    std::vector<Station> stations = loadStation("data/d07_text_meta_2026_08_25.txt");

    std::cout << "Station loaded: " << stations.size() << '\n';

    std::vector<TrafficObservation> observations = loadTraffic("data/d07_text_station_5min_2026_10_02.txt");

    std::cout << "Traffic observations loaded: " <<observations.size() <<'\n';

    HistoricalData historical = buildHistoricalData(observations);

    Graph graph;

    readOSM("sample_osm/norwalk_expanded.osm",graph);

    std::cout << "Graph contains " << graph.size() <<" vertices\n";

    std::string timestamp = "10/02/2026 00:00:00";

    applyHistoricalTraffic(graph,stations,historical,timestamp);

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

    if (target != nullptr)
    {
        double original_time = target->travel_time;

        auto begin = graph[0].getcoords();
        auto end = graph[77310].getcoords();

        ClosureData test_closure("I-5", begin.first,begin.second,end.first,end.second,"South",{1,2},4,0LL,4102444800LL);

        std::vector<ClosureData> test_closures = {test_closure};

        long long test_epoch = static_cast<long long>(std::time(nullptr));

        applyActiveClosures(graph,test_closures,test_epoch);

        std::cout << "Original time: " << original_time << '\n';
        std::cout << "After closure: " << target->travel_time <<'\n';

        Pathway result = a_star(graph,0,77310);

        std::cout << "A* travel time: "<< result.travel_time<<'\n';
        target->travel_time = original_time;
    }

    std::cout << "OSM graph loaded successfully\n";

    //if (test_edge != nullptr)
    //{
      //  double original_time = test_edge->travel_time;

        //ClosureData test_closure("I-5",0.0,0.0,0.0,0.0,"North",{1,2,3,4},4,0LL,0LL);

//        std::vector<int> closure_path = {1395,2021};

  //      test_closure.lanes_closed = {1,2,3,4};

//        applyClosure(graph,closure_path,test_closure);

//        std::cout << "\nFULL CLOSURE TEST\n";
 //       std::cout << "Edge travel time: "
   //             <<test_edge->travel_time << '\n';

    //    Pathway full_result = a_star(graph,1395,2021);

    //    std::cout << "A* travel time: "<< full_result.travel_time << '\n';

    //    test_edge->travel_time = original_time;

    //    test_closure.lanes_closed = {1,2};

    //    applyClosure(graph,closure_path,test_closure);

    //    std::cout << "\nPARTIAL CLOSURE TEST\n";
    //    std::cout << "Original time: "
    //            <<original_time << '\n';
    //    std::cout << "Adjusted time: "<<test_edge->travel_time << '\n';

    //    Pathway partial_result = a_star(graph,1395,2021);

//        std::cout << "A* travel time: "<< partial_result.travel_time << '\n';

//        test_edge->travel_time = original_time;


  //  }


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