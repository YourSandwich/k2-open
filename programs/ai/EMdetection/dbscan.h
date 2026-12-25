/* EMdetection of stock 1.1.8.0, 0x2f7a0-0x33374: the clustering of github.com/james-yoo/DBSCAN, copyright 2018 james.yookh, MIT:
   LICENSE.DBSCAN, changed by Creality to points in the plane. The changes are GPLv3. */
#pragma once

#include <vector>

#include <opencv2/opencv.hpp>

#define UNCLASSIFIED -1
#define NOISE -2
#define SUCCESS 0
#define FAILURE -3

struct ClusterPoint {
    float x;
    float y;
    int clusterID = UNCLASSIFIED;
};

class DBSCAN {
public:
    DBSCAN(unsigned int minPts, float eps, std::vector<ClusterPoint>& points);
    ~DBSCAN() {}

    int run(std::vector<ClusterPoint>& points, std::vector<ClusterPoint>& centers);

private:
    static void calculateCenters(int count, std::vector<ClusterPoint>& points, std::vector<ClusterPoint>& centers);
    int expandCluster(ClusterPoint point, int clusterID);
    std::vector<int> calculateCluster(ClusterPoint point);
    double calculateDistance(const ClusterPoint& pointCore, const ClusterPoint& pointTarget);

    std::vector<ClusterPoint> m_points;
    std::vector<ClusterPoint> m_centers;
    unsigned int m_pointSize;
    unsigned int m_minPoints;
    float m_epsilon;
};
