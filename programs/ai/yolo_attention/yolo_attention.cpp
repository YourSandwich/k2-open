/* yolo_attention of stock 1.1.8.0, 0x199c0-0x28874: finds the best line of the pressure advance test. The network's part follows ncnn's
   examples/yolov5.cpp, copyright 2020 Tencent, BSD-3-Clause: ncnn_yolov5/LICENSE.ncnn. Names were chosen here. The changes are GPLv3. */
#include "decide.h"
#include "object.h"

#include "layer.h"
#include "net.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <numeric>
#include <regex>
#include <sstream>

static bool debug_mode;

static inline float intersection_area(const Object& a, const Object& b)
{
    cv::Rect_<float> inter = a.rect & b.rect;
    return inter.area();
}

static void qsort_descent_inplace(std::vector<Object>& faceobjects, int left, int right)
{
    int i = left;
    int j = right;
    float p = faceobjects[(left + right) / 2].prob;

    while (i <= j)
    {
        while (faceobjects[i].prob > p)
            i++;

        while (faceobjects[j].prob < p)
            j--;

        if (i <= j)
        {
            std::swap(faceobjects[i], faceobjects[j]);

            i++;
            j--;
        }
    }

    #pragma omp parallel sections
    {
        #pragma omp section
        {
            if (left < j) qsort_descent_inplace(faceobjects, left, j);
        }
        #pragma omp section
        {
            if (i < right) qsort_descent_inplace(faceobjects, i, right);
        }
    }
}

static void qsort_descent_inplace(std::vector<Object>& faceobjects)
{
    if (faceobjects.empty())
        return;

    qsort_descent_inplace(faceobjects, 0, faceobjects.size() - 1);
}

static void nms_sorted_bboxes(const std::vector<Object>& faceobjects, std::vector<int>& picked, float nms_threshold, bool agnostic = false)
{
    picked.clear();

    const int n = faceobjects.size();

    std::vector<float> areas(n);
    for (int i = 0; i < n; i++)
    {
        areas[i] = faceobjects[i].rect.area();
    }

    for (int i = 0; i < n; i++)
    {
        const Object& a = faceobjects[i];

        int keep = 1;
        for (int j = 0; j < (int)picked.size(); j++)
        {
            const Object& b = faceobjects[picked[j]];

            if (!agnostic && a.label != b.label)
                continue;

            float inter_area = intersection_area(a, b);
            float union_area = areas[i] + areas[picked[j]] - inter_area;
            if (inter_area / union_area > nms_threshold)
                keep = 0;
        }

        if (keep)
            picked.push_back(i);
    }
}

static inline float sigmoid(float x)
{
    return static_cast<float>(1.f / (1.f + exp(-x)));
}

static void generate_proposals(const ncnn::Mat& anchors, int stride, const ncnn::Mat&, const ncnn::Mat& feat_blob, float prob_threshold, std::vector<Object>& objects)
{
    const int num_grid_x = feat_blob.w;
    const int num_grid_y = feat_blob.h;

    const int num_anchors = anchors.w / 2;

    const int num_class = feat_blob.c / num_anchors - 6;

    const int feat_offset = num_class + 5;

    for (int q = 0; q < num_anchors; q++)
    {
        const float anchor_w = anchors[q * 2];
        const float anchor_h = anchors[q * 2 + 1];

        for (int i = 0; i < num_grid_y; i++)
        {
            for (int j = 0; j < num_grid_x; j++)
            {
                int class_index = 0;
                float class_score = -FLT_MAX;
                for (int k = 0; k < num_class; k++)
                {
                    float score = feat_blob.channel(q * feat_offset + 5 + k).row(i)[j];
                    if (score > class_score)
                    {
                        class_index = k;
                        class_score = score;
                    }
                }

                float box_score = feat_blob.channel(q * feat_offset + 4).row(i)[j];

                float confidence = sigmoid(box_score) * sigmoid(class_score);

                if (confidence < prob_threshold)
                    continue;

                float dx = sigmoid(feat_blob.channel(q * feat_offset + 0).row(i)[j]);
                float dy = sigmoid(feat_blob.channel(q * feat_offset + 1).row(i)[j]);
                float dw = sigmoid(feat_blob.channel(q * feat_offset + 2).row(i)[j]);
                float dh = sigmoid(feat_blob.channel(q * feat_offset + 3).row(i)[j]);

                float pb_cx = (dx * 2.f - 0.5f + j) * stride;
                float pb_cy = (dy * 2.f - 0.5f + i) * stride;

                float pb_w = pow(dw * 2.f, 2) * anchor_w;
                float pb_h = pow(dh * 2.f, 2) * anchor_h;

                float x0 = pb_cx - pb_w * 0.5f;
                float y0 = pb_cy - pb_h * 0.5f;
                float x1 = pb_cx + pb_w * 0.5f;
                float y1 = pb_cy + pb_h * 0.5f;

                float ratio = sigmoid(feat_blob.channel(3 * feat_offset + q).row(i)[j]);

                Object obj;
                obj.rect.x = x0;
                obj.rect.y = y0;
                obj.rect.width = x1 - x0;
                obj.rect.height = y1 - y0;
                obj.label = class_index;
                obj.prob = confidence;
                obj.score = ratio;

                objects.push_back(obj);
            }
        }
    }
}

