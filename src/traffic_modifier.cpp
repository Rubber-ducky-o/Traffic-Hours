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

    for(const auto& closure : closures)
    {
        bool active = isClosureActive(closure,departure_epoch);
        if (active) ++active_count;


        //DEBUG //


        constexpr double MARGIN = 0.002;

        auto insideArea = [&](double lat,double lon)
        {
            return lat >= MIN_LAT -MARGIN && lat<= MAX_LAT + MARGIN && lon >= MIN_LON - MARGIN && lon <= MAX_LON + MARGIN;
        };

        bool is_i5 = normalizeRoute(closure.route) == "5";
        double closure_min_lat = std::min(closure.begin_lat,closure.end_lat);
        double closure_max_lat = std::max(closure.begin_lat,closure.end_lat);
        double closure_min_lon = std::min(closure.begin_lon,closure.end_lon);
        double closure_max_lon = std::max(closure.begin_lon,closure.end_lon);


        bool overlaps_area =
            closure_max_lat >= MIN_LAT - MARGIN &&
            closure_min_lat <= MAX_LAT + MARGIN &&
            closure_max_lon >= MIN_LON - MARGIN &&
            closure_min_lon <= MAX_LON + MARGIN;

        if (is_i5 && overlaps_area)
        {
            std::cout <<"I-5 OVERLAPPING CLOSURE"
                    << " | Active: "<< active
                    << " | Direction: " <<closure.direction
                    << " | Begin: " <<closure.begin_lat
                    << ", "<< closure.begin_lon
                    << " | End: "<< closure.end_lat
                    << ", "<<closure.end_lon
                    << '\n';
        }




        bool nearby = overlaps_area;

        if (!nearby) continue;

        if (is_i5 && overlaps_area)
        {
            std::cout << "I-5 IN MAP"
                    << " | Active: "<< active
                    << " | Begin: " << closure.begin_lat
                    << ", " << closure.begin_lon
                    << " | End: " <<closure.end_lat
                    << ", " << closure.end_lon
                    << '\n';
        }


        if (nearby)
        {
            ++nearby_count;

            std::cout << "NEARBY CLOSURE"
                    << " | Route: "<< closure.route
                    << " | Direction: "<< closure.direction
                    << " | Active: "<<active
                    << " | Begin: "<< closure.begin_lat
                    << ", " << closure.begin_lon
                    << " | End: "<<closure.end_lat
                    << ", " << closure.end_lon
                    << '\n';



        }
        if (active && nearby) ++active_nearby_count;
        if(!active || !nearby) continue;

        if (!available_routes.count(normalizeRoute(closure.route)))
        {
            ++unsupported_route;
            continue;
        }

        ClosureData clipped = closure;
        if (!clipClosureBound(clipped,MIN_LAT,MAX_LAT,MIN_LON,MAX_LON)) continue;

        std::string route_key = normalizeRoute(closure.route);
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


        std::cout << "CLIPPED COORDINATES" << " | Begin: " << clipped.begin_lat << ", "<< clipped.begin_lon << " | End: " << clipped.end_lat << ", " << clipped.end_lon << '\n';

        int start = findNearbyVertexInComponents(graph,clipped.begin_lat,clipped.begin_lon,MAX_SNAP_DISTANCE,clipped.route,clipped.direction,components);
        int end = findNearbyVertexInComponents(graph,clipped.end_lat,clipped.end_lon,MAX_SNAP_DISTANCE,clipped.route,clipped.direction,components);

        if (closures.size() == 1)
        {
            std::cout << "SNAP TEST"
                    << " | Start: " << start
                    << " | End: " << end << '\n';
        }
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
                matching_vertices.insert(
                    component.vertices.begin(),
                    component.vertices.end()
                );
            }
        }
        if (matching_vertices.empty()) continue;


        auto pathway = DistancebasedDijkstra(graph,start,end,closure.route,&matching_vertices);

        if (closures.size() == 1)
        {
            std::cout << "PATH TEST | vertices: " << pathway.path.size() << '\n';

            std::cout << "Path: ";
            for (int id : pathway.path) std::cout << id << " ";

            std::cout << '\n';

        }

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



int findNearbyVertexRouteDirection(const Graph& graph,double latitude,double longitude,double max_distance, const std::string& route, const std::string& direction)
{
    auto components = analyzeRoadComponents(graph,route);

    return findNearbyVertexInComponents(graph,latitude,longitude,max_distance,route,direction,components);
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


