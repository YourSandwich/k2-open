/* libncnn_yolov5.so of stock 1.1.8.0, 0x2cea8-0x303fc: comparing and saving pictures. SpecularHighlightRemoval is that of
   RealTimeSpecularHighlightRemoval by Marcio Macedo and others, public domain; MeanSSIM that of OpenCV's tutorial, BSD-3-Clause:
   LICENSE.OpenCV. The names it exports are stock's. The rest is GPLv3. */
#include "image_utils.h"
#include "file_utils.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace cv2d {

SpecularHighlightRemoval::SpecularHighlightRemoval()
{
    useSort = true;
    thPercent = 0.5;
    alpha = 3;
    beta = 0.51;
    gamma = 0.025;
}

SpecularHighlightRemoval::~SpecularHighlightRemoval()
{
    delete[] ratio;
}

void SpecularHighlightRemoval::initialize(int rows, int cols)
{
    minimumImage = cv::Mat(rows, cols, CV_8UC1);
    minimumChromaticityImage = cv::Mat::zeros(rows, cols, CV_32FC1);
    maximumChromaticityImage = cv::Mat::zeros(rows, cols, CV_32FC1);
    isLabelledImage = cv::Mat::zeros(rows, cols, CV_32FC1);
    clusterImage = cv::Mat(rows, cols, CV_32S);
    ratio = (float*)malloc(rows * cols * sizeof(float));
    maximumImage = cv::Mat(rows, cols, CV_8UC1);
    rangeImage = cv::Mat(rows, cols, CV_8UC1);
    maskImage = cv::Mat(rows, cols, CV_8UC1);
    ratioImage = cv::Mat(rows, cols, CV_32FC1);
}

int compare(const void* a, const void* b)
{
    return (*(float*)a > *(float*)b) ? 1 : ((*(float*)a == *(float*)b) ? 0 : -1);
}

