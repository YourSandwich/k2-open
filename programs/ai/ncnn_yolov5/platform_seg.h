/* libncnn_yolov5.so of stock 1.1.8.0, 0x38328-0x3a174: the edge of the plate in the camera's picture, by the camera's calibration. The names it
   exports are stock's, the others and the file's were chosen here. GPLv3. */
#pragma once
#include <opencv2/core.hpp>

#include <string>
#include <utility>
#include <vector>

// Where the edge of the print plate lies in the camera's picture: four lines between its corners, seen through the fisheye lens.
class PlatformSeg {
public:
    PlatformSeg();
    ~PlatformSeg();
    int read_config_file(std::string path);
    std::vector<cv::Point> platform_board_seg(const cv::Mat& image, cv::Point3d position);
    std::vector<cv::Point> square_projection(cv::Size size, std::vector<cv::Point3d> corners, cv::Mat& camera_matrix, cv::Mat& dist_coeffs,
        cv::Mat& rvec, cv::Mat& tvec, int samples, double view_x, double view_y, double margin);
    std::vector<cv::Point> connect_across_boundary(const cv::Point& from, const cv::Point& to, int width, int height, int near);

private:
    cv::Mat camera_matrix;
    cv::Mat dist_coeffs;
    cv::Mat rvec;
    cv::Mat tvec;
    int plate_width = 265;
    int plate_height = 270;
    double plate_x = -2.5;
    double plate_y = -2.5;
    std::vector<std::pair<int, int>> edges;
};
