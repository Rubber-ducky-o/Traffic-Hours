#include <iostream>
#include <cstdint>
#include <fstream>
#include <limits>
#include <string>
#include "Graph.h"

namespace{
    constexpr std::uint32_t CACHE_MAGIC = 0x54484752;
    constexpr std::uint32_t CACHE_VERSION =1;

    template<typename T>
    bool writeValue(std::ofstream& out, const T& value)
    {
        out.write(reinterpret_cast<const char*> (&value),sizeof(T));
        return static_cast<bool>(out);
    }

    template<typename T>
    bool readValue(std::ifstream& in, T& value)
    {
        in.read(reinterpret_cast<char*>(&value),sizeof(T));
        return static_cast<bool>(in);
    }


    bool writeString(std::ofstream& out, const std::string& value)
    {
        std::uint32_t length = static_cast<std::uint32_t>(value.size());

        if(!writeValue(out,length)) return false;

        out.write(value.data(),length);
        return static_cast<bool>(out);
    }

    bool readString(std::ifstream& in, std::string& value)
    {
        std::uint32_t length = 0;

        if (!readValue(in,length)) return false;
        if (length >1000000) return false;

        value.resize(length);
        in.read(value.data(),length);

        return static_cast<bool>(in);
    }
}

bool saveGraphCache(const std::string& filename,const Graph& graph)
{
    std::ofstream out(filename,std::ios::binary);
    if(!out) return false;

    if(!writeValue(out,CACHE_MAGIC)) return false;
    if (!writeValue(out,CACHE_VERSION)) return false;

    std::uint64_t vertex_count = graph.getData().size();

    if (!writeValue(out,vertex_count)) return false;

    for (const Vertex& vertex : graph.getData())
    {
        if (!writeString(out,vertex.name)) return false;
        if (!writeValue(out,vertex.coordinates.first)) return false;
        if (!writeValue(out,vertex.coordinates.second)) return false;
    }

    for (const Vertex& vertex : graph.getData())
    {
        std::uint64_t edge_count = vertex.adj.size();
        if (!writeValue(out,edge_count)) return false;

        for (const Edge& edge : vertex.adj)
        {
            std::int32_t destination = edge.destination;
            std::int32_t speed_limit =edge.speed_limit;


            if (!writeValue(out,destination)) return false;
            if (!writeValue(out,edge.distance)) return false;
            if (!writeValue(out,edge.base_travel_time)) return false;
            if (!writeValue(out,speed_limit)) return false;
            if (!writeString(out,edge.road_name)) return false;
            if (!writeString(out,edge.road_ref)) return false;

        }
    }
    return static_cast<bool>(out);

}


bool loadGraphCache(const std::string& filename, Graph& graph)
{
    std::ifstream in(filename,std::ios::binary);
    if (!in) return false;

    std::uint32_t magic = 0;
    std::uint32_t version = 0;
    std::uint64_t vertex_count = 0;


    if (!readValue(in,magic) || magic != CACHE_MAGIC) return false;
    if (!readValue(in,version) || version != CACHE_VERSION) return false;
    if (!readValue(in,vertex_count) || vertex_count > 10000000) return false;

    Graph loaded;

    for(std::uint64_t i= 0; i < vertex_count; ++i)
    {
        std::string name;
        double latitude =0;
        double longitude =0;

        if (!readString(in,name)) return false;
        if(!readValue(in,latitude)) return false;
        if (!readValue(in,longitude)) return false;


        if (loaded.addVertex(name,latitude,longitude) != static_cast<int>(i)) return false;

    }

    for (std::uint64_t i= 0; i < vertex_count; ++i)
    {
        std::uint64_t edge_count =0;
        if (!readValue(in,edge_count) || edge_count > 1000000) return false;


        for (std::uint64_t j =0;j < edge_count; ++j)
        {
            std::int32_t destination =-1;
            std::int32_t speed_limit =0;
            double distance = 0;
            double travel_time = 0;
            std::string road_name;
            std::string road_ref;


            if (!readValue(in,destination)) return false;
            if (!readValue(in,distance)) return false;
            if (!readValue(in,travel_time)) return false;
            if (!readValue(in,speed_limit)) return false;
            if (!readString(in,road_name)) return false;
            if (!readString(in,road_ref)) return false;

            if (destination  < 0 || static_cast<std::uint64_t>(destination) >= vertex_count) return false;

            loaded.addEdge(static_cast<int>(i),destination,distance,travel_time,speed_limit,road_name,road_ref);
        }
    }

    graph = std::move(loaded);
    return true;


}