#include "traffic_modifier.h"
#include "route_utils.h"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_map>
#include <unordered_set>

int findNearbyVertexRoute(const Graph& graph,double latitude,double longitude,double max_distance, const std::string& route)
{
    std::string target = normalizeRoute(route);
    int closest_vertex = -1;
    double closest_distance = INF;

    for (const auto& vertex : graph.getData())
    {
        for (const auto& edge : vertex.adj)
        {
            if (normalizeRoute(edge.road_ref) == target)
            {
                auto coords = vertex.getcoords();

                double distance =haversineDistance(latitude,longitude,coords.first,coords.second);

                if (distance < closest_distance)
                {
                    closest_distance = distance;
                    closest_vertex = vertex.id;
                }

                break;
                }

        }
    }

    if (closest_vertex == -1)
    {
        return -1;
    }
    if (closest_distance > max_distance)
    {
        return -1;
    }
    return closest_vertex;

}


std::string determinedirection(double source_latitude,double source_longitude, double destination_latitude, double destination_longitude)
{
    double d_lat = destination_latitude - source_latitude;
    double d_lon = destination_longitude - source_longitude;

    if (std::abs(d_lat) > std::abs(d_lon))
    {
        if (d_lat > 0)
        return "North";
        if (d_lat < 0)
        {
            return "South";
        }
    }
    if (std::abs(d_lon) > std::abs(d_lat))
    {
        if (d_lon > 0)
        {
            return "East";
        }
        if (d_lon < 0)
        {
            return "West";
        }
    }
    return "Unknown";

}



double distancetoSegment(double station_lat,double station_lon, double src_lat,double src_lon,double dest_lat,double dest_lon)
{
    constexpr double PI = 3.141592653589793;
    constexpr double R = 3958.8;

    double reference_lat = station_lat * PI /180.0;

    auto toXY = [&](double lat,double lon){
        double x=  R * (lon -station_lon) * PI / 180.0
            * std::cos(reference_lat);
        double y = R * (lat - station_lat) * PI / 180.0;

        return std::pair<double,double>{x,y};
    };

    auto [ax,ay] = toXY(src_lat,src_lon);
    auto [bx,by] = toXY(dest_lat,dest_lon);

    double dx = bx -ax;
    double dy = by - ay;

    double length_squared = dx * dx + dy * dy;

    if (length_squared == 0.0)
        return std::sqrt(ax * ax + ay * ay);

    double t = -(ax * dx + ay * dy) / length_squared;

    t = std::clamp(t,0.0,1.0);

    double closest_x = ax + t * dx;
    double closest_y = ay + t *dy;

    return std::sqrt(closest_x *closest_x +  closest_y * closest_y);




}



MatchRoadSegment findClosestSegment(const Graph& graph, const Station& station)
{
    MatchRoadSegment best;

    std::string target_route = normalizeRoute(std::to_string(station.freeway));

    for (const auto& vertex : graph.getData())
    {
        auto src = vertex.getcoords();

        for (const auto& edge : vertex.adj)
        {
            if (normalizeRoute(edge.road_ref) != target_route) continue;

            auto dest = graph.getData()[edge.destination].getcoords();

            double distance = distancetoSegment(
                station.latitude,
                station.longitude,
                src.first,
                src.second,
                dest.first,
                dest.second);

            if (distance < best.distance_from_station)
                {
                    best.source = vertex.id;
                    best.destination = edge.destination;
                    best.distance_from_station = distance;
                }
        }
    }
    if (best.distance_from_station > MAX_SNAP_DISTANCE)
    {
        return MatchRoadSegment{};
    }

    return best;
}



std::string getRoadTravelDirection(const Graph& graph, int source, int destination,const std::string& road_ref)
{
    const auto& vertices = graph.getData();
    auto start = vertices[source].getcoords();

    int current = destination;
    std::unordered_set<int> visited;
    visited.insert(source);

    constexpr int MAX_STEPS = 30;

    for (int i =0; i <MAX_STEPS; ++i)
    {
        if (!visited.insert(current).second) break;

        int next = -1;

        for(const auto& edge : graph.getNeighbors(current))
        {
            if (normalizeRoute(edge.road_ref) != normalizeRoute(road_ref)) continue;

            if (visited.count(edge.destination)) continue;

            next = edge.destination;
            break;
        }

        if (next == -1) break;

        current = next;

    }
    auto end = vertices[current].getcoords();
    return determinedirection(start.first,start.second,end.first,end.second);

}