cv::Mat SpecularHighlightRemoval::run(cv::Mat image)
{
    diffuseImage = image.clone();
    specularImage = image.clone();
    for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
        int red = image.ptr<unsigned char>()[pixel * 3 + 2];
        int green = image.ptr<unsigned char>()[pixel * 3 + 1];
        int blue = image.ptr<unsigned char>()[pixel * 3 + 0];
        minimumImage.ptr<unsigned char>()[pixel] = std::min(red, std::min(green, blue));
        maximumImage.ptr<unsigned char>()[pixel] = std::max(red, std::max(green, blue));
        rangeImage.ptr<unsigned char>()[pixel] = maximumImage.ptr<unsigned char>()[pixel] - minimumImage.ptr<unsigned char>()[pixel];
    }
    minimumMean = cv::mean(minimumImage);
    for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
        maskImage.ptr<unsigned char>()[pixel] = (minimumImage.ptr<unsigned char>()[pixel] > minimumMean(0)) ? 1 : 0;
        if (maskImage.ptr<unsigned char>()[pixel] == 1) {
            float redChromaticity = (int)image.ptr<unsigned char>()[pixel * 3 + 2] - (int)minimumImage.ptr<unsigned char>()[pixel] + (float)minimumMean(0);
            float greenChromaticity = (int)image.ptr<unsigned char>()[pixel * 3 + 1] - (int)minimumImage.ptr<unsigned char>()[pixel] + (float)minimumMean(0);
            float blueChromaticity = (int)image.ptr<unsigned char>()[pixel * 3 + 0] - (int)minimumImage.ptr<unsigned char>()[pixel] + (float)minimumMean(0);
            float sum = redChromaticity + greenChromaticity + blueChromaticity;
            redChromaticity /= sum;
            greenChromaticity /= sum;
            blueChromaticity /= sum;
            minimumChromaticityImage.ptr<float>()[pixel] = std::min(redChromaticity, std::min(greenChromaticity, blueChromaticity));
            maximumChromaticityImage.ptr<float>()[pixel] = std::max(redChromaticity, std::max(greenChromaticity, blueChromaticity));
        }
    }
    cv::minMaxLoc(minimumChromaticityImage, &minimumValue, &maximumMinimumValue, &minimumLocation, &maximumMinimumLocation, maskImage);
    cv::minMaxLoc(maximumChromaticityImage, 0, &maximumValue, 0, &maximumLocation, maskImage);
    for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
        if (maskImage.ptr<unsigned char>()[pixel] == 1) {
            float minimumChromaticity = minimumChromaticityImage.ptr<float>()[pixel];
            float maximumChromaticity = maximumChromaticityImage.ptr<float>()[pixel];
            float dist1 = estimateDistance(minimumChromaticity, maximumChromaticity,
                (float)minimumChromaticityImage.ptr<float>()[minimumLocation.y * image.cols + minimumLocation.x],
                (float)maximumChromaticityImage.ptr<float>()[minimumLocation.y * image.cols + minimumLocation.x]);
            float dist2 = estimateDistance(minimumChromaticity, maximumChromaticity,
                (float)minimumChromaticityImage.ptr<float>()[maximumLocation.y * image.cols + maximumLocation.x],
                (float)maximumChromaticityImage.ptr<float>()[maximumLocation.y * image.cols + maximumLocation.x]);
            float dist3 = estimateDistance(minimumChromaticity, maximumChromaticity,
                (float)minimumChromaticityImage.ptr<float>()[maximumMinimumLocation.y * image.cols + maximumMinimumLocation.x],
                (float)maximumChromaticityImage.ptr<float>()[maximumMinimumLocation.y * image.cols + maximumMinimumLocation.x]);
            if (dist1 <= dist2 && dist1 <= dist3) clusterImage.ptr<int>()[pixel] = 1;
            else if (dist2 < dist1 && dist2 < dist3) clusterImage.ptr<int>()[pixel] = 2;
            else clusterImage.ptr<int>()[pixel] = 3;
        }
    }
    for (int cluster = 1; cluster <= 3; cluster++) {
        int count = 0;
        minCenters[cluster - 1] = 0;
        maxCenters[cluster - 1] = 0;
        for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
            if (clusterImage.ptr<int>()[pixel] == cluster) {
                minCenters[cluster - 1] += minimumChromaticityImage.ptr<float>()[pixel];
                maxCenters[cluster - 1] += maximumChromaticityImage.ptr<float>()[pixel];
                count++;
            }
        }
        minCenters[cluster - 1] /= count;
        maxCenters[cluster - 1] /= count;
    }
    for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
        if (maskImage.ptr<unsigned char>()[pixel] == 1) {
            float minimumChromaticity = minimumChromaticityImage.ptr<float>()[pixel];
            float maximumChromaticity = maximumChromaticityImage.ptr<float>()[pixel];
            float dist1 = estimateDistance(minimumChromaticity, maximumChromaticity, (float)minCenters[0], (float)maxCenters[0]);
            float dist2 = estimateDistance(minimumChromaticity, maximumChromaticity, (float)minCenters[1], (float)maxCenters[1]);
            float dist3 = estimateDistance(minimumChromaticity, maximumChromaticity, (float)minCenters[2], (float)maxCenters[2]);
            if (dist1 <= dist2 && dist1 <= dist3) clusterImage.ptr<int>()[pixel] = 1;
            else if (dist2 < dist1 && dist2 < dist3) clusterImage.ptr<int>()[pixel] = 2;
            else clusterImage.ptr<int>()[pixel] = 3;
        }
    }
    int k = 3;
    for (int cluster = 1; cluster <= k; cluster++) {
        float estimatedRatio = 0;
        int index = 0;
        if (useSort) {
            for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
                if (clusterImage.ptr<int>()[pixel] == cluster && rangeImage.ptr<unsigned char>()[pixel] > minimumMean(0)) {
                    ratio[index] = (float)(int)maximumImage.ptr<unsigned char>()[pixel] / ((float)(int)rangeImage.ptr<unsigned char>()[pixel] + 1e-10);
                    index++;
                }
            }
            qsort(ratio, index, sizeof(float), compare);
            estimatedRatio = ratio[round(index * thPercent)];
        } else {
            float sumValue = 0;
            for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
                if (clusterImage.ptr<int>()[pixel] == cluster && rangeImage.ptr<unsigned char>()[pixel] > minimumMean(0)) {
                    ratio[index] = (float)(int)maximumImage.ptr<unsigned char>()[pixel] / ((float)(int)rangeImage.ptr<unsigned char>()[pixel] + 1e-10);
                    sumValue += ratio[index];
                    index++;
                }
            }
            estimatedRatio = sumValue/(float)index;
            for (int iteration = 0; iteration < alpha; iteration++) {
                int lessIndex = 0;
                int greaterIndex = 0;
                for (int idx = 0; idx < index; idx++) {
                    if (ratio[idx] > estimatedRatio) greaterIndex++;
                    else lessIndex++;
                }
                if ((float)lessIndex/(float)index > beta) estimatedRatio -= (estimatedRatio * gamma);
                else if ((float)greaterIndex/(float)index > beta) estimatedRatio += (estimatedRatio * gamma);
                else break;
            }
        }
        for (int pixel = 0; pixel < image.rows * image.cols; pixel++)
            if (clusterImage.ptr<int>()[pixel] == cluster)
                ratioImage.ptr<float>()[pixel] = estimatedRatio;
    }
    specularImage.setTo(0);
    for (int pixel = 0; pixel < image.rows * image.cols; pixel++) {
        if (maskImage.ptr<unsigned char>()[pixel] == 1) {
            int value = round((int)maximumImage.ptr<unsigned char>()[pixel] - (float)ratioImage.ptr<float>()[pixel] * (int)rangeImage.ptr<unsigned char>()[pixel]);
            for (int ch = 0; ch < 3; ch++) {
                specularImage.ptr<unsigned char>()[pixel * 3 + ch] = std::max(value, 0);
                diffuseImage.ptr<unsigned char>()[pixel * 3 + ch] = std::min(std::max(image.ptr<unsigned char>()[pixel * 3 + ch] - specularImage.ptr<unsigned char>()[pixel * 3 + ch], 0), 255);
            }
        }
    }
    return diffuseImage;
}