int detect(const cv::Mat& bgr, std::vector<Object>& objects, const ncnn::Net& yolov5)
{
    const int target_size = 416;
    const float prob_threshold = 0.25f;
    const float nms_threshold = 0.45f;

    int img_w = bgr.cols;
    int img_h = bgr.rows;

    const int max_stride = 32;

    int w = img_w;
    int h = img_h;
    float scale = 1.f;
    if (w > h)
    {
        scale = (float)target_size / w;
        w = target_size;
        h = h * scale;
    }
    else
    {
        scale = (float)target_size / h;
        h = target_size;
        w = w * scale;
    }

    ncnn::Mat in = ncnn::Mat::from_pixels_resize(bgr.data, ncnn::Mat::PIXEL_BGR2RGB, img_w, img_h, w, h);

    int wpad = (w + max_stride - 1) / max_stride * max_stride - w;
    int hpad = (h + max_stride - 1) / max_stride * max_stride - h;
    ncnn::Mat in_pad;
    ncnn::copy_make_border(in, in_pad, hpad / 2, hpad - hpad / 2, wpad / 2, wpad - wpad / 2, ncnn::BORDER_CONSTANT, 114.f);

    const float norm_vals[3] = {1 / 255.f, 1 / 255.f, 1 / 255.f};
    in_pad.substract_mean_normalize(0, norm_vals);

    ncnn::Extractor ex = yolov5.create_extractor();

    ex.input("in0", in_pad);

    ncnn::Mat out0, out1, out2;
    ex.extract("out0", out0);
    ex.extract("out1", out1);
    ex.extract("out2", out2);

    std::vector<Object> proposals;

    {
        ncnn::Mat anchors(6);
        anchors[0] = 10.f;
        anchors[1] = 13.f;
        anchors[2] = 16.f;
        anchors[3] = 30.f;
        anchors[4] = 33.f;
        anchors[5] = 23.f;

        std::vector<Object> objects8;
        generate_proposals(anchors, 8, in_pad, out0, prob_threshold, objects8);

        proposals.insert(proposals.end(), objects8.begin(), objects8.end());
    }

    {
        ncnn::Mat anchors(6);
        anchors[0] = 30.f;
        anchors[1] = 61.f;
        anchors[2] = 62.f;
        anchors[3] = 45.f;
        anchors[4] = 59.f;
        anchors[5] = 119.f;

        std::vector<Object> objects16;
        generate_proposals(anchors, 16, in_pad, out1, prob_threshold, objects16);

        proposals.insert(proposals.end(), objects16.begin(), objects16.end());
    }

    {
        ncnn::Mat anchors(6);
        anchors[0] = 116.f;
        anchors[1] = 90.f;
        anchors[2] = 156.f;
        anchors[3] = 198.f;
        anchors[4] = 373.f;
        anchors[5] = 326.f;

        std::vector<Object> objects32;
        generate_proposals(anchors, 32, in_pad, out2, prob_threshold, objects32);

        proposals.insert(proposals.end(), objects32.begin(), objects32.end());
    }

    qsort_descent_inplace(proposals);

    std::vector<int> picked;
    nms_sorted_bboxes(proposals, picked, nms_threshold);

    int count = picked.size();

    objects.resize(count);
    for (int i = 0; i < count; i++)
    {
        objects[i] = proposals[picked[i]];

        float x0 = (objects[i].rect.x - (wpad / 2)) / scale;
        float y0 = (objects[i].rect.y - (hpad / 2)) / scale;
        float x1 = (objects[i].rect.x + objects[i].rect.width - (wpad / 2)) / scale;
        float y1 = (objects[i].rect.y + objects[i].rect.height - (hpad / 2)) / scale;

        x0 = std::max(std::min(x0, (float)(img_w - 1)), 0.f);
        y0 = std::max(std::min(y0, (float)(img_h - 1)), 0.f);
        x1 = std::max(std::min(x1, (float)(img_w - 1)), 0.f);
        y1 = std::max(std::min(y1, (float)(img_h - 1)), 0.f);

        objects[i].rect.x = x0;
        objects[i].rect.y = y0;
        objects[i].rect.width = x1 - x0;
        objects[i].rect.height = y1 - y0;
    }
    if (debug_mode)
        std::cout << "Detect over" << std::endl;
    return 0;
}