std::vector<RoadComponent> analyzeRoadComponents(const Graph& graph, const std::string& road_ref)
{
    std::vector<RoadComponent> components;

    std::unordered_map<int, std::vector<int>> connections;
    std::unordered_set<int> road_vertices;

    std::string target = normalizeRoute(road_ref);

    for (const auto& vertex :graph.getData())
    {
        for (const auto& edge : vertex.adj)
        {
            if (normalizeRoute(edge.road_ref) != target) continue;

            connections[vertex.id].push_back(edge.destination);
            connections[edge.destination].push_back(vertex.id);

            road_vertices.insert(vertex.id);
            road_vertices.insert(edge.destination);


        }
    }
    std::unordered_set<int> visited;

    for (int start : road_vertices)
    {
        if (visited.count(start)) continue;


        std::queue<int> pending;
        std::vector<int> component;

        pending.push(start);
        visited.insert(start);

        while (!pending.empty())
        {
            int current = pending.front();
            pending.pop();

            component.push_back(current);

            for (int next : connections[current])
            {
                if (visited.insert(next).second) pending.push(next);

            }
        }


        std::unordered_map<int,int> in_degree;
        std::unordered_map<int,int> out_degree;


        std::unordered_set<int> component_set(component.begin(),component.end());

        for (int id : component)
        {
            for (const auto& edge : graph.getNeighbors(id))
            {
                if (normalizeRoute(edge.road_ref) == target && component_set.count(edge.destination))
                {
                    ++out_degree[id];
                    ++in_degree[edge.destination];
                }
            }
        }
            std::string geo_direction = "Unknown";
            std::string official_direction = "Unknown";

            std::vector<int> start_vertices;
            std::vector<int> end_vertices;

            for (int id : component)
            {
                if (in_degree[id] == 0 && out_degree[id] > 0)
                {
                    start_vertices.push_back(id);

                }
                if (in_degree[id] > 0 && out_degree[id] == 0)
                {
                    end_vertices.push_back(id);
                }
            }

            if (!start_vertices.empty() && !end_vertices.empty())
            {

                double start_lat = 0.0;
                double start_lon = 0.0;

                double end_lat = 0.0;
                double end_lon = 0.0;

                for (int id: start_vertices)
                {
                    auto coords = graph[id].getcoords();

                    start_lat += coords.first;
                    start_lon += coords.second;

                }

                for (int id : end_vertices)
                {
                    auto coords = graph[id].getcoords();

                    end_lat += coords.first;
                    end_lon += coords.second;


                }
                start_lat /= start_vertices.size();
                start_lon /= start_vertices.size();

                end_lat /= end_vertices.size();
                end_lon /= end_vertices.size();

                double delta_lat = end_lat - start_lat;
                double delta_lon = end_lon - start_lon;

                if (target == "5")
                {
                    if(delta_lat >1e-6)
                        official_direction = "North";
                    else if (delta_lat < -1e-6)
                        official_direction = "South";

                }
                else if (target == "91")
                {
                    if (delta_lon > 1e-6)
                        official_direction = "East";
                    else if (delta_lon < -1e-6)
                        official_direction = "West";
                }
                else
                {
                    if (std::abs(delta_lat) >=std::abs(delta_lon))
                    {
                        if (delta_lat > 1e-6)
                            official_direction = "North";
                        else if (delta_lat < -1e-6)
                            official_direction  = "South";
                    }
                    else
                    {
                        if (delta_lon > 1e-6)
                            official_direction = "East";
                        else if (delta_lon < -1e-6)
                            official_direction = "West";
                    }
                }

                if (std::abs(delta_lat) > 1e-6 || std::abs(delta_lon) > 1e-6)
                {
                    if (std::abs(delta_lat) >= std::abs(delta_lon))
                        geo_direction = (delta_lat > 0) ? "North" : "South";
                    else
                        geo_direction = (delta_lon > 0) ? "East" : "West";
                }

            }
           else
           {
                std::cerr << "Unable to classify road component: "<< road_ref << '\n';

           }

        RoadComponent road_component;
        road_component.vertices = component;
        road_component.road_ref = road_ref;
        road_component.direction = official_direction;
        road_component.geographic_direction = geo_direction;

        components.push_back(road_component);

    }

    return components;
}



MatchRoadSegment findStationRoadSegment(const Graph& graph, const Station& station, const std::vector<RoadComponent>& components)
{
    MatchRoadSegment best;

    for (const auto& component: components)
    {
        if (normalizeRoute(component.road_ref) != normalizeRoute(std::to_string(station.freeway)))
        {
            continue;
        }

        std::string station_dir = station.direction;

        if (station_dir == "N") station_dir ="North";
        if (station_dir == "S") station_dir = "South";
        if (station_dir == "E") station_dir = "East";
        if (station_dir == "W") station_dir = "West";

        if (component.direction != station_dir) continue;

        std::unordered_set<int> vertex_ids(component.vertices.begin(),component.vertices.end());

        for (int source : component.vertices)
        {
            auto src = graph[source].getcoords();

            for (const auto& edge : graph.getNeighbors(source))
            {
                if (!vertex_ids.count(edge.destination)) continue;

                if (normalizeRoute(edge.road_ref) != normalizeRoute(component.road_ref)) continue;

                auto dest = graph[edge.destination].getcoords();
                double distance = distancetoSegment(station.latitude,station.longitude,src.first,src.second,dest.first,dest.second);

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