/* libncnn_yolov5.so of stock 1.1.8.0, 0x38328-0x3a174: the edge of the plate in the camera's picture, by the camera's calibration. The names it
   exports are stock's, the others and the file's were chosen here. GPLv3. */
#include "platform_seg.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

#include <opencv2/calib3d.hpp>

PlatformSeg::PlatformSeg() : edges({{0, 1}, {1, 3}, {3, 2}, {2, 0}}) {}

PlatformSeg::~PlatformSeg() {}

int PlatformSeg::read_config_file(std::string path)
{
    try {
        cv::FileStorage file(path, cv::FileStorage::READ);
        if (!file.isOpened()) {
            std::cout << "Failed to open file: " << path << std::endl;
            return -1;
        }
        file["camera_matrix"] >> camera_matrix;
        file["dist_coeffs"] >> dist_coeffs;
        file["rvec"] >> rvec;
        file["tvec"] >> tvec;
        file.release();
        if (camera_matrix.empty() || dist_coeffs.empty() || rvec.empty() || tvec.empty()) {
            std::cout << "Loaded matrices are empty!" << std::endl;
            return -1;
        }
        return 0;
    } catch (const cv::Exception& e) {
        std::cerr << "Exception while loading file: " << e.what() << std::endl;
        return -1;
    }
}

std::vector<cv::Point> PlatformSeg::platform_board_seg(const cv::Mat& image, cv::Point3d position)
{
    cv::Size size = image.size();
    double x = plate_x;
    double y = plate_y - position.y;
    double z = -position.z;
    std::vector<cv::Point3d> corners;
    corners.push_back(cv::Point3d(x, y, z));
    corners.push_back(cv::Point3d(x + plate_width, y, z));
    corners.push_back(cv::Point3d(x, y + plate_height, z));
    corners.push_back(cv::Point3d(x + plate_width, y + plate_height, z));
    std::vector<cv::Point> outline = square_projection(size, corners, camera_matrix, dist_coeffs, rvec, tvec, 1000, 100, 55, 1.5);
    std::cout << "dst_pts size: " << outline.size() << std::endl;
    return outline;
}

std::vector<cv::Point> PlatformSeg::square_projection(cv::Size size, std::vector<cv::Point3d> corners, cv::Mat& camera_matrix, cv::Mat& dist_coeffs,
    cv::Mat& rvec, cv::Mat& tvec, int samples, double view_x, double view_y, double margin)
{
    double half_x = view_x / 2 * margin;
    double half_y = view_y / 2 * margin;
    cv::Mat rotation;
    cv::Rodrigues(rvec, rotation);
    cv::Mat shift = tvec.reshape(1, 3);
    std::vector<std::vector<cv::Point>> lines;
    for (const auto& edge : edges) {
        const cv::Point3d& a = corners[edge.first];
        const cv::Point3d& b = corners[edge.second];
        std::vector<cv::Point3d> points;
        for (int i = 0; i < samples; i++) {
            double part = (double)i / (samples - 1);
            cv::Point3d point = (1 - part) * a + part * b;
            points.push_back(point);
        }
        std::vector<cv::Point3d> visible;
        for (const auto& point : points) {
            cv::Mat world = (cv::Mat_<double>(3, 1) << point.x, point.y, point.z);
            cv::Mat camera = rotation * world + shift;
            double z = camera.at<double>(2);
            if (z == 0)
                continue;
            double x = camera.at<double>(0);
            double y = camera.at<double>(1);
            double angle_x = atan2(x, z) * 180.0 / CV_PI;
            double angle_y = atan2(y, z) * 180.0 / CV_PI;
            if (angle_x <= half_x && angle_y <= half_y)
                visible.push_back(point);
        }
        if (visible.empty())
            continue;
        std::vector<cv::Point2d> projected;
        cv::fisheye::projectPoints(visible, projected, rvec, tvec, camera_matrix, dist_coeffs);
        std::vector<cv::Point> line;
        for (const auto& point : projected) {
            int x = std::round(point.x);
            int y = std::round(point.y);
            if (x >= 0 && x < size.width && y >= 0 && y < size.height)
                line.push_back(cv::Point(x, y));
        }
        if (line.empty())
            continue;
        if (!lines.empty()) {
            cv::Point from = lines.back().back();
            cv::Point to = line.front();
            std::vector<cv::Point> corner = connect_across_boundary(from, to, size.width, size.height, 2);
            if (!corner.empty())
                lines.push_back(corner);
        }
        lines.push_back(line);
    }
    if (!lines.empty()) {
        cv::Point from = lines.back().back();
        cv::Point to = lines.front().front();
        std::vector<cv::Point> corner = connect_across_boundary(from, to, size.width, size.height, 2);
        if (!corner.empty())
            lines.push_back(corner);
    }
    std::vector<cv::Point> outline;
    for (auto& line : lines)
        outline.insert(outline.end(), line.begin(), line.end());
    return outline;
}

// The corners of the picture that a line passes when it leaves on one side and comes back on another.
std::vector<cv::Point> PlatformSeg::connect_across_boundary(const cv::Point& from, const cv::Point& to, int width, int height, int near)
{
    std::vector<cv::Point> corners;
    auto left = [&](int x) { return std::abs(x) < near; };
    auto right = [&](int x) { return std::abs(x - (width - 1)) < near; };
    auto top = [&](int y) { return std::abs(y) < near; };
    auto bottom = [&](int y) { return std::abs(y - (height - 1)) < near; };
    if ((left(from.x) || right(from.x)) && (top(to.y) || bottom(to.y))) {
        int x = left(from.x) ? 0 : width - 1;
        int y = top(to.y) ? 0 : height - 1;
        corners.push_back(cv::Point(x, y));
    } else if ((top(from.y) || bottom(from.y)) && (left(to.x) || right(to.x))) {
        int x = left(to.x) ? 0 : width - 1;
        int y = top(from.y) ? 0 : height - 1;
        corners.push_back(cv::Point(x, y));
    } else if (left(to.x) && right(from.x)) {
        corners.push_back(cv::Point(width - 1, height - 1));
        corners.push_back(cv::Point(0, height - 1));
    } else if (right(to.x) && left(from.x)) {
        corners.push_back(cv::Point(0, height - 1));
        corners.push_back(cv::Point(width - 1, height - 1));
    }
    return corners;
}
