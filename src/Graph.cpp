#include <iostream>
#include "Graph.h"
#include "algorithm.h"
#include "parser.h"


Vertex::Vertex(int id, std::string name,double lat,double longi ) : name(name), id(id), coordinates({lat,longi}) {}


bool Vertex::operator==(const Vertex& other)const{
   return id == other.id && name == other.name && adj == other.adj && coordinates == other.coordinates;
}


bool Vertex::operator!=(const Vertex& other) const{
   return !(*this == other);
}

std::pair<double,double> Vertex::getcoords() const{
    return coordinates;
}

Edge::Edge(int destination, double distance,double travel_time,int speed_limit,std::string road_name,std::string road_ref) : distance(distance),destination(destination), speed_limit(speed_limit), road_name(road_name),road_ref(road_ref){
    if (travel_time < 0)
    {
      this->travel_time =caltraveltime(distance, speed_limit);

    }
    else
    {
       this->travel_time = travel_time;
    }
    base_travel_time = this->travel_time;
    historical_travel_time = this->travel_time;
}


bool Edge::operator==(const Edge& other)const{
    return travel_time == other.travel_time && destination == other.destination && distance == other.distance && speed_limit == other.speed_limit && base_travel_time == other.base_travel_time;
}


bool Edge::operator!=(const Edge& other)const {
    return !(*this == other);
}


Graph::Graph() {}


const std::vector<Vertex>& Graph::getData() const
{
    return vertices;
}


int Graph::size() const
{
    return vertices.size();
}


Vertex& Graph::operator[](int index)
{
    return vertices[index];
}

const Vertex& Graph::operator[](int index) const
{
    return vertices[index];
}

int Graph::addVertex(std::string name,double lat,double longi)
{
    auto existing = vertex_lookup.find(name);
    if (existing != vertex_lookup.end()) return existing->second;

    int id = static_cast<int>(vertices.size());

    vertices.emplace_back(id,name,lat,longi);
    vertex_lookup.emplace(std::move(name),id);

    return id;
}


void Graph::addEdge(int source,int destination, double distance,double travel_time,int speed,std::string road_name, std::string road_ref)
{
    if (!findVertex(source) ||!findVertex(destination) ) return;

    if (Vertex::findEdge(vertices[source], destination)) return;


    Edge new_edge(destination,distance, travel_time, speed,road_name,road_ref);
    vertices[source].adj.push_back(new_edge);


}




const std::vector<Edge>& Graph::getNeighbors(int id) const
{
    return vertices[id].adj;
}

//HELPER FUNCTIONS
Vertex* Graph::findVertex(const std::string& name){
    auto it = vertex_lookup.find(name);

    if (it == vertex_lookup.end()) return nullptr;

    return &vertices[it->second];

}

Edge* Graph::getEdge(int source,int destination)
{
    if(!findVertex(source)) return nullptr;

    if (!findVertex(destination)) return nullptr;



    for (auto& Edge : vertices[source].adj)
    {
        if(Edge.destination == destination)
        {
            return &Edge;
        }
    }

    return nullptr;

}


bool Graph::findVertex(int id){

    if ((id >= 0) && id < static_cast<int>(vertices.size())) return true;

    return false;
}


bool Vertex::findEdge(const Vertex& vertex,int destination){


    for (const auto& Edge : vertex.adj)
    {
        if (Edge.destination == destination) return true;

    }
    return false;

}


bool Graph::findEdge(int source,int destination)
{
    if (!findVertex(source) || !findVertex(destination))
    {
        return false;
    }

    return Vertex::findEdge(vertices[source],destination);
}