static std::string file_name(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos)
        return path.substr(pos + 1);
    return "";
}

static std::string file_folder(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos)
        return path.substr(0, pos);
    return "";
}

static bool from_left(const Object& a, const Object& b)
{
    return a.rect.x < b.rect.x;
}

static bool from_right(const Object& a, const Object& b)
{
    return a.rect.x > b.rect.x;
}

// Keeps one mark per line of the test print and writes them, as parts of the picture, to labels/ beside it.
void save_marks(const cv::Mat& bgr, std::vector<Object>& objects, const char* path, const char* type)
{
    std::string name = file_name(path);
    std::string folder = file_folder(path);
    std::string draw_path = folder + "/draw/" + name;
    std::string label_name = name;
    std::string ending = ".txt";
    size_t pos = label_name.find(".jpg");
    if (pos != std::string::npos)
        label_name.replace(pos, 4, ending);
    std::string label_path = folder + "/labels/" + label_name;

    cv::Mat image = bgr.clone();
    if (strcmp(type, "F008") == 0)
        std::sort(objects.begin(), objects.end(), from_left);
    else
        std::sort(objects.begin(), objects.end(), from_right);
    objects.erase(std::remove_if(objects.begin(), objects.end(), [](const Object& obj) { return obj.rect.width > 150; }), objects.end());
    for (size_t i = 1; i < objects.size(); i++) {
        if (std::abs(objects[i].rect.x - objects[i - 1].rect.x) < 70) {
            if (objects[i].prob > objects[i - 1].prob)
                objects.erase(objects.begin() + i - 1);
            else
                objects.erase(objects.begin() + i);
            i--;
        }
    }

    std::ofstream file;
    char file_path[192];
    sprintf(file_path, "%s", label_path.c_str());
    file.open(file_path, std::ios::out);
    for (size_t i = 0; i < objects.size(); i++) {
        const Object& obj = objects[i];
        if (debug_mode)
            std::cout << obj.label << " = " << std::fixed << std::setprecision(5) << obj.score << " " << obj.prob << " at " << std::fixed << std::setprecision(2) << obj.rect.x << " " << obj.rect.y << " " << obj.rect.width << " x " << obj.rect.height << std::endl;
        file << obj.label << " " << (obj.rect.x + obj.rect.width * 0.5) / 1600.0 << " " << (obj.rect.y + obj.rect.height * 0.5) / 1200.0 << " " << obj.rect.width / 1600 << " " << obj.rect.height / 1200 << " " << obj.score << "\n";
        cv::rectangle(image, obj.rect, cv::Scalar(0, 0, 255));
        char text[256];
        sprintf(text, "%s %.6f %.1f%%", "rect", obj.score, obj.prob * 100);
        int baseLine = 0;
        cv::Size label_size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 0.5, 1, &baseLine);
        int x = obj.rect.x;
        int y = obj.rect.y - label_size.height - baseLine;
        if (y < 0)
            y = 0;
        if (x + label_size.width > image.cols)
            x = image.cols - label_size.width;
        cv::rectangle(image, cv::Rect(cv::Point(x, y), cv::Size(label_size.width, label_size.height + baseLine)), cv::Scalar(0, 255, 255), -1);
        cv::putText(image, text, cv::Point(x, y + label_size.height), cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0));
    }
    file.close();
    if (debug_mode)
        cv::imwrite(draw_path, image);
}