float SpecularHighlightRemoval::estimateDistance(float x1, float y1, float x2, float y2)
{
  return (x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2);
}

int SpecularHighlightRemoval::round(int x) {
    return (((x)>0)? (int)((float)(x)+0.5):(int)((float)(x)-0.5));
}

similarity::similarity(const char*)
{
    config.scale = 0.1;
    config.threshold = 0.8;
    config.enableAlg = true;
}

similarity* similarity::create(const char* config_path)
{
    return new similarity(config_path);
}

similarity::~similarity() {}

bool similarity::parserConfig(const char*, SSIMConfig&)
{
    return true;
}

// The mean structural similarity of each channel, as in OpenCV's tutorial.
cv::Scalar similarity::MeanSSIM(const cv::Mat& a, const cv::Mat& b)
{
    cv::Scalar mssim;
    const double C1 = 6.5025, C2 = 58.5225;
    cv::Mat I1, I2;
    a.convertTo(I1, CV_32F);
    b.convertTo(I2, CV_32F);
    cv::Mat I2_2 = I2.mul(I2);
    cv::Mat I1_2 = I1.mul(I1);
    cv::Mat I1_I2 = I1.mul(I2);
    cv::Mat mu1, mu2;
    cv::GaussianBlur(I1, mu1, cv::Size(11, 11), 1.5);
    cv::GaussianBlur(I2, mu2, cv::Size(11, 11), 1.5);
    cv::Mat mu1_2 = mu1.mul(mu1);
    cv::Mat mu2_2 = mu2.mul(mu2);
    cv::Mat mu1_mu2 = mu1.mul(mu2);
    cv::Mat sigma1_2, sigma2_2, sigma12;
    cv::GaussianBlur(I1_2, sigma1_2, cv::Size(11, 11), 1.5);
    sigma1_2 -= mu1_2;
    cv::GaussianBlur(I2_2, sigma2_2, cv::Size(11, 11), 1.5);
    sigma2_2 -= mu2_2;
    cv::GaussianBlur(I1_I2, sigma12, cv::Size(11, 11), 1.5);
    sigma12 -= mu1_mu2;
    cv::Mat t1, t2, t3;
    t1 = 2 * mu1_mu2 + C1;
    t2 = 2 * sigma12 + C2;
    t3 = t1.mul(t2);
    t1 = mu1_2 + mu2_2 + C1;
    t2 = sigma1_2 + sigma2_2 + C2;
    t1 = t1.mul(t2);
    cv::Mat ssim_map;
    cv::divide(t3, t1, ssim_map);
    mssim = cv::mean(ssim_map);
    return mssim;
}

