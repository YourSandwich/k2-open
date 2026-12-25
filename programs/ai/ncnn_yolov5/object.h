/* libncnn_yolov5.so of stock 1.1.8.0, 0x1c1f0-0x3a174: one thing found in a picture, after ncnn's examples/yolov5.cpp (LICENSE.ncnn). GPLv3. */
#pragma once
#include <opencv2/opencv.hpp>

struct Object {
    cv::Rect_<float> rect;
    int label;
    float prob;
    float score;
    int platform;
};
