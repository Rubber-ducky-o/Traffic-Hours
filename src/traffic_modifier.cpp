#include "traffic_modifier.h"
#include "route_utils.h"
#include <iostream>
#include <cctype>
#include <fstream>
#include <sstream>
#include <limits>
#include <algorithm>
#include <cmath>
#include <utility>


void applyClosure(Graph& graph, const std::vector<int>& closure_path, const ClosureData& closure,std::unordered_map<Edge*,EdgeClosureInfo>& affected_edges,const std::vector<RoadComponent>& components)
{
    if (closure.total_existing_lanes <= 0) return;

    std::string target_route = normalizeRoute(closure.route);

    if (target_route.empty()) return;

    std::unordered_set<int> matching_vertices;

    for (const auto& component : components)
    {
        if (component.direction == closure.direction && normalizeRoute(component.road_ref) == normalizeRoute(closure.route))
        {
            matching_vertices.insert(component.vertices.begin(),component.vertices.end());
        }
    }

    for (size_t i = 0; i +1 < closure_path.size(); ++i)
    {
        int source = closure_path[i];
        int dest = closure_path[i + 1];

        if (!matching_vertices.count(source) || !matching_vertices.count(dest)) continue;

        Edge* e = graph.getEdge(source,dest);

        if (e == nullptr) continue;

        if (normalizeRoute(e->road_ref) != target_route) continue;

        auto& info = affected_edges[e];

        if (info.total_lanes == 0)
        {
            info.total_lanes = closure.total_existing_lanes;
            info.original_travel_time = e->historical_travel_time;
        }

        if (info.total_lanes != closure.total_existing_lanes)
        {
            std::cerr << "Conflicted lane counts\n";
            continue;
        }

        for (int lane : closure.lanes_closed)
        {
            if (lane >= 1 && lane <= info.total_lanes)
            {
                info.closed_lanes.insert(lane);
            }
        }

    }


}



bool isClosureActive(const ClosureData& closure, long long departure_epoch)
{
    return (closure.start_epoch <= departure_epoch && closure.end_epoch >= departure_epoch);
}



MatchRoadSegment findClosureRoadSegment(const Graph& graph, const ClosureData& closure,const std::vector<RoadComponent>& components)
{
    MatchRoadSegment best;


    double latitude = (closure.begin_lat + closure.end_lat) /2.0;
    double longitude = (closure.begin_lon + closure.end_lon) /2.0;

    for (const auto& component : components)
    {
        if (component.direction != closure.direction)
        {
            continue;
        }

        std::unordered_set<int> vertices(component.vertices.begin(),component.vertices.end());

        for (int source : component.vertices)
        {
            auto src = graph[source].getcoords();

            for (const auto& edge : graph.getNeighbors(source))
            {
                if (!vertices.count(edge.destination)) continue;

                if (normalizeRoute(edge.road_ref) != normalizeRoute(closure.route)) continue;

                auto dest = graph[edge.destination].getcoords();

                double distance = distancetoSegment(latitude,longitude,src.first,src.second,dest.first,dest.second);


                if (distance < best.distance_from_station)
                {
                    best.source = source;
                    best.destination = edge.destination;
                    best.distance_from_station = distance;
                }

            }
        }

    }
    if (best.distance_from_station > MAX_SNAP_DISTANCE) return MatchRoadSegment{};

    return best;


}



bool clipClosureBound(ClosureData& closure, double min_lat,double max_lat,double min_lon, double max_lon)
{
    double lat = closure.begin_lat;
    double lon = closure.begin_lon;

    double d_lat = closure.end_lat - lat;
    double d_lon = closure.end_lon - lon;

    double t_start = 0.0;
    double t_end = 1.0;

    auto clipAxis = [&](double origin, double delta, double minimum,double maximum)
    {
        if (std::abs(delta) < 1e-12) return origin >= minimum && origin <= maximum;

        double t1 = (minimum - origin) / delta;
        double t2 = (maximum - origin) / delta;

        if (t1> t2) std::swap(t1,t2);

        t_start = std::max(t_start,t1);
        t_end = std::min(t_end,t2);

        return t_start <= t_end;
    };

    if (!clipAxis(lat,d_lat,min_lat,max_lat)) return false;

    if (!clipAxis(lon,d_lon,min_lon,max_lon)) return false;


    closure.begin_lat = lat + t_start * d_lat;
    closure.begin_lon = lon + t_start * d_lon;

    closure.end_lat = lat + t_end * d_lat;
    closure.end_lon = lon + t_end * d_lon;

    return true;
}

static int findNearbyVertexInComponents(const Graph& graph, double lat,double lon, double max,const std::string& route,const std::string dir, const std::vector<RoadComponent>& components)
{
    int closest_vertex = -1;
    double closest_distance= INF;

    for (const auto& component : components)
    {
        if (component.direction != dir) continue;

        if (normalizeRoute(component.road_ref) != normalizeRoute(route))continue;

        for (int vertex_id : component.vertices)
        {
            auto coords = graph[vertex_id].getcoords();
            double distance = haversineDistance(lat,lon,coords.first,coords.second);

            if (distance < closest_distance)
            {
                closest_distance = distance;
                closest_vertex = vertex_id;
            }
        }

    }

    if (closest_distance > max) return -1;

    return closest_vertex;

}


int findNearbyVertexRouteDirection(const Graph& graph,double latitude,double longitude,double max_distance, const std::string& route, const std::string& direction)
{
    auto components = analyzeRoadComponents(graph,route);

    return findNearbyVertexInComponents(graph,latitude,longitude,max_distance,route,direction,components);
}

