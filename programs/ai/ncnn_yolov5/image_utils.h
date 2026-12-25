/* libncnn_yolov5.so of stock 1.1.8.0, 0x2cea8-0x303fc: comparing and saving pictures. The names it exports are stock's, the others and the file's
   were chosen here. GPLv3. */
#pragma once
#include <opencv2/opencv.hpp>

#include <string>
#include <vector>

namespace cv2d {

class SpecularHighlightRemoval {
public:
    SpecularHighlightRemoval();
    ~SpecularHighlightRemoval();
    void initialize(int rows, int cols);
    cv::Mat run(cv::Mat image);

private:
    float estimateDistance(float x1, float y1, float x2, float y2);
    int round(int x);

    cv::Mat minimumImage, maximumImage, rangeImage, maskImage;
    cv::Mat minimumChromaticityImage, maximumChromaticityImage, isLabelledImage, clusterImage, ratioImage;
    float *ratio, minCenters[3], maxCenters[3];
    cv::Mat diffuseImage, specularImage;
    cv::Scalar minimumMean;
    double minimumValue, maximumValue, maximumMinimumValue;
    cv::Point minimumLocation, maximumLocation, maximumMinimumLocation;
    float thPercent;
    int alpha;
    float beta;
    float gamma;
    bool useSort;
};

struct SSIMConfig {
    bool enableAlg;
    float threshold;
    float scale;
};

class similarity {
public:
    similarity(const char* config_path);
    ~similarity();
    static similarity* create(const char* config_path);
    bool parserConfig(const char* config_path, SSIMConfig& config);
    bool run(cv::Mat cur_img, cv::Mat pre_img, cv::Scalar& ssim);
    cv::Scalar MeanSSIM(const cv::Mat& a, const cv::Mat& b);

    SSIMConfig config;
};

int compare(const void* a, const void* b);
int multiImgStitching(const std::vector<cv::Mat>& images, cv::Mat& out, int rows, int cols);
std::string getFileExtension(const std::string& path);
int copyFilebyPath(const char* src_path, const char* dst_path);
void writerStr(const std::string& path, const char* text);
std::string checkImgPath(std::string path);
int saveImg(std::string path, const cv::Mat& dst, std::string name);
void imgPutText(cv::Mat& image, const char* text);
int identify_colored_objects(const cv::Mat& image);
bool wasteTraditionaldetect(cv::Mat image);
int MSSIM(const char* img_path, cv::Mat& cur_img, similarity* alg);
int MSSIM(const char* img_path, cv::Mat& cur_img, const char* config_path);

}
