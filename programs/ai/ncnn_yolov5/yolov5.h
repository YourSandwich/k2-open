/* libncnn_yolov5.so of stock 1.1.8.0, 0x1db50-0x26fcc: the detectors and what they give back. The names it exports are stock's, the others and the
   file's were chosen here. GPLv3. */
#pragma once
#include "object.h"

#include <string>
#include <vector>

// What a caller gets for each object: the box is in pixels of the picture.
struct Results {
    int num; // on the plate or not
    int re_label;
    float re_prob;
    float re_obj_rect_x;
    float re_obj_rect_y;
    float re_obj_rect_width;
    float re_obj_rect_height;
    int reserved;
};

int detect_traditional_alg(const std::string& img_path, std::vector<Object>& objects, const std::string& mode);
int detect_yolov5(const char* img_path, cv::Mat& bgr, std::vector<Object>& objects, const char* mode);
int detect_yolov5(const cv::Mat& bgr, cv::Point3d pose, std::vector<Object>& objects, const char* mode);
int detect_yolov5(const cv::Mat& bgr, std::vector<Object>& objects, const char* mode);
int AIspaghettiDet(const cv::Mat& bgr, std::vector<Object>& objects, const char* mode);
void draw_objects(const cv::Mat& bgr, const std::vector<Object>& objects, const char* save_path, const char* mode);
void get_results(const cv::Mat& bgr, const std::vector<Object>& objects, Results* results, int* count, const char* mode);
