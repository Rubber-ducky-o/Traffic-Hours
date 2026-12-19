#include "traffic_modifier.h"
#include "route_utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <limits>
#include <algorithm>
#include <cmath>
#include <utility>

int getTimeBucket(const std::string& timestamp)
{
    std::string hour_s = timestamp.substr(11,2);
    std::string minute_s = timestamp.substr(14,2);
    int hour = std::stoi(hour_s);
    int minutes = std::stoi(minute_s);


    int bucket = hour * 12 + minutes / 5;
    return bucket;
}

HistoricalData buildHistoricalData(const std::vector<TrafficObservation>& observations)
{
    HistoricalData data;

    for (const auto& obser : observations)
    {
        if (obser.has_speed)
        {
            int bucket = getTimeBucket(obser.timestamp);

            auto& buckets = data[obser.station_id];
            if (buckets.empty())
            {
                buckets.resize(288);
            }
            buckets[bucket].total_speed += obser.speed;
            buckets[bucket].count++;
        }
    }
    return data;
}

double getHistoricalSpeed(const HistoricalData& data, int station_id, const std::string& timestamp)
{
    int bucket = getTimeBucket(timestamp);

    auto station = data.find(station_id);

    if (station == data.end())
    {
        return -1.0;
    }
    const SpeedBucket& speed_bucket = station->second[bucket];

    if (speed_bucket.count == 0)
    {
        return -1.0;
    }

    return speed_bucket.total_speed / speed_bucket.count;
}


std::vector<EdgeStationMapping> buildStationMappings(const Graph& graph, const std::vector<Station>& stations)
{
    std::vector<EdgeStationMapping> mappings;

    std::unordered_map<int, std::vector<const Station*>> stations_near_freeway;

    constexpr double MAX_COVERAGE_MILES = 0.5;

    for (const auto& station : stations)
    {
        if (station.freeway > 0)
        {
            stations_near_freeway[station.freeway].push_back(&station);
        }
    }

    for (const auto& [freeway,freeway_stations] : stations_near_freeway)
    {
        auto components = analyzeRoadComponents(graph,std::to_string(freeway));

        for (const auto& component : components)
        {
            if (component.direction == "Unknown") continue;

            std::unordered_set<int> vertices (component.vertices.begin(),component.vertices.end());

            for (int source : component.vertices)
            {
                auto src = graph[source].getcoords();

                for (const auto& edge : graph.getNeighbors(source))
                {
                    if (!vertices.count(edge.destination)) continue;

                    if (normalizeRoute(edge.road_ref) != normalizeRoute(component.road_ref)) continue;

                    auto dest = graph[edge.destination].getcoords();

                    EdgeStationMapping mapping{source,edge.destination,{}};

                    for (const Station* station : freeway_stations)
                    {
                        std::string direction = station->direction;

                        if (direction == "N") direction = "North";
                        if (direction == "S") direction = "South";
                        if (direction == "E") direction = "East";
                        if (direction == "W") direction = "West";

                        if (direction != component.direction) continue;

                        double distance = distancetoSegment(station->latitude,station->longitude,src.first,src.second,dest.first,dest.second);

                        if (distance <= MAX_COVERAGE_MILES)
                        {
                            mapping.candidates.push_back({station->id,distance});
                        }

                    }
                    if (mapping.candidates.empty()) continue;

                    std::stable_sort(mapping.candidates.begin(),mapping.candidates.end(),[](const StationCandidate& a,const StationCandidate& b){return a.distance < b.distance;});

                    mappings.push_back(std::move(mapping));

                }
            }
        }
    }
    return mappings;
}
void applyHistoricalTrafficCached(Graph& graph,const std::vector<EdgeStationMapping>& mappings,const HistoricalData& historical,const std::string& timestamp)
{
    int updated_edge =0;

    for (int i =0; i <graph.size(); ++i)
    {
        for (auto& edge : graph[i].adj)
        {
            edge.historical_travel_time = edge.base_travel_time;
            edge.travel_time = edge.base_travel_time;
        }
    }

    for (const auto& mapping : mappings)
    {
        Edge* edge = graph.getEdge(mapping.source,mapping.destination);

        if (edge == nullptr) continue;

        for (const auto& candidate : mapping.candidates)
        {
            double speed = getHistoricalSpeed(historical,candidate.station_id,timestamp);

            if (speed <= 0 || !std::isfinite(speed)) continue;

            edge->historical_travel_time = (edge->distance / speed) * 60.0;

            edge->travel_time = edge->historical_travel_time;

            ++updated_edge;

            break;
        }
    }
    std::cout << "Cached historical edges updated: "<< updated_edge << '\n';

}


