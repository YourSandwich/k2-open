/* EMdetection of stock 1.1.8.0, 0x2f7a0-0x33374: the clustering of github.com/james-yoo/DBSCAN, copyright 2018 james.yookh, MIT:
   LICENSE.DBSCAN, changed by Creality to points in the plane and to the centres of the clusters. The changes are GPLv3. */
#include "dbscan.h"

#include <iostream>

using namespace std;

DBSCAN::DBSCAN(unsigned int minPts, float eps, vector<ClusterPoint>& points)
{
    m_minPoints = minPts;
    m_epsilon = eps;
    m_points.assign(points.begin(), points.end());
    m_pointSize = points.size();
}

void DBSCAN::calculateCenters(int count, vector<ClusterPoint>& points, vector<ClusterPoint>& centers)
{
    int size = points.size();
    centers.clear();
    centers.resize(count);
    vector<int> counts(count, 0);
    for (int i = 0; i < size; i++) {
        if (points[i].clusterID > 0 && points[i].clusterID <= count) {
            centers[points[i].clusterID - 1].x += points[i].x;
            centers[points[i].clusterID - 1].y += points[i].y;
            counts[points[i].clusterID - 1]++;
        }
    }
    for (int i = 0; i < count; i++) {
        if (centers[i].x != 0)
            centers[i].x /= (float)counts[i];
        if (centers[i].y != 0)
            centers[i].y /= (float)counts[i];
    }
}

int DBSCAN::run(vector<ClusterPoint>& points, vector<ClusterPoint>& centers)
{
    int clusterID = 1;
    for (size_t i = 0; i < m_points.size(); i++) {
        if (m_points[i].clusterID == UNCLASSIFIED) {
            if (expandCluster(m_points[i], clusterID) != FAILURE)
                clusterID += 1;
        }
    }
    calculateCenters(clusterID, m_points, m_centers);
    points.clear();
    points.assign(m_points.begin(), m_points.end());
    centers.assign(m_centers.begin(), m_centers.end());
    m_points.clear();
    m_centers.clear();
    return 0;
}

int DBSCAN::expandCluster(ClusterPoint point, int clusterID)
{
    vector<int> clusterSeeds = calculateCluster(point);
    if (clusterSeeds.size() < m_minPoints) {
        point.clusterID = NOISE;
        return FAILURE;
    }
    int indexCorePoint = 0;
    for (int i = 0; i < (int)clusterSeeds.size(); i++) {
        m_points[clusterSeeds[i]].clusterID = clusterID;
        if (m_points[clusterSeeds[i]].x == point.x && m_points[clusterSeeds[i]].y == point.y)
            indexCorePoint = i;
    }
    for (int i = 0, n = clusterSeeds.size(); i < n; i++) {
        if (indexCorePoint == i)
            continue;
        vector<int> clusterNeighors = calculateCluster(m_points.at(clusterSeeds[i]));
        if (clusterNeighors.size() >= m_minPoints) {
            for (size_t j = 0; j < clusterNeighors.size(); j++) {
                if (m_points[clusterNeighors[j]].clusterID == UNCLASSIFIED || m_points[clusterNeighors[j]].clusterID == NOISE) {
                    if (m_points[clusterNeighors[j]].clusterID == UNCLASSIFIED) {
                        clusterSeeds.push_back(clusterNeighors[j]);
                        n = clusterSeeds.size();
                    }
                    m_points[clusterNeighors[j]].clusterID = clusterID;
                }
            }
        }
    }
    return SUCCESS;
}

vector<int> DBSCAN::calculateCluster(ClusterPoint point)
{
    vector<int> clusterIndex;
    for (int i = 0; i < (int)m_points.size(); i++) {
        if (calculateDistance(point, m_points[i]) <= m_epsilon)
            clusterIndex.push_back(i);
    }
    return clusterIndex;
}

inline double DBSCAN::calculateDistance(const ClusterPoint& pointCore, const ClusterPoint& pointTarget)
{
    return pow(pointCore.x - pointTarget.x, 2) + pow(pointCore.y - pointTarget.y, 2);
}