// Where the marks score best, as the top of a bell curve five marks wide.
static int fit_peak(std::vector<double>& x, const std::vector<double>& y, double& peak, bool)
{
    if (y.size() < 4)
        return -1;
    for (int i = 0; i < y.size(); i++)
        x.push_back(i);
    int n = x.size();
    cv::Mat A = cv::Mat::zeros(n, 2, CV_64F);
    cv::Mat b = cv::Mat::zeros(n, 1, CV_64F);
    for (int i = 0; i < n; i++) {
        A.at<double>(i, 0) = 0.95;
        A.at<double>(i, 1) = x[i];
        b.at<double>(i, 0) = log(y[i]) + x[i] * x[i] / 50.0;
    }
    cv::Mat k = cv::Mat::zeros(2, 1, CV_64F);
    cv::solve(A, b, k, cv::DECOMP_QR);
    double top = k.at<double>(1) * 50.0 * 0.5;
    if (top < 0)
        top = 0;
    if (top >= n)
        top = n - 1;
    peak = top;
    return 0;
}

static int picture_number(const std::string& path)
{
    std::regex pattern("FlowIrImage(\\d+)\\.txt$");
    std::smatch match;
    if (std::regex_search(path, match, pattern))
        return std::stoi(match[1].str());
    throw std::invalid_argument("Filename does not match the expected pattern");
}

// The pictures come in rounds of five, one for each block of the test print.
static std::string block_of(std::string path)
{
    try {
        int number = picture_number(path);
        return std::to_string(number % 5);
    } catch (const std::invalid_argument& e) {
        std::cerr << e.what() << std::endl;
        return "-1";
    }
}

void load_scores(const char* path, std::map<int, std::vector<double>>& scores)
{
    std::string folder = path;
    if (strstr(path, ".jpg"))
        folder = file_folder(path);
    folder = folder + "/labels/";
    std::vector<std::string> files;
    DIR* dir = opendir(folder.c_str());
    if (dir == nullptr) {
        std::cerr << "无法打开目录：" << folder << std::endl;
        return;
    }
    while (dirent* entry = readdir(dir)) {
        if (entry->d_name[0] == '.')
            continue;
        const char* ending = strrchr(entry->d_name, '.');
        if (ending != nullptr && strcmp(ending, ".txt") == 0) {
            if (debug_mode)
                std::cout << entry->d_name << std::endl;
            files.push_back(folder + entry->d_name);
        }
    }
    closedir(dir);
    std::map<std::string, std::string> newest;
    for (const auto& file : files) {
        std::string block = block_of(file);
        if (debug_mode)
            std::cout << "substring: " << block << std::endl;
        if (block != "-1")
            newest[block] = file;
    }
    for (const auto& entry : newest) {
        const std::string& path = entry.second;
        int block = std::stoi(entry.first);
        std::vector<double> values;
        std::ifstream file(path);
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream text(line);
            std::vector<double> numbers((std::istream_iterator<double>(text)), std::istream_iterator<double>());
            if (numbers.size() >= 6)
                values.push_back(numbers[5]);
        }
        file.close();
        scores[block] = values;
    }
}

// The pressure advance the test shows: 0.02 and 0.016 more for each block, and 0.004 for each line in the best one.
float find_position(const char* path, const char*)
{
    std::map<int, std::vector<double>> scores;
    double max_score = 0;
    int best_block = 0;
    int max_line = 0;
    double best_mean = 0;
    int max_block = 0;
    load_scores(path, scores);
    for (const auto& entry : scores) {
        const std::vector<double>& values = entry.second;
        if (values.empty())
            continue;
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        int block = entry.first;
        double mean = sum / values.size();
        if (mean > best_mean) {
            best_mean = mean;
            best_block = block;
        }
        auto top = std::max_element(values.begin(), values.end());
        if (*top > max_score) {
            max_score = *top;
            max_line = std::distance(values.begin(), top);
            max_block = block;
        }
        if (debug_mode) {
            std::cout << "gauss = " << std::fixed << std::setprecision(4);
            for (double value : entry.second)
                std::cout << value << " ";
            std::cout << mean << " ";
            std::cout << std::endl;
        }
    }
    if (best_block < 0 || best_block >= 5) {
        std::cout << "End Position = -3" << std::endl;
        return -3;
    }
    std::vector<double> x;
    double mean2;
    if (fit_peak(x, scores[best_block], mean2, debug_mode) < 0) {
        std::cout << "End Position = -1" << std::endl;
        return -1;
    }
    double end_mean = 0.02 + best_block * 4.0 * 0.004 + round(mean2) * 0.004;
    if (debug_mode) {
        std::cout << "hc_max_score: " << max_block << " " << max_line << " " << max_score << " " << best_block << std::endl;
        std::cout << "inf_pa: " << 0.02 + max_block * 4.0 * 0.004 + max_line * 0.004 << std::endl;
        std::cout << "mean2 = " << mean2 << std::endl;
        std::cout << "end_mean = " << end_mean << std::endl;
    }
    std::cout << "End Position = " << end_mean << std::endl;
    return end_mean;
}

