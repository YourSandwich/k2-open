/* libncnn_yolov5.so of stock 1.1.8.0, 0x26fcc-0x28124: where the printed part lies in the camera's picture, by the G-code. The names it exports are
   stock's, the others and the file's were chosen here. GPLv3. */
#pragma once
#include <opencv2/opencv.hpp>

#include <string>
#include <vector>

std::vector<float> parse_gcode(const std::string& path);
cv::Point2f project_points(const std::vector<cv::Point3f>& points, const cv::Mat& rvec, const cv::Mat& tvec, const cv::Mat& camera_matrix, const cv::Mat& distortion);
void coefficients_read(const std::string& path, cv::Mat& camera_matrix, cv::Mat& distortion, cv::Mat& rvec, cv::Mat& tvec);
void getRect_by_gcode(const std::string& gcode_path, const std::string& calib_path, float z_height, cv::Mat& image, cv::Point& top_left, cv::Point& bottom_right);
