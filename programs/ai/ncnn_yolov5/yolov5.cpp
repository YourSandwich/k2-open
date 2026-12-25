/* libncnn_yolov5.so of stock 1.1.8.0, 0x1db50-0x26fcc: the detectors that run a network. Follows ncnn's examples/yolov5.cpp and yolov5_pnnx.cpp,
   copyright 2020 Tencent, BSD-3-Clause: LICENSE.ncnn. The names it exports are stock's. The changes are GPLv3. */
#include "yolov5.h"
#include "image_utils.h"
#include "platform_det.h"
#include "platform_seg.h"

#include "layer.h"
#include "net.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <iostream>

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

// The network for waste has a sixth value for each anchor, behind those of all three.
static void generate_proposals_waste(const ncnn::Mat& anchors, int stride, const ncnn::Mat&, const ncnn::Mat& feat_blob, float prob_threshold, std::vector<Object>& objects)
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

static void generate_proposals(const ncnn::Mat& anchors, int stride, const ncnn::Mat& in_pad, const ncnn::Mat& feat_blob, float prob_threshold, std::vector<Object>& objects)
{
    const int num_grid = feat_blob.h;

    int num_grid_x;
    int num_grid_y;
    if (in_pad.w > in_pad.h)
    {
        num_grid_x = in_pad.w / stride;
        num_grid_y = num_grid / num_grid_x;
    }
    else
    {
        num_grid_y = in_pad.h / stride;
        num_grid_x = num_grid / num_grid_y;
    }

    const int num_class = feat_blob.w - 5;

    const int num_anchors = anchors.w / 2;

    for (int q = 0; q < num_anchors; q++)
    {
        const float anchor_w = anchors[q * 2];
        const float anchor_h = anchors[q * 2 + 1];

        const ncnn::Mat feat = feat_blob.channel(q);

        for (int i = 0; i < num_grid_y; i++)
        {
            for (int j = 0; j < num_grid_x; j++)
            {
                const float* featptr = feat.row(i * num_grid_x + j);
                float box_confidence = sigmoid(featptr[4]);
                if (box_confidence >= prob_threshold)
                {
                    int class_index = 0;
                    float class_score = -FLT_MAX;
                    for (int k = 0; k < num_class; k++)
                    {
                        float score = featptr[5 + k];
                        if (score > class_score)
                        {
                            class_index = k;
                            class_score = score;
                        }
                    }
                    float confidence = box_confidence * sigmoid(class_score);
                    if (confidence >= prob_threshold)
                    {
                        float dx = sigmoid(featptr[0]);
                        float dy = sigmoid(featptr[1]);
                        float dw = sigmoid(featptr[2]);
                        float dh = sigmoid(featptr[3]);

                        float pb_cx = (dx * 2.f - 0.5f + j) * stride;
                        float pb_cy = (dy * 2.f - 0.5f + i) * stride;

                        float pb_w = pow(dw * 2.f, 2) * anchor_w;
                        float pb_h = pow(dh * 2.f, 2) * anchor_h;

                        float x0 = pb_cx - pb_w * 0.5f;
                        float y0 = pb_cy - pb_h * 0.5f;
                        float x1 = pb_cx + pb_w * 0.5f;
                        float y1 = pb_cy + pb_h * 0.5f;

                        Object obj;
                        obj.rect.x = x0;
                        obj.rect.y = y0;
                        obj.rect.width = x1 - x0;
                        obj.rect.height = y1 - y0;
                        obj.label = class_index;
                        obj.prob = confidence;

                        objects.push_back(obj);
                    }
                }
            }
        }
    }
}

// `places`: which object is the nozzle, then which is the blob.
static bool is_at_nozzle(const std::vector<Object>& objects, const std::vector<unsigned int>& places)
{
    std::vector<float> x, y, right, bottom, width, height;
    for (size_t i = 0; i < places.size(); i++) {
        const Object& obj = objects[places[i]];
        x.push_back(obj.rect.x);
        y.push_back(obj.rect.y);
        width.push_back(obj.rect.width);
        height.push_back(obj.rect.height);
    }
    if (x[0] + width[0] < x[1] || x[0] > x[1] + width[1])
        return false;
    if (y[0] > y[1])
        return false;
    return true;
}

