/* libncnn_yolov5.so of stock 1.1.8.0, 0x26fcc-0x28124: where the printed part lies in the camera's picture, by the G-code. The names it exports are
   stock's, the others and the file's were chosen here. GPLv3. */
#include "gcode_rect.h"

#include <algorithm>
#include <fstream>
#include <iostream>

// The box of the printed part, as the slicer writes it into the file: x, y and z of its lower corner, then of its upper one.
std::vector<float> parse_gcode(const std::string& path)
{
    std::vector<float> box(6, 0);
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.find(";MINX:") != std::string::npos) {
            box[0] = std::stof(line.substr(6));
        } else if (line.find(";MINY:") != std::string::npos) {
            box[1] = std::stof(line.substr(6));
        } else if (line.find(";MINZ:") != std::string::npos) {
            box[2] = std::stof(line.substr(6));
        } else if (line.find(";MAXX:") != std::string::npos) {
            box[3] = std::stof(line.substr(6));
        } else if (line.find(";MAXY:") != std::string::npos) {
            box[4] = std::stof(line.substr(6));
        } else if (line.find(";MAXZ:") != std::string::npos) {
            box[5] = std::stof(line.substr(6));
            break;
        }
    }
    return box;
}

cv::Point2f project_points(const std::vector<cv::Point3f>& points, const cv::Mat& rvec, const cv::Mat& tvec, const cv::Mat& camera_matrix, const cv::Mat& distortion)
{
    std::vector<cv::Point2f> projected;
    cv::projectPoints(points, rvec, tvec, camera_matrix, distortion, projected);
    return projected[0];
}

// The calibration picture shows a board with 11 x 8 corners, 15 mm apart, the first at 25, 47.5 on the plate.
void coefficients_read(const std::string& path, cv::Mat& camera_matrix, cv::Mat& distortion, cv::Mat& rvec, cv::Mat& tvec)
{
    int image_height, image_width;
    std::vector<cv::Point2f> image_points;
    std::vector<std::vector<cv::Point2f>> all_points;
    cv::FileStorage fs(path, cv::FileStorage::READ);
    if (!fs.isOpened()) {
        std::cerr << "File cannot be opened: " << path << std::endl;
        return;
    }
    fs["camera_matrix"] >> camera_matrix;
    fs["distortion_coefficients"] >> distortion;
    fs["image_height"] >> image_height;
    fs["image_width"] >> image_width;
    cv::Mat points;
    fs["first_image_point"] >> points;
    for (int i = 0; i < points.rows; i++)
        image_points.emplace_back(cv::Point2f(points.at<double>(i, 0), points.at<double>(i, 1)));
    fs.release();

    std::vector<cv::Point3f> object_points;
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 11; j++)
            object_points.push_back(cv::Point3f(j * 15 + 25.0f, i * 15 + 47.5f, 0));
    }
    cv::solvePnP(object_points, image_points, camera_matrix, distortion, rvec, tvec);
}

static int clip(int value, int low, int high)
{
    return MAX(low, MIN(value, high));
}

void getRect_by_gcode(const std::string& gcode_path, const std::string& calib_path, float z_height, cv::Mat& image, cv::Point& top_left, cv::Point& bottom_right)
{
    std::vector<float> box = parse_gcode(gcode_path);
    float min_x = box[0];
    float min_y = box[1];
    float max_x = box[3];
    float max_y = box[4];
    cv::Mat camera_matrix, distortion, rvec, tvec;
    coefficients_read(calib_path, camera_matrix, distortion, rvec, tvec);
    tvec.at<double>(1, 0) = -tvec.at<double>(1, 0);
    int cols = image.cols;
    int rows = image.rows;
    int x1, x2, y2;
    if ((min_x == 0) & (max_x == 0) & (min_y == 0) & (max_y == 0)) {
        x1 = 0;
        x2 = cols - 1;
        y2 = rows - 1;
    } else {
        cv::Point first = project_points({cv::Point3f((int)min_x, (int)min_y, (int)z_height)}, rvec, tvec, camera_matrix, distortion);
        cv::Point second = project_points({cv::Point3f((int)max_x, (int)max_y, (int)z_height)}, rvec, tvec, camera_matrix, distortion);
        x1 = first.x;
        x2 = second.x;
        y2 = second.y;
    }
    int width = x2 - x1;
    if (width < 640) {
        x1 = x1 - (640 - width) / 2.0;
        x2 = x2 + (640 - width) / 2.0;
    }
    top_left.x = x1;
    top_left.y = 0;
    bottom_right.x = x2;
    bottom_right.y = std::max(y2, 320);
    top_left.x = clip(top_left.x, 0, cols - 1);
    top_left.y = clip(top_left.y, 0, rows - 1);
    bottom_right.x = clip(bottom_right.x, 0, cols - 1);
    bottom_right.y = clip(bottom_right.y, 0, rows - 1);
    image = image(cv::Rect(top_left, bottom_right));
}