bool similarity::run(cv::Mat cur_img, cv::Mat pre_img, cv::Scalar& ssim)
{
    cv::Mat cur, pre;
    cv::resize(cur_img, cur, cv::Size(), config.scale, config.scale);
    cv::resize(pre_img, pre, cv::Size(), config.scale, config.scale);
    ssim = MeanSSIM(cur, pre);
    if (ssim[0] < config.threshold || ssim[1] < config.threshold || ssim[2] < config.threshold)
        return false;
    return true;
}

int multiImgStitching(const std::vector<cv::Mat>& images, cv::Mat& out, int rows, int cols)
{
    if (images.empty()) {
        std::cerr << "No images provided for concatenation." << std::endl;
        return -1;
    }
    int height = images[0].rows;
    int width = images[0].cols;
    out = cv::Mat::zeros(rows * height, cols * width, images[0].type());
    int count = images.size();
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < cols; col++) {
            int i = row * cols + col;
            cv::Rect place(col * width, row * height, width, height);
            if (i < count) {
                cv::Mat image;
                cv::resize(images[i], image, cv::Size(width, height));
                image.copyTo(out(place));
            } else {
                cv::Mat image = cv::Mat::zeros(height, width, images[0].type());
                image.copyTo(out(place));
            }
        }
    }
    return 0;
}

std::string getFileExtension(const std::string& path)
{
    size_t pos = path.rfind('.');
    if (pos == std::string::npos || pos == path.size() - 1)
        return "";
    return path.substr(pos);
}

int copyFilebyPath(const char* src_path, const char* dst_path)
{
    std::ifstream in(src_path, std::ios::binary);
    if (!in) {
        std::cerr << "copyFilebyPath src_path:" << src_path << std::endl;
        return -1;
    }
    std::ofstream out(dst_path, std::ios::binary);
    if (!out) {
        std::cerr << "copyFilebyPath dst_path" << dst_path << std::endl;
        return -2;
    }
    out << in.rdbuf();
    return 0;
}

void writerStr(const std::string& path, const char* text)
{
    std::ofstream file;
    file.open(path, std::ios::app);
    if (file.is_open()) {
        std::string content = text;
        file << content << std::endl;
        file.close();
    } else {
        std::cerr << "writerStr Error: opening file: " << path << std::endl;
    }
}

// The picture ending that is part of the path, or nothing.
std::string checkImgPath(std::string path)
{
    std::vector<std::string> endings = {".jpg", ".bmp", ".dng", ".jpeg", ".mpo", ".png", ".tif", ".tiff", ".webp", ".pfm"};
    for (const auto& ending : endings) {
        if (path.find(ending) != std::string::npos)
            return ending;
    }
    return "";
}

int saveImg(std::string path, const cv::Mat& dst, std::string name)
{
    if (dst.empty()) {
        std::cerr << "saveImg: dst is empty! " << std::endl;
        return -1;
    }
    std::string out = "";
    if (!checkImgPath(path).empty())
        out = path;
    else if (!path.empty())
        out = path + "/" + name;
    else
        out = name;
    cv::imwrite(out, dst);
    return 0;
}

void imgPutText(cv::Mat& image, const char* text)
{
    cv::Scalar white(255, 255, 255);
    cv::putText(image, text, cv::Point(10, 30), cv::FONT_HERSHEY_SIMPLEX, 1, white, 2);
}