// A blob is there when the nozzle and the blob are both seen, their boxes overlap from left to right and the blob is not above the nozzle.
static bool is_blob(const std::vector<Object>& objects, std::vector<const char*> class_names)
{
    std::vector<std::string> wanted = {"nozzle_all", "nozzle_blob"};
    std::vector<unsigned int> places;
    std::vector<std::string> names;
    for (size_t i = 0; i < objects.size(); i++)
        names.push_back(class_names[objects[i].label]);
    if (!std::all_of(wanted.begin(), wanted.end(), [&](const std::string& name) { return std::find(names.begin(), names.end(), name) != names.end(); }))
        return false;
    std::transform(wanted.begin(), wanted.end(), std::back_inserter(places), [&](const std::string& name) {
        return std::distance(names.begin(), std::find(names.begin(), names.end(), name));
    });
    return is_at_nozzle(objects, places);
}

static void detect_waste(const ncnn::Net& yolov5, const cv::Mat& bgr, std::vector<Object>& objects)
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
        generate_proposals_waste(anchors, 8, in_pad, out0, prob_threshold, objects8);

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
        generate_proposals_waste(anchors, 16, in_pad, out1, prob_threshold, objects16);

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
        generate_proposals_waste(anchors, 32, in_pad, out2, prob_threshold, objects32);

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
}

int detect_yolov5(const char* img_path, cv::Mat& bgr, std::vector<Object>& objects, const char*)
{
    auto start = std::chrono::system_clock::now();
    if (bgr.empty()) {
        bgr = cv::imread(img_path, 1);
        if (bgr.empty()) {
            fprintf(stderr, "cv::imread %s failed\n", img_path);
            return -1;
        }
    }
    int ret = cv2d::MSSIM(img_path, bgr, "");
    if (ret < 0) {
        std::cout << "waste traditional algorithms skip AI detection.\n";
        auto end = std::chrono::system_clock::now();
        auto ssim_time = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        std::cout << "MSSIM's waste time : " << ssim_time << " ms. " << std::endl;
        return -1;
    }
    auto ssim_end = std::chrono::system_clock::now();

    ncnn::Net yolov5;
    yolov5.opt.num_threads = 1;

    if (yolov5.load_param("/usr/lib/yolov5/yolov5n-waste.param"))
        exit(-1);
    if (yolov5.load_model("/usr/lib/yolov5/yolov5n-waste.bin"))
        exit(-1);

    detect_waste(yolov5, bgr, objects);

    auto end = std::chrono::system_clock::now();
    auto ssim_time = std::chrono::duration_cast<std::chrono::milliseconds>(ssim_end - start).count();
    auto ai_time = std::chrono::duration_cast<std::chrono::milliseconds>(end - ssim_end).count();
    auto all_time = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "MSSIM's waste time : " << ssim_time << " ms, AI: " << ai_time << " ms waste+AI:  " << all_time << " ms   " << std::endl;
    return 0;
}