int main(int argc, char** argv)
{
    const std::string keys = "{help || Detect flow ... }"
                             "{devicepath || path to get img files eg. --devicepath=./img/ or ./img/1.jpg }"
                             "{savepath || path to save img files eg. --savepath=./img_result/ or ./img_result/1_re.jpg }"
                             "{type || device eg. F008 or k1.}"
                             "{debug |0| debugmode eg. --debug=1 or 0 }"
                             "{result |0| result eg. --result=1 or 0}"
                             "{user_data_dir || user data dir eg. --user_data_dir=/mnt/UDISK/}";
    cv::CommandLineParser parser(argc, argv, keys);
    if (parser.has("help")) {
        parser.printMessage();
        return -1;
    }
    cv::Mat image;
    std::string device_path, save_path, type, unused, user_data_dir;
    bool result = false;
    debug_mode = false;
    if (parser.has("devicepath")) {
        device_path = parser.get<std::string>("devicepath");
    } else {
        parser.printMessage();
        return -1;
    }
    if (parser.has("savepath"))
        save_path = parser.get<std::string>("savepath");
    if (parser.has("type")) {
        type = parser.get<std::string>("type");
    } else {
        parser.printMessage();
        return -1;
    }
    if (parser.has("debug")) {
        if (parser.get<int>("debug") != 0)
            debug_mode = true;
    }
    if (parser.has("result")) {
        if (parser.get<int>("result") != 0)
            result = true;
    }
    if (parser.has("user_data_dir")) {
        user_data_dir = parser.get<std::string>("user_data_dir");
    } else {
        parser.printMessage();
        return -1;
    }
    if (debug_mode) {
        std::cout << "Device Path: " << device_path << std::endl;
        std::cout << "Save Path: " << save_path << std::endl;
        std::cout << "Type: " << type << std::endl;
        std::cout << "Debug Mode: " << (debug_mode ? "Enabled" : "Disabled") << std::endl;
        std::cout << "Result: " << (result ? "Enabled" : "Disabled") << std::endl;
    }
    std::vector<Object> objects;
    ncnn::Net yolov5;
    yolov5.opt.use_vulkan_compute = true;
    if (strcmp(type.c_str(), "k1") == 0) {
        yolov5.load_param("/usr/lib/yolov5/best_ll.param");
        yolov5.load_model("/usr/lib/yolov5/best_ll.bin");
    } else if (strcmp(type.c_str(), "F008") == 0) {
        yolov5.load_param("/usr/lib/yolov5/best-ll.param");
        yolov5.load_model("/usr/lib/yolov5/best-ll.bin");
    } else {
        std::cerr << "type错误,程序中断！" << std::endl;
        abort();
    }
    if (strstr(device_path.c_str(), ".jpg") != nullptr && strstr(device_path.c_str(), "http") == nullptr) {
        image = cv::imread(device_path);
        detect(image, objects, yolov5);
        save_marks(image, objects, device_path.c_str(), type.c_str());
    } else {
        std::vector<cv::String> names;
        cv::glob(device_path, names, false);
        int count = names.size();
        if (count < 5) {
            std::cout << "img_num < 5" << std::endl;
            std::cout << "End Position = -2" << std::endl;
            return -2;
        }
        for (int i = 0; i < count; i++) {
            image = cv::imread(names[i]);
            if (debug_mode) {
                std::cout << names[i].c_str() << std::endl;
                std::cout << i << " / " << count << std::endl;
            }
            detect(image, objects, yolov5);
            save_marks(image, objects, names[i].c_str(), type.c_str());
        }
    }
    if (result) {
        float position = find_position(device_path.c_str(), type.c_str());
        ai_inference_result_decide(type.c_str(), device_path, "flowCalib", position, user_data_dir);
    }
    return 0;
}
