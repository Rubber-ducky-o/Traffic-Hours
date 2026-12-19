#include <gtest/gtest.h>
#include "Graph.h"
#include "traffic_modifier.h"
#include <cmath>



class ClosureTest : public testing::Test
{
protected:
    Graph graph;
    int a, b, c;
    void SetUp() override
    {

        a = graph.addVertex("A",33.9,-118.070);
        b = graph.addVertex("B",33.9,-118.069);
        c = graph.addVertex("C",33.9,-118.068);

        graph.addEdge(a,b,1.0,2.0,60,"Freeway","SR-91");
        graph.addEdge(b,c,1.0,2.0,60,"Freeway","SR-91");
    }

    ClosureData makeClosure(const std::vector<int>& lanes)
    {
        return ClosureData("SR-91",33.9,-118.070,33.9,-118.069,"East",lanes,4,0LL,1000LL);
    }

};

TEST_F(ClosureTest,PartialClosure)
{
    applyActiveClosures(graph,{makeClosure({1,2})},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);
    EXPECT_NEAR(graph.getEdge(b,c)->travel_time,2.0,1e-9);

}

TEST_F(ClosureTest,DuplicateClosure)
{
    auto closure = makeClosure({1,2});

    applyActiveClosures(graph,{closure,closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);

}

TEST_F(ClosureTest,OverlappingClosure)
{
    auto first = makeClosure({1,2});
    auto second = makeClosure({2,3});

    applyActiveClosures(graph,{first,second},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,8.0,1e-9);

}
TEST_F(ClosureTest,CombinedFullClosure)
{
    auto first = makeClosure({1,2});
    auto second = makeClosure({3,4});

    applyActiveClosures(graph,{first,second},500LL);

    EXPECT_TRUE(std::isinf(graph.getEdge(a,b)->travel_time));

}
TEST_F(ClosureTest,RepeatedUpdates)
{
    auto closure = makeClosure({1,2});

    applyActiveClosures(graph,{closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);

    applyActiveClosures(graph,{closure},500LL);
    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);


}
TEST_F(ClosureTest,ExpiredClosure)
{
    auto closure = makeClosure({1,2});

    applyActiveClosures(graph,{closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);

    applyActiveClosures(graph,{closure},1001LL);
    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,2.0,1e-9);


}
TEST_F(ClosureTest,PointClosure)
{
    auto closure = makeClosure({1,2});

    closure.begin_lon = -118.0695;
    closure.end_lon = -118.0695;

    applyActiveClosures(graph,{closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);
    EXPECT_NEAR(graph.getEdge(b,c)->travel_time,2.0,1e-9);


}
TEST_F(ClosureTest,BoundaryCrossing)
{
    auto closure = makeClosure({1,2});

    closure.begin_lon = -118.071;
    closure.end_lon = -118.067;

    applyActiveClosures(graph,{closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,4.0,1e-9);
    EXPECT_NEAR(graph.getEdge(b,c)->travel_time,4.0,1e-9);

}
TEST_F(ClosureTest,UnsupportedRoute)
{
    auto closure = makeClosure({1,2});

    closure.route = "I-605";

    applyActiveClosures(graph,{closure},500LL);

    EXPECT_NEAR(graph.getEdge(a,b)->travel_time,2.0,1e-9);
    EXPECT_NEAR(graph.getEdge(b,c)->travel_time,2.0,1e-9);


}