int detect_yolov5(const cv::Mat& bgr, cv::Point3d pose, std::vector<Object>& objects, const char*)
{
    static ncnn::Net yolov5;
    static PlatformSeg platform_seg;
    static bool is_init = false;
    static bool has_config = false;
    if (!is_init) {
        yolov5.opt.lightmode = true;
        yolov5.opt.num_threads = 1;
        yolov5.opt.use_packing_layout = true;
        yolov5.opt.use_bf16_storage = false;
        yolov5.opt.openmp_blocktime = 0;
        yolov5.opt.use_winograd_convolution = false;
        yolov5.opt.use_sgemm_convolution = true;
        yolov5.opt.use_int8_inference = true;
        yolov5.opt.use_vulkan_compute = false;
        std::string config_path;
        config_path = std::string("/mnt/UDISK/creality/userdata/config/camera_calib.json");
        yolov5.load_param("/usr/lib/yolov5/yolov5n.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n.bin");
        int ret = platform_seg.read_config_file(config_path);
        has_config = ret >= 0;
        is_init = true;
    }

    const int target_size = 320;
    const float prob_threshold = 0.25f;
    const float nms_threshold = 0.45f;

    int img_w = bgr.cols;
    int img_h = bgr.rows;

    const int max_stride = 64;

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

    ex.input("images", in_pad);

    std::vector<Object> proposals;

    {
        ncnn::Mat out;
        ex.extract("output", out);

        ncnn::Mat anchors(6);
        anchors[0] = 10.f;
        anchors[1] = 13.f;
        anchors[2] = 16.f;
        anchors[3] = 30.f;
        anchors[4] = 33.f;
        anchors[5] = 23.f;

        std::vector<Object> objects8;
        generate_proposals(anchors, 8, in_pad, out, prob_threshold, objects8);

        proposals.insert(proposals.end(), objects8.begin(), objects8.end());
    }

    {
        ncnn::Mat out;
        ex.extract("353", out);

        ncnn::Mat anchors(6);
        anchors[0] = 30.f;
        anchors[1] = 61.f;
        anchors[2] = 62.f;
        anchors[3] = 45.f;
        anchors[4] = 59.f;
        anchors[5] = 119.f;

        std::vector<Object> objects16;
        generate_proposals(anchors, 16, in_pad, out, prob_threshold, objects16);

        proposals.insert(proposals.end(), objects16.begin(), objects16.end());
    }

    {
        ncnn::Mat out;
        ex.extract("367", out);

        ncnn::Mat anchors(6);
        anchors[0] = 116.f;
        anchors[1] = 90.f;
        anchors[2] = 156.f;
        anchors[3] = 198.f;
        anchors[4] = 373.f;
        anchors[5] = 326.f;

        std::vector<Object> objects32;
        generate_proposals(anchors, 32, in_pad, out, prob_threshold, objects32);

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
        objects[i].platform = 0;
    }

    if (has_config) {
        std::vector<cv::Point> contour = platform_seg.platform_board_seg(bgr, pose);
        for (size_t i = 0; i < objects.size(); i++) {
            Object obj = objects[i];
            cv::Point center(obj.rect.x + obj.rect.width * 0.5f, obj.rect.y + obj.rect.height * 0.5f);
            if (cv::pointPolygonTest(contour, center, false) >= 0)
                objects[i].platform = 1;
        }
    } else {
        for (size_t i = 0; i < objects.size(); i++)
            objects[i].platform = 1;
    }
    return 0;
}

static void decode_proposals(const ncnn::Mat& feat_blob, float prob_threshold, std::vector<Object>& objects)
{
    const int num_grid_x = feat_blob.c;
    const int num_grid_y = feat_blob.d;
    const int num_anchors = feat_blob.h;
    const int num_class = feat_blob.w - 5;
    for (int i = 0; i < num_grid_x; i++) {
        const ncnn::Mat feat = feat_blob.channel(i);
        for (int j = 0; j < num_grid_y; j++) {
            for (int k = 0; k < num_anchors; k++) {
                const float* ptr = feat.depth(j).row(k);
                float box_confidence = ptr[4];
                if (box_confidence < prob_threshold)
                    continue;
                int class_index = 0;
                float class_score = -FLT_MAX;
                for (int c = 0; c < num_class; c++) {
                    float score = ptr[5 + c];
                    if (score > class_score) {
                        class_index = c;
                        class_score = score;
                    }
                }
                float confidence = box_confidence * class_score;
                if (confidence < prob_threshold)
                    continue;
                float cx = ptr[0];
                float cy = ptr[1];
                float w = ptr[2];
                float h = ptr[3];
                Object obj;
                obj.rect.x = cx - w * 0.5f;
                obj.rect.y = cy - h * 0.5f;
                obj.rect.width = w;
                obj.rect.height = h;
                obj.label = class_index;
                obj.prob = confidence;
                obj.score = 0.f;
                objects.push_back(obj);
            }
        }
    }
}

int AIspaghettiDet(const cv::Mat& bgr, std::vector<Object>& objects, const char*)
{
    ncnn::Net yolov5;
    yolov5.clear();
    yolov5.opt.lightmode = true;
    yolov5.opt.num_threads = 1;
    yolov5.opt.use_int8_inference = true;
    ncnn::PoolAllocator blob_pool_allocator;
    blob_pool_allocator.set_size_drop_threshold(1);
    ncnn::PoolAllocator workspace_pool_allocator;
    workspace_pool_allocator.set_size_drop_threshold(1);
    yolov5.opt.blob_allocator = &blob_pool_allocator;
    yolov5.opt.workspace_allocator = &workspace_pool_allocator;
    yolov5.opt.use_winograd_convolution = false;
    yolov5.opt.use_sgemm_convolution = false;
    yolov5.opt.use_packing_layout = true;
    yolov5.opt.use_local_pool_allocator = false;

    int ret = yolov5.load_param("/usr/lib/yolov5/spaghetti.param");
    if (ret != 0) {
        std::cerr << "yolov5.load_param failed" << std::endl;
        return -1;
    }
    ret = yolov5.load_model("/usr/lib/yolov5/spaghetti.bin");
    if (ret != 0) {
        std::cerr << "yolov5.load_model failed" << std::endl;
        return -1;
    }

    const int target_w = 640;
    const int target_h = 384;
    const float prob_threshold = 0.5f;
    const float nms_threshold = 0.4f;

    if (bgr.cols <= 0 || bgr.rows <= 0) {
        std::cerr << "preProcess: invalid target size" << std::endl;
        return -1;
    }
    float scale = 1.f;
    if (bgr.cols > bgr.rows)
        scale = (float)target_w / bgr.cols;
    else
        scale = (float)target_w / bgr.rows;
    int w = bgr.cols * scale;
    int h = bgr.rows * scale;
    ncnn::Mat in = ncnn::Mat::from_pixels_resize(bgr.data, ncnn::Mat::PIXEL_BGR2RGB, bgr.cols, bgr.rows, w, h);
    if (in.empty()) {
        std::cerr << "ncnn::Mat::from_pixels_resize failed." << std::endl;
        return -1;
    }
    int wpad = target_w - w;
    int hpad = target_h - h;
    int wcut = wpad < 0 ? -wpad : 0;
    int hcut = hpad < 0 ? -hpad : 0;
    ncnn::Mat in_cut = in;
    if (wpad < 0 || hpad < 0) {
        int left = wcut / 2;
        int right = wcut - left;
        int top = hcut / 2;
        int bottom = hcut - top;
        ncnn::copy_cut_border(in, in_cut, top, bottom, left, right);
        if (in_cut.empty()) {
            std::cerr << "cut border failed" << std::endl;
            return -1;
        }
    }
    wpad = target_w - in_cut.w;
    hpad = target_h - in_cut.h;
    if (wpad < 0 || hpad < 0) {
        std::cerr << "invalid aligned size [" << in_cut.w << ", " << in_cut.h << "], target [" << target_w << ", " << target_h << "]" << std::endl;
        return -1;
    }
    ncnn::Mat in_pad;
    ncnn::copy_make_border(in_cut, in_pad, hpad / 2, hpad - hpad / 2, wpad / 2, wpad - wpad / 2, ncnn::BORDER_CONSTANT, 114.f);
    if (in_pad.empty()) {
        std::cerr << "padding failed" << std::endl;
        return -1;
    }

    const std::array<float, 3> norm_vals = {1 / 255.f, 1 / 255.f, 1 / 255.f};
    in_pad.substract_mean_normalize(0, norm_vals.data());

    ncnn::Extractor ex = yolov5.create_extractor();
    ex.input("in0", in_pad);

    std::vector<Object> proposals;
    const std::string names[3] = {"232", "250", "268"};
    for (int n = 0; n < 3; n++) {
        ncnn::Mat out;
        ex.extract(names[n].c_str(), out);
        std::vector<Object> found;
        decode_proposals(out, prob_threshold, found);
        proposals.insert(proposals.end(), found.begin(), found.end());
    }
    blob_pool_allocator.clear();
    workspace_pool_allocator.clear();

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

        x0 = std::max(std::min(x0, (float)(bgr.cols - 1)), 0.f);
        y0 = std::max(std::min(y0, (float)(bgr.rows - 1)), 0.f);
        x1 = std::max(std::min(x1, (float)(bgr.cols - 1)), 0.f);
        y1 = std::max(std::min(y1, (float)(bgr.rows - 1)), 0.f);

        objects[i].rect.x = x0;
        objects[i].rect.y = y0;
        objects[i].rect.width = x1 - x0;
        objects[i].rect.height = y1 - y0;
        objects[i].platform = 0;
    }
    return 0;
}

int detect_yolov5(const cv::Mat& bgr, std::vector<Object>& objects, const char* mode)
{
    if (std::string(mode).find("fault") != std::string::npos || std::string(mode).find("spaghetti") != std::string::npos ||
        std::string(mode).find("ymjc") != std::string::npos) {
        std::cout << "AIspaghettiDet" << std::endl;
        return AIspaghettiDet(bgr, objects, mode);
    }
    ncnn::Net yolov5;
    yolov5.opt.lightmode = true;
    yolov5.opt.num_threads = 1;
    yolov5.opt.use_packing_layout = false;
    yolov5.opt.use_bf16_storage = false;
    yolov5.opt.openmp_blocktime = 0;
    yolov5.opt.use_winograd_convolution = false;
    yolov5.opt.use_sgemm_convolution = false;
    yolov5.opt.use_int8_inference = true;
    yolov5.opt.use_vulkan_compute = false;

    cv::Mat image;
    int blob = 0;
    if (std::string(mode).find("ywjc") != std::string::npos) {
        yolov5.load_param("/usr/lib/yolov5/yolov5n-ywjc.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n-ywjc.bin");
    } else if (std::string(mode).find("blob") != std::string::npos) {
        yolov5.load_param("/usr/lib/yolov5/yolov5n-blob.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n-blob.bin");
        blob = 1;
    } else if (std::string(mode).find("warp") != std::string::npos) {
        yolov5.load_param("/usr/lib/yolov5/yolov5n-warp.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n-warp.bin");
    } else if (std::string(mode).find("zwjc") != std::string::npos) {
        yolov5.load_param("/usr/lib/yolov5/yolov5n-zwjc.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n-zwjc.bin");
    } else if (std::string(mode).find("waste") != std::string::npos) {
        if (yolov5.load_param("/usr/lib/yolov5/yolov5n-waste.param"))
            exit(-1);
        if (yolov5.load_model("/usr/lib/yolov5/yolov5n-waste.bin"))
            exit(-1);
    } else {
        yolov5.load_param("/usr/lib/yolov5/yolov5n.param");
        yolov5.load_model("/usr/lib/yolov5/yolov5n.bin");
    }

    const int target_size = 320;
    const float prob_threshold = 0.25f;
    const float nms_threshold = 0.45f;

    int img_w = bgr.cols;
    int img_h = bgr.rows;

    const int max_stride = 64;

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

    ncnn::Mat in;
    if (std::string(mode).find("warp") != std::string::npos) {
        cv::Mat copy = bgr.clone();
        image = copy;
        in = ncnn::Mat::from_pixels_resize(image.data, ncnn::Mat::PIXEL_BGR2RGB, img_w, img_h, w, h);
    } else {
        in = ncnn::Mat::from_pixels_resize(bgr.data, ncnn::Mat::PIXEL_BGR2RGB, img_w, img_h, w, h);
    }

    int wpad = (w + max_stride - 1) / max_stride * max_stride - w;
    int hpad = (h + max_stride - 1) / max_stride * max_stride - h;
    ncnn::Mat in_pad;
    ncnn::copy_make_border(in, in_pad, hpad / 2, hpad - hpad / 2, wpad / 2, wpad - wpad / 2, ncnn::BORDER_CONSTANT, 114.f);

    const float norm_vals[3] = {1 / 255.f, 1 / 255.f, 1 / 255.f};
    in_pad.substract_mean_normalize(0, norm_vals);

    ncnn::Extractor ex = yolov5.create_extractor();

    ex.input("images", in_pad);

    std::vector<Object> proposals;

#define PROPOSALS() \
    { \
        ncnn::Mat out; \
        ex.extract("output", out); \
        ncnn::Mat anchors(6); \
        anchors[0] = 10.f; \
        anchors[1] = 13.f; \
        anchors[2] = 16.f; \
        anchors[3] = 30.f; \
        anchors[4] = 33.f; \
        anchors[5] = 23.f; \
        std::vector<Object> objects8; \
        generate_proposals(anchors, 8, in_pad, out, prob_threshold, objects8); \
        proposals.insert(proposals.end(), objects8.begin(), objects8.end()); \
    } \
    { \
        ncnn::Mat out; \
        ex.extract("353", out); \
        ncnn::Mat anchors(6); \
        anchors[0] = 30.f; \
        anchors[1] = 61.f; \
        anchors[2] = 62.f; \
        anchors[3] = 45.f; \
        anchors[4] = 59.f; \
        anchors[5] = 119.f; \
        std::vector<Object> objects16; \
        generate_proposals(anchors, 16, in_pad, out, prob_threshold, objects16); \
        proposals.insert(proposals.end(), objects16.begin(), objects16.end()); \
    } \
    { \
        ncnn::Mat out; \
        ex.extract("367", out); \
        ncnn::Mat anchors(6); \
        anchors[0] = 116.f; \
        anchors[1] = 90.f; \
        anchors[2] = 156.f; \
        anchors[3] = 198.f; \
        anchors[4] = 373.f; \
        anchors[5] = 326.f; \
        std::vector<Object> objects32; \
        generate_proposals(anchors, 32, in_pad, out, prob_threshold, objects32); \
        proposals.insert(proposals.end(), objects32.begin(), objects32.end()); \
    }

    if (std::string(mode).find("ywjc") != std::string::npos)
    {
        PROPOSALS()
    }
    else if (std::string(mode).find("warp") != std::string::npos || std::string(mode).find("zwjc") != std::string::npos)
    {
        PROPOSALS()
    }
    else
    {
        PROPOSALS()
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

    if (blob == 1) {
        std::vector<const char*> class_names = {"nozzle_all", "nozzle_blob"};
        if (!is_blob(objects, class_names)) {
            objects.clear();
            std::cout << "blob detect false!!!\n";
        } else {
            std::cout << "blob detect successful!!!\n";
        }
    }
    return 0;
}

int detect_traditional_alg(const std::string& img_path, std::vector<Object>& objects, const std::string& mode)
{
    std::string config_path;
    if (mode == "plate") {
        config_path = "/usr/lib/yolov5/config/plate_config.json";
        DetectionInput input;
        input.image_path = img_path;
        input.config_path = config_path;
        DetectionOutput output;
        PlatformDet(input, output);
        objects = output.objects;
    }
    return 0;
}

void draw_objects(const cv::Mat& bgr, const std::vector<Object>& objects, const char* save_path, const char* mode)
{
    std::vector<const char*> class_names;
    if (std::string(mode).find("ywjc") != std::string::npos)
        class_names = {"foreign_object", "plate"};
    else if (std::string(mode).find("plate") != std::string::npos)
        class_names = {"plate-missing"};
    else if (std::string(mode).find("zwjc") != std::string::npos)
        class_names = {"dirty"};
    else if (std::string(mode).find("blob") != std::string::npos)
        class_names = {"nozzle-all", "nozzle-blob"};
    else if (std::string(mode).find("warp") != std::string::npos)
        class_names = {"warping"};
    else if (std::string(mode).find("waste") != std::string::npos)
        class_names = {"waste"};
    else if (std::string(mode).find("fault") != std::string::npos)
        class_names = {"spaghetti"};
    else
        class_names = {"nozzle-blob", "spaghetti", "stringing"};

    cv::Mat image = bgr;

    for (size_t i = 0; i < objects.size(); i++)
    {
        const Object& obj = objects[i];

        if (obj.label == 0)
            cv::rectangle(image, obj.rect, cv::Scalar(0, 255, 255), 2);
        if (obj.label == 1)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 0, 0), 2);
        if (obj.label == 2)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 255, 0), 2);
        if (obj.label == 3)
            cv::rectangle(image, obj.rect, cv::Scalar(0, 255, 0), 2);
        if (obj.label == 4)
            cv::rectangle(image, obj.rect, cv::Scalar(0, 0, 255), 2);
        if (obj.label == 5)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 0, 255), 2);
        if (obj.label == 6)
            cv::rectangle(image, obj.rect, cv::Scalar(128, 42, 42), 2);
        if (obj.label == 8)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 20, 147), 2);
        if (obj.label == 9)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 130, 71), 2);
        if (obj.label == 10)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 185, 15), 2);
        if (obj.label == 11)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 20, 147), 2);
        if (obj.label == 12)
            cv::rectangle(image, obj.rect, cv::Scalar(186, 85, 211), 2);
        if (obj.label == 13)
            cv::rectangle(image, obj.rect, cv::Scalar(255, 165, 0), 2);
        if (obj.label == 14)
            cv::rectangle(image, obj.rect, cv::Scalar(72, 118, 255), 2);
        if (obj.label == 15)
            cv::rectangle(image, obj.rect, cv::Scalar(178, 58, 238), 2);
        if (obj.label == 16)
            cv::rectangle(image, obj.rect, cv::Scalar(0, 0, 139), 2);
        if (obj.label == 17)
            cv::rectangle(image, obj.rect, cv::Scalar(0, 139, 139), 2);
        if (obj.label == 18)
            cv::rectangle(image, obj.rect, cv::Scalar(139, 0, 139), 2);
        if (obj.label == 19)
            cv::rectangle(image, obj.rect, cv::Scalar(144, 238, 144), 2);

        char text[256];
        if (std::string(mode).find("waste") != std::string::npos) {
            sprintf(text, "%s %.2f %.1f%%", class_names[obj.label], obj.score, obj.prob * 100);
            std::cout << "label: " << obj.label << " prob: " << obj.prob << " x:" << obj.rect.x << " y:" << obj.rect.y << " w:" << obj.rect.width
                      << " h:" << obj.rect.height << " score: " << obj.score << std::endl;
        } else {
            sprintf(text, "%s %.1f%%", class_names[obj.label], obj.prob * 100);
            std::cout << "label: " << obj.label << " prob: " << obj.prob << " x:" << obj.rect.x << " y:" << obj.rect.y << " w:" << obj.rect.width
                      << " h:" << obj.rect.height << std::endl;
        }

        int baseLine = 0;
        cv::Size label_size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 1.0, 1, &baseLine);

        int x = obj.rect.x;
        int y = obj.rect.y - label_size.height - baseLine;
        if (y < 0)
            y = 0;
        if (x + label_size.width > image.cols)
            x = image.cols - label_size.width;

        cv::rectangle(image, cv::Rect(cv::Point(x, y), cv::Size(label_size.width, label_size.height + baseLine)),
                      cv::Scalar(255, 255, 255), -1);

        cv::putText(image, text, cv::Point(x, y + label_size.height),
                    cv::FONT_HERSHEY_SIMPLEX, 1.0, cv::Scalar(0, 0, 0));
    }

    if (!objects.empty())
        cv::imwrite(save_path, image);
}

