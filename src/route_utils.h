#ifndef ROUTE_UTILS_H
#define ROUTE_UTILS_H

#include <string>
#include <cctype>

inline std::string normalizeRoute(const std::string& route)
{
    std::string normal;

    for (char c : route)
    {
        if (std::isdigit(static_cast<unsigned char>(c)))
        {
            normal +=c;

        }
    }
    return normal;
}

#endif