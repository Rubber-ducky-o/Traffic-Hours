#ifndef GRAPH_H
#define GRAPH_H
#include <vector>
#include <limits>
#include <string>
#include <utility>
#include <unordered_map>




struct Edge;

struct Vertex{
    int id;
    std::string name;
    std::vector<Edge> adj;
    // (LATITUDE, LONGITUDE)
    std::pair<double,double> coordinates;


    Vertex(int id, std::string name,double lat,double longi);

    static bool findEdge(const Vertex& vertex,int destination);

    bool operator==(const Vertex& other)const;

    bool operator!=(const Vertex& other) const;

    std::pair<double,double> getcoords() const;

};

struct Edge {
    double travel_time;//time
    double base_travel_time;
    double distance;//miles
    double historical_travel_time;



    int destination;//other vertex
    int speed_limit;

    std::string road_name;
    std::string road_ref;


    Edge(int destination,double distance, double travel_time,int speed_limit,std::string road_name = "" , std::string road_red = "");

    bool operator==(const Edge& other)const;

    bool operator!=(const Edge& other)const;
};



class Graph{
    private:
        std::vector<Vertex> vertices;
        std::unordered_map<std::string,int> vertex_lookup;



    public:
        Graph();

        const std::vector<Vertex>& getData() const;

        int size() const;

        Vertex* findVertex(const std::string& name);
        Edge* getEdge(int source, int destination);

        bool findVertex(int id);
        bool findEdge(int source,int destination);


        const Vertex& operator[](int index) const;
        Vertex& operator[](int index);


        int addVertex(std::string name,double lat,double longi);
        void addEdge(int source,int destination,double distance, double travel_time,int speed,std::string road_name ="",std::string road_ref ="");
        const std::vector<Edge>& getNeighbors(int id) const;
};


#endif