void applyActiveClosures(Graph& graph,const std::vector<ClosureData>& closures,long long departure_epoch)
{

    int cache_hits =0;
    int cache_misses = 0;

    std::unordered_set<std::string> available_routes;
    int unsupported_route = 0;
    int active_count = 0;
    int nearby_count = 0;
    int active_nearby_count =0;
    std::unordered_map<Edge*, EdgeClosureInfo> affected_edges;
    std::unordered_map<std::string,std::vector<RoadComponent>> component_cache;

    for (int i =0; i < graph.size(); ++i)
    {
        for (auto& edge : graph[i].adj)
        {
            edge.travel_time = edge.historical_travel_time;

            std::string route = normalizeRoute(edge.road_ref);

            if (!route.empty())
            {
                available_routes.insert(route);
            }

        }
    }


    if (graph.size() == 0) return;

    double MIN_LAT = std::numeric_limits<double>::infinity();
    double MAX_LAT = -std::numeric_limits<double>::infinity();

    double MIN_LON = std::numeric_limits<double>::infinity();
    double MAX_LON = -std::numeric_limits<double>::infinity();

    for (const auto& vertex : graph.getData())
    {
        auto coords = vertex.getcoords();

        MIN_LAT = std::min(MIN_LAT,coords.first);
        MAX_LAT = std::max(MAX_LAT,coords.first);

        MIN_LON = std::min(MIN_LON,coords.second);
        MAX_LON = std::max(MAX_LON,coords.second);

    }

    for (const auto& closure : closures)
    {
        bool active = isClosureActive(closure,departure_epoch);

        if (active) ++active_count;

        constexpr double MARGIN = 0.002;

        double closure_min_lat = std::min(closure.begin_lat,closure.end_lat);
        double closure_max_lat = std::max(closure.begin_lat,closure.end_lat);
        double closure_min_lon = std::min(closure.begin_lon,closure.end_lon);
        double closure_max_lon = std::max(closure.begin_lon,closure.end_lon);

        bool overlaps_area = closure_max_lat >= MIN_LAT - MARGIN && closure_min_lat <= MAX_LAT + MARGIN &&
                                closure_max_lon >= MIN_LON - MARGIN && closure_min_lon <= MAX_LON + MARGIN;

        if (!overlaps_area) continue;

        ++nearby_count;

        if (!active) continue;

        ++active_nearby_count;

        std::string route_key = normalizeRoute(closure.route);

        if (!available_routes.count(route_key))
        {
            ++unsupported_route;
            continue;
        }

        ClosureData clipped = closure;

        if (!clipClosureBound(clipped,MIN_LAT,MAX_LAT,MIN_LON,MAX_LON)) continue;

        auto it = component_cache.find(route_key);

        if (it == component_cache.end())
        {
            ++cache_misses;
            component_cache[route_key] = analyzeRoadComponents(graph,closure.route);
        }
        else
        {
            ++cache_hits;
        }

        const auto& components = component_cache.at(route_key);

        int start = findNearbyVertexInComponents(graph,clipped.begin_lat,clipped.begin_lon,MAX_SNAP_DISTANCE,clipped.route,clipped.direction,components);
        int end = findNearbyVertexInComponents(graph,clipped.end_lat,clipped.end_lon,MAX_SNAP_DISTANCE,clipped.route,clipped.direction,components);

        if (start == -1 || end == -1) continue;

        if (start == end)
        {
            auto segment = findClosureRoadSegment(graph,clipped,components);

            if (segment.source == -1 || segment.destination == -1) continue;

            std::vector<int> closure_path = {segment.source,segment.destination};


            applyClosure(graph,closure_path,closure,affected_edges,components);

            continue;



        }
        std::unordered_set<int> matching_vertices;

        for (const auto& component : components)
        {
            if (component.direction == closure.direction)
            {
                matching_vertices.insert(component.vertices.begin(),component.vertices.end());
            }
        }

        if (matching_vertices.empty()) continue;

        auto pathway = DistancebasedDijkstra(graph,start,end,closure.route,&matching_vertices);

        if (pathway.path.empty() || pathway.path[0] == -1) continue;

        applyClosure(graph,pathway.path,closure,affected_edges,components);




    }

    int partially_closed_edges = 0;
    int fully_closed_edges = 0;

    for (const auto& [edge,info] : affected_edges)
    {
        int closed_count = static_cast<int>(info.closed_lanes.size());

        if (closed_count == 0) continue;

        int open_lanes = info.total_lanes - closed_count;

        if (open_lanes <= 0)
        {
            edge->travel_time = INF;
            ++fully_closed_edges;
        }
        else
        {
            double open_fraction = static_cast<double>(open_lanes) / info.total_lanes;

            edge->travel_time = info.original_travel_time / open_fraction;

            ++partially_closed_edges;
        }

    }



    std::cout <<"\nClosure SUMMARY\n"
            << "Active closures: " << active_count << '\n'
            << "Nearby closures: " << nearby_count << '\n'
            << "Active nearby closures: "<< active_nearby_count << '\n';

    std::cout << "Partially closed edges: "<< partially_closed_edges << '\n';
    std::cout << "Fully closed edges: "<< fully_closed_edges << '\n';
    std::cout << "Total closed edges: "<< partially_closed_edges + fully_closed_edges << '\n';
    std::cout << "Unsupported route records skipped: "<< unsupported_route << '\n';
    std::cout << "Component cache hits: " << cache_hits << '\n';
    std::cout << "Component cache misses: " << cache_misses << '\n';
}