void applyHistoricalTraffic(Graph& graph, const std::vector<Station>& stations, const HistoricalData& historical,const std::string& timestamp)
{
    std::unordered_map<int,std::vector<const Station*>> stations_by_freeway;

    for (int i =0; i < graph.size(); ++i)
    {
        for(auto& edge : graph[i].adj)
        {
            edge.historical_travel_time = edge.base_travel_time;
            edge.travel_time = edge.base_travel_time;
        }
    }


    for (const auto& station: stations)
    {
        if (station.freeway > 0)
        {
            stations_by_freeway[station.freeway].push_back(&station);
        }
    }
    std::vector<RoadComponent> components;

    for (const auto& [freeway,freeway_stations] : stations_by_freeway)
    {
        auto road_components = analyzeRoadComponents(graph, std::to_string(freeway));

        for (const auto& component : road_components)
        {
            components.push_back(component);

        }
    }


    int updated_edge = 0;

    constexpr double MAX_COVERAGE_MILES = 0.5;

    for (const auto& component : components)
    {
        if (component.direction == "Unknown") continue;
        std::unordered_set<int> component_vertices(component.vertices.begin(),component.vertices.end());

        int freeway = std::stoi(normalizeRoute(component.road_ref));

        auto station_it = stations_by_freeway.find(freeway);

        if (station_it == stations_by_freeway.end()) continue;

        const auto& freeway_stations = station_it->second;


        for (int source : component.vertices)
        {
            auto src = graph[source].getcoords();

            for (const auto& edge : graph.getNeighbors(source))
            {
                if (!component_vertices.count(edge.destination)) continue;

                if (normalizeRoute(edge.road_ref) != normalizeRoute(component.road_ref)) continue;

                auto dest = graph[edge.destination].getcoords();

                double nearest_distance = std::numeric_limits<double>::infinity();

                double nearest_speed = -1.0;
                int nearest_station = -1;

                for (const Station* station_ptr : freeway_stations)
                {
                    const Station& station = *station_ptr;

                    std::string station_dir = station.direction;

                    if (station_dir == "N") station_dir = "North";
                    if (station_dir == "S") station_dir = "South";
                    if (station_dir == "E") station_dir = "East";
                    if (station_dir == "W") station_dir = "West";

                    if (station_dir != component.direction) continue;

                    double speed = getHistoricalSpeed(historical,station.id,timestamp);

                    if (speed <= 0) continue;

                    double distance = distancetoSegment(station.latitude,station.longitude,src.first,src.second,dest.first,dest.second);

                    if (distance < nearest_distance)
                    {
                        nearest_distance = distance;
                        nearest_speed = speed;
                        nearest_station = station.id;
                    }

                }
                if (nearest_station == -1 || nearest_distance > MAX_COVERAGE_MILES) continue;

                Edge* actual_edge = graph.getEdge(source, edge.destination);

                if (actual_edge == nullptr) continue;

                actual_edge->historical_travel_time = (actual_edge->distance / nearest_speed) * 60.0;
                actual_edge->travel_time = actual_edge->historical_travel_time;
                ++updated_edge;

            }
        }
    }
    std::cout << "Unique historical edges updated: " << updated_edge <<'\n';
}



int findStationVertex(const Graph& graph, const Station& station)
{
    return findNearbyVertexRoute(
        graph,
        station.latitude,
        station.longitude,
        MAX_SNAP_DISTANCE,
        std::to_string(station.freeway)
    );
}



std::vector<TrafficObservation> loadTraffic(const std::string& filename)
{
    std::vector<TrafficObservation> observations;

    std::ifstream stream(filename);

    if (!stream.is_open())
    {
        std::cerr << "Failed to open station file: " << filename << std::endl;
        return observations;
    }

    std::string lines;

    while(std::getline(stream,lines))
    {
        TrafficObservation Obser {};

        int column = 0;

        std::stringstream ss(lines);
        std::string value;
        while(std::getline(ss,value,','))
        {


            if (column ==0 && !value.empty())
            {
                Obser.timestamp = value;

            }

            if (column ==1 && !value.empty())
            {
                Obser.station_id = std::stoi(value);

            }

            if (column == 11 && !value.empty())
            {
                Obser.speed = std::stod(value);
                Obser.has_speed = true;
            }
            if (column == 5)
            {
                Obser.type = value;
            }
            if (column == 9 && !value.empty())
            {
                Obser.flow = std::stod(value);
            }

            if (column == 10 && !value.empty())
            {
                Obser.occupancy = std::stod(value);
            }
            column++;
        }

        observations.push_back(Obser);
    }
    return observations;

}



std::vector<Station> loadStation(const std::string& filename)
{
    std::vector<Station> stations;

    std::ifstream stream(filename);

    if (!stream.is_open())
    {
        std::cerr << "Failed to open station file: " << filename << '\n';
        return stations;
    }

    stream.ignore(std::numeric_limits<std::streamsize>::max(),'\n');

    std::string lines;

    while (std::getline(stream, lines))
    {
        Station station{};
        int column = 0;

        std::stringstream ss(lines);
        std::string value;

        while(std::getline(ss,value,'\t'))
        {
            if (column ==0 && !value.empty())
            {

                station.id = std::stoi(value);

            }
            if (column ==1 && !value.empty())
            {
                station.freeway = std::stoi(value);
            }
            if (column == 2) station.direction = value;

            if (column == 8 && !value.empty())
            {
                station.latitude = std::stod(value);
            }
            if (column == 9 && !value.empty())
            {
                station.longitude = std::stod(value);
            }
            if (column == 11) station.type = value;

            if (column == 12 && !value.empty())
            {
                station.lanes = std::stoi(value);
            }
            column++;
        }

        stations.push_back(station);
    }

    return stations;
}