// 0: something larger than 6000 pixels lies there that is not dark; -2: nothing.
int identify_colored_objects(const cv::Mat& image)
{
    if (image.empty()) {
        std::cerr << "Error: load image is empty!" << std::endl;
        return -1;
    }
    cv::Mat hsv;
    cv::cvtColor(image, hsv, cv::COLOR_BGR2HSV);
    cv::Scalar lower(0, 0, 0);
    cv::Scalar upper(150, 255, 100);
    cv::Mat mask;
    cv::inRange(hsv, lower, upper, mask);
    cv::bitwise_not(mask, mask);
    cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
    cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, kernel);
    cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel);
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(mask, contours, cv::RETR_TREE, cv::CHAIN_APPROX_SIMPLE);
    cv::Mat result = image.clone();
    for (const auto& contour : contours) {
        if (cv::contourArea(contour) > 6000)
            return 0;
    }
    return -2;
}

bool wasteTraditionaldetect(cv::Mat image)
{
    cv::Mat small;
    cv::resize(image, small, cv::Size(), 0.2, 0.2);
    cv::Mat out;
    SpecularHighlightRemoval removal;
    removal.initialize(small.rows, small.cols);
    out = removal.run(small);
    cv::resize(out, out, image.size());
    return identify_colored_objects(out) == 0;
}

// Never set, so the compiler dropped what depends on it. That stock writes the text here is known from the calls it counted before that
// (two more joins of a path); the name of the file is not.
static bool debug = false;

static std::string folder_of(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos)
        return path.substr(0, pos);
    return "";
}

// Compares the picture with the one kept beside it: -4 the same, 0 changed, 1 nothing to compare with. The new one is kept then.
int MSSIM(const char* img_path, cv::Mat& cur_img, similarity* alg)
{
    if (cur_img.empty()) {
        if (!checkImgPath(img_path).empty()) {
            cur_img = cv::imread(img_path);
            if (cur_img.empty()) {
                printf("MSSIM: cur_img is empty: %s.", img_path);
                return -1;
            }
        } else {
            printf("MSSIM: '%s' isn't imgfile.", img_path);
            return -5;
        }
    }
    if (!alg->config.enableAlg) {
        printf("MSSIM detection enableAlg = %d.", alg->config.enableAlg);
        return 1;
    }
    cv::Mat pre_img;
    std::string folder = folder_of(img_path);
    std::string ending = getFileExtension(img_path);
    if (ending.empty())
        ending = ".bmp";
    std::string pre_path = folder + "/waste_pre_img" + ending;
    pre_img = cv::imread(pre_path);
    cv::Scalar ssim;
    if (pre_img.empty()) {
        copyFilebyPath(img_path, pre_path.c_str());
        printf("MSSIM: pre_img is empty: %s default AI detection.\n", pre_path.c_str());
        return 1;
    }
    if (pre_img.size() != cur_img.size() || pre_img.channels() != cur_img.channels()) {
        copyFilebyPath(img_path, pre_path.c_str());
        printf("MSSIM: pre_img.size() != cur_img.size() || pre_img.channels() != cur_img.channels().");
        return -3;
    }
    if (alg->run(cur_img, pre_img, ssim)) {
        std::string text = "ssim: [" + std::to_string(ssim[0]) + ", " + std::to_string(ssim[1]) + ", " + std::to_string(ssim[2]) + ", " + std::to_string(ssim[3]) + "]" + " if_match: 1.";
        std::cout << text << std::endl;
        if (debug)
            writerStr(folder + "/ssim.txt", text.c_str());
        copyFilebyPath(img_path, pre_path.c_str());
        return -4;
    }
    std::string text = "ssim: [" + std::to_string(ssim[0]) + ", " + std::to_string(ssim[1]) + ", " + std::to_string(ssim[2]) + ", " + std::to_string(ssim[3]) + "]" + " if_match: 0.";
    std::cout << text << std::endl;
    if (debug)
        writerStr(folder + "/ssim.txt", text.c_str());
    copyFilebyPath(img_path, pre_path.c_str());
    return 0;
}

int MSSIM(const char* img_path, cv::Mat& cur_img, const char* config_path)
{
    return MSSIM(img_path, cur_img, similarity::create(config_path));
}

}