void get_results(const cv::Mat& bgr, const std::vector<Object>& objects, Results* results, int* count, const char* mode)
{
    std::vector<const char*> class_names;
    if (std::string(mode).find("ywjc") != std::string::npos)
        class_names = {"foreign_object", "plate"};
    else if (std::string(mode).find("zwjc") != std::string::npos)
        class_names = {"dirty"};
    else if (std::string(mode).find("blob") != std::string::npos)
        class_names = {"nozzle-all", "nozzle-blob"};
    else if (std::string(mode).find("warp") != std::string::npos)
        class_names = {"warping"};
    else if (std::string(mode).find("waste") != std::string::npos)
        class_names = {"waste"};
    else if (std::string(mode).find("fault") != std::string::npos)
        class_names = {"spaghetti"};
    else
        class_names = {"nozzle-blob", "spaghetti", "stringing"};

    cv::Mat image = bgr.clone();
    *count = objects.size();
    if (*count > 20) {
        std::cout << "picture count is too many: " << *count << std::endl;
        *count = 20;
    }
    for (size_t i = 0; i < (size_t)*count; i++) {
        const Object& obj = objects[i];
        results[i].num = obj.platform;
        results[i].re_label = obj.label;
        results[i].re_obj_rect_x = obj.rect.x;
        results[i].re_obj_rect_y = obj.rect.y;
        results[i].re_obj_rect_width = obj.rect.width;
        results[i].re_obj_rect_height = obj.rect.height;
        if (std::string(mode).find("waste") != std::string::npos) {
            results[i].re_prob = obj.score;
            std::cout << "label: " << obj.label << " prob: " << obj.score << " x:" << obj.rect.x << " y:" << obj.rect.y << " w:" << obj.rect.width
                      << " h:" << obj.rect.height << " platform:" << 0 << std::endl;
        } else {
            results[i].re_prob = obj.prob;
            std::cout << "label: " << obj.label << " prob: " << obj.prob << " x:" << obj.rect.x << " y:" << obj.rect.y << " w:" << obj.rect.width
                      << " h:" << obj.rect.height << " platform:" << obj.platform << std::endl;
        }
    }
}
