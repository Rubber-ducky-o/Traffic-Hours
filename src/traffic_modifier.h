#ifndef TRAFFIC_H
#define TRAFFIC_H

#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <string>

#include "route_utils.h"
#include "Graph.h"
#include "parser.h"
#include "algorithm.h"

struct Station
{
    int id;
    int freeway;
    std::string direction;

    double latitude;
    double longitude;

    std::string type;
    int lanes;

};

struct TrafficObservation
{
    std::string timestamp;
    std::string type;

    int station_id;


    double speed;
    bool has_speed;

    double flow;
    double occupancy;

};

struct SpeedBucket
{
    double total_speed;
    int count;
};

struct MatchRoadSegment
{
    int source = -1;
    int destination = -1;
    double distance_from_station = INF;
};

struct RoadComponent
{
    std::vector<int> vertices;
    std::string road_ref;
    std::string direction = "Unknown";
    std::string geographic_direction = "Unknown";

};

struct EdgeClosureInfo
{
    int total_lanes = 0;
    std::unordered_set<int> closed_lanes;
    double original_travel_time = 0.0;

};

struct StationCandidate
{
    int station_id;
    double distance;
};

struct EdgeStationMapping
{
    int source;
    int destination;

    std::vector<StationCandidate> candidates;
};

std::vector<EdgeStationMapping> buildStationMappings(const Graph& graph, const std::vector<Station>& stations);

MatchRoadSegment findStationRoadSegment(const Graph& graph, const Station& station, const std::vector<RoadComponent>& components);
using HistoricalData = std::unordered_map<int, std::vector<SpeedBucket>>;


int getTimeBucket(const std::string& timestamp);
HistoricalData buildHistoricalData(const std::vector<TrafficObservation>& observations);
double getHistoricalSpeed(const HistoricalData& data, int station_id, const std::string& timestamp);
int findStationVertex(const Graph& graph, const Station& station);
void applyHistoricalTraffic(Graph& graph, const std::vector<Station>& stations, const HistoricalData& historical,const std::string& timestamp);

void applyHistoricalTrafficCached(Graph& graph,const std::vector<EdgeStationMapping>& mappings,const HistoricalData& historical,const std::string& timestamp);
int findNearbyVertexRouteDirection(const Graph& graph,double latitude,double longitude,double max_distance, const std::string& route, const std::string& direction);

std::vector<TrafficObservation> loadTraffic(const std::string& filename);
std::vector<Station> loadStation(const std::string& filename);




const double MAX_SNAP_DISTANCE = 0.1;

void applyClosure(Graph& graph, const std::vector<int>& closure_path, const ClosureData& closure,std::unordered_map<Edge*,EdgeClosureInfo>& affected_edges,const std::vector<RoadComponent>& components);

bool isClosureActive(const ClosureData& closure, long long departure_epoch);

void applyActiveClosures(Graph& graph,const std::vector<ClosureData>& closures,long long departure_epoch);

int findNearbyVertexRoute(const Graph& graph,double latitude,double longitude,double max_distance, const std::string& route);

std::string determinedirection(double source_latitude,double source_longitude, double destination_latitude,double destination_longitude);

double distancetoSegment(double station_lat,double station_lon, double src_lat,double src_lon,double dest_lat,double dest_lon);

MatchRoadSegment findClosestSegment(const Graph& graph, const Station& station);

std::string getRoadTravelDirection(const Graph& graph, int source, int destination,const std::string& road_ref);
std::vector<RoadComponent> analyzeRoadComponents(const Graph& graph, const std::string& road_ref);

#endif