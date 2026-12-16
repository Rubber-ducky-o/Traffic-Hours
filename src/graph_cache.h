#ifndef GRAPH_CACHE_H
#define GRAPH_CACHE_H
#include <string>
#include "Graph.h"

bool saveGraphCache(const std::string& filename, const Graph& graph);
bool loadGraphCache(const std::string& filename, Graph& graph);



#endif