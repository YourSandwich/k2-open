/* EMdetection of stock 1.1.8.0, 0x146a0-0x2f7a0: reads the lines of the flow test and prints the flow they show. Names were chosen here. GPLv3. */
#include <cmath>
#include <algorithm>
#include <cstring>
#include <ctime>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>
#include <opencv2/ximgproc.hpp>
#include <opencv2/line_descriptor.hpp>

using namespace std;
using namespace cv;

int threshold1 = 10;
int threshold2 = 10;
int aperture_size = 3;
int threshold_ratio = 3;
random_device seed;
mt19937 generator(seed());
uniform_int_distribution<int> offset(0, 1);
Mat gray_image;
Mat canny_image;

int gauss_weights(vector<double>& weights, int count)
{
    Mat kernel = getGaussianKernel(count, 5.0, CV_64F);
    weights.clear();
    weights.resize(count);
    memcpy(weights.data(), kernel.data, count * sizeof(double));
    return 0;
}

float line_y(float x1, float y1, float x2, float y2, float x)
{
    float k = (y2 - y1) / (x2 - x1);
    float b = y1 - k * x1;
    return k * x + b;
}

float entropy(Mat hist, int threshold)
{
    float background = 0;
    float foreground = 0;
    float* counts = hist.ptr<float>(0);
    for (int i = 0; i < 256; i++) {
        if (i < threshold)
            background += counts[i];
        else
            foreground += counts[i];
    }
    float background_entropy = 0;
    float foreground_entropy = 0;
    for (int i = 0; i < 256; i++) {
        if (i < threshold) {
            if (counts[i] == 0)
                continue;
            float part = counts[i] / background;
            background_entropy += -part * logf(part);
        } else {
            if (counts[i] == 0)
                continue;
            float part = counts[i] / foreground;
            foreground_entropy += -part * logf(part);
        }
    }
    return foreground_entropy + background_entropy;
}

Mat entropy_threshold(Mat& image)
{
    int channels[1] = {0};
    int sizes[1] = {256};
    float range[] = {0, 256};
    const float* ranges[] = {range};
    Mat hist;
    calcHist(&image, 1, channels, Mat(), hist, 1, sizes, ranges);
    float most = 0;
    int best = 0;
    Mat out;
    for (int i = 0; i < 256; i++) {
        float value = entropy(hist, i);
        if (value > most) {
            most = value;
            best = i;
        }
    }
    cout << "利用最大熵法找到的阈值为:" << best << endl;
    threshold(image, out, best, 255, THRESH_BINARY);
    return out;
}

void kmeans_demo(Mat& image, Mat& out)
{
    cout << " ---------------------KMeans_image_demo----------------- " << endl;
    int width = image.cols;
    int height = image.rows;
    int dims = image.channels();
    int count = width * height;
    int clusters = 2;
    Mat points(count, dims, CV_32F, Scalar(10));
    Mat labels;
    Mat centers(clusters, 1, points.type());
    int index = 0;
    for (int row = 0; row < height; row++) {
        uchar* pixels = image.ptr<uchar>(row);
        for (int col = 0; col < width; col++) {
            index = row * width + col;
            points.at<float>(index) = static_cast<int>(pixels[col]);
        }
    }
    TermCriteria criteria = TermCriteria(TermCriteria::EPS + TermCriteria::COUNT, 10, 0.1);
    kmeans(points, clusters, labels, criteria, 5, KMEANS_PP_CENTERS, centers);
    Mat result = Mat::zeros(image.size(), image.type());
    for (int row = 0; row < height; row++) {
        uchar* pixels = result.ptr<uchar>(row);
        for (int col = 0; col < width; col++) {
            index = row * width + col;
            int label = labels.at<int>(index, 0);
            pixels[col] = label;
        }
    }
    Mat part;
    double label_number = 0;
    result(Rect(25, 0, 10, height)).copyTo(part);
    for (int col = 0; col < part.cols; col++) {
        for (int row = 0; row < part.rows; row++) {
            uchar label = part.at<uchar>(row, col);
            label_number += (double)label;
            cout << "label: " << (int)label << endl;
        }
    }
    label_number = label_number / (part.cols * part.rows);
    label_number = round(label_number);
    cout << "label_number: " << label_number << endl;
    out = Mat::zeros(image.size(), image.type());
    for (int row = 0; row < height; row++) {
        uchar* pixels = out.ptr<uchar>(row);
        for (int col = 0; col < width; col++) {
            index = row * width + col;
            int label = labels.at<int>(index, 0);
            if (label == label_number)
                pixels[col] = 255;
            else
                pixels[col] = 0;
        }
    }
    imshow("KMeans Image o", image);
    imshow("KMeans Image", out);
    waitKey(0);
    return;
}

int read_files(vector<string>& files, string path)
{
    files.clear();
    cout << "Read files from: " << path << endl;
    vector<String> found;
    glob(path, found, false);
    if (found.size() == 0) {
        cout << "file " << path << " not  exits" << endl;
        return -1;
    }
    for (size_t i = 0; i < found.size(); i++) {
        string ending = found[i].substr(found[i].rfind("."), found[i].length());
        if (ending == ".jpg")
            files.emplace_back(found[i]);
    }
    cout << "Read " << files.size() << " files done !!" << endl;
    return 0;
}

void mask_corners(Mat& image, int size)
{
    int width = image.cols;
    int height = image.rows;
    rectangle(image, Rect(0, 0, size, size + 600), Scalar(1), -1);
    rectangle(image, Rect(0, height - size, size, size), Scalar(1), -1);
    rectangle(image, Rect(width - size, 0, size, size + 600), Scalar(1), -1);
    rectangle(image, Rect(width - size, height - size, size, size), Scalar(1), -1);
}

void mask_points(const vector<Point>& points, Mat& image)
{
    for (const Point& point : points)
        rectangle(image, Rect(point.x, point.y, 100, 600), Scalar(2), -1);
}

int cut_images(vector<string>& files, vector<vector<Mat>>& images, const string& color)
{
    images.clear();
    images.resize(7);
    cout << "analize_image_name start !!" << endl;
    cout << "Read " << files.size() << " files done !!" << endl;
    if (files.size() == 0)
        return 0;
    int first_tops[3] = {700, 800, 900};
    int tops[3] = {600, 700, 800};
    if (color == "000000") {
        first_tops[0] = 400;
        first_tops[1] = 500;
        first_tops[2] = 600;
        tops[0] = 400;
        tops[1] = 500;
        tops[2] = 600;
    }
    Mat unused1;
    Mat unused2;
    for (int i = 0; i < files.size(); i++) {
        string name = files[i];
        Mat image = imread(name, IMREAD_GRAYSCALE);
        if (image.empty())
            return -2;
        Mat part;
        for (int j = 0; j < 3; j++) {
            if (i == 0)
                part = image(Rect(500, tops[j], 700, 100));
            else
                part = image(Rect(500, first_tops[j], 700, 100));
            Mat copy;
            part.copyTo(copy);
            images[i].push_back(copy);
        }
    }
    return 1;
}

int remove_highlights(Mat& image, Mat& out)
{
    uchar bright = 200;
    uchar usable = 200;
    int radius = 3;
    bool again = true;
    while (again) {
        int found = 0;
        for (int row = 0; row < image.rows; row++) {
            for (int col = 0; col < image.cols; col++) {
                if (image.at<uchar>(row, col) > bright) {
                    double sum = 0;
                    double count = 0;
                    for (int y = max(0, row - radius); y <= min(row + radius, image.rows - 1); y++) {
                        for (int x = max(0, col - radius); x <= min(col + radius, image.cols - 1); x++) {
                            if (image.at<uchar>(y, x) < usable) {
                                sum += (double)image.at<uchar>(y, x);
                                count++;
                            }
                        }
                    }
                    if (count > 4 && sum > 0)
                        image.at<uchar>(row, col) = sum / count;
                    found++;
                }
            }
        }
        if (found == 0)
            again = false;
    }
    image.copyTo(out);
    return 0;
}

int line_points(Vec4i& line, int count, vector<Point2f>& points)
{
    Point2f from(line[0], line[1]);
    Point2f to(line[2], line[3]);
    Vec2f way = to - from;
    Vec2f step = way / (float)count;
    for (int i = 0; i <= count; i++) {
        Point2f point(from.x + step[0] * i, from.y + step[1] * i);
        points.push_back(point);
    }
    return 0;
}

double line_distance(double x, double y, double a, double b, double c)
{
    double distance = abs(a * x + b * y + c) / sqrt(a * a + b * b);
    return distance;
}

int fit_line(vector<Point2f>& points, double most, Mat& image, Vec4f& line)
{
    bool again = true;
    vector<Point2f> kept(points);
    int rounds = 100;
    while (again) {
        Mat copy;
        image.copyTo(copy);
        fitLine(kept, line, DIST_WELSCH, 0, 0.01, 0.01);
        double k = line[1] / line[0];
        double b = line[3] - line[2] * k;
        double A = k;
        double B = -1;
        double C = b;
        Point middle;
        middle.x = line[2];
        middle.y = line[3];
        Point left;
        Point right;
        left.x = 0;
        left.y = (0 - middle.x) * k + middle.y;
        right.x = 640;
        right.y = (640 - middle.x) * k + middle.y;
        vector<Point2f> close;
        for (int i = 0; i < points.size(); i++) {
            Point2f point = points[i];
            double distance = line_distance(point.x, point.y, A, B, C);
            if (distance < most) {
                close.push_back(point);
                circle(copy, point, 3, Scalar(170), -1);
            }
        }
        close.swap(kept);
        rounds--;
        if (kept.size() == close.size() || rounds < 1)
            again = false;
    }
    cout << "Fitted line parameters: " << line << endl;
    return 0;
}

void on_change(int, void*)
{
    cout << "threshold1:" << threshold1 << endl;
    cout << "threshold2:" << threshold2 << endl;
    cout << "apertureSize:" << aperture_size << endl;
    Canny(gray_image, canny_image, threshold1, threshold2, aperture_size);
    imshow("canny", canny_image);
}

int line_scan(Mat& image, Mat& out, vector<Vec4f>&, vector<double>&)
{
    cout << "------------------LineScan----------------" << endl;
    image.copyTo(gray_image);
    out = Mat::zeros(gray_image.size(), CV_8UC1);
    Canny(gray_image, canny_image, threshold1, threshold2, aperture_size);
    return 0;
}

int find_upright_lines(Mat& image, Mat& out, vector<Vec4f>& lines, vector<double>& angles)
{
    Mat unused;
    out = Mat::zeros(image.size(), CV_8UC1);
    lines.clear();
    angles.clear();
    Ptr<ximgproc::FastLineDetector> detector = ximgproc::createFastLineDetector(5, 1.414213538f, 10, 10, 3, false);
    detector->detect(image, lines);
    vector<Vec4f> upright;
    for (size_t i = 0; i < lines.size(); i++) {
        double angle = atan2((double)(lines[i][3] - lines[i][1]), lines[i][2] - lines[i][0]) * 180.0 / CV_PI;
        if (angle < 0)
            angle += 180;
        if (angle >= 80 && angle <= 100) {
            line(out, Point(lines[i][0], lines[i][1]), Point(lines[i][2], lines[i][3]), Scalar(255), 3, LINE_4);
            angles.push_back(angle);
            upright.push_back(lines[i]);
        }
    }
    upright.swap(lines);
    return 0;
}

int find_edge_lines(Mat& image, Mat& out, vector<Vec4f>& lines, vector<double>& angles, bool mirrored)
{
    if (mirrored)
        flip(image, image, 1);
    Mat edges;
    out = Mat::zeros(image.size(), CV_8UC1);
    Canny(image, edges, 30, 90);
    lines.clear();
    angles.clear();
    Ptr<ximgproc::FastLineDetector> detector = ximgproc::createFastLineDetector(5, 1.414213538f, 50, 50, 3, false);
    detector->detect(edges, lines);
    vector<Vec4f> upright;
    for (size_t i = 0; i < lines.size(); i++) {
        double angle = atan2((double)(lines[i][3] - lines[i][1]), lines[i][2] - lines[i][0]) * 180.0 / CV_PI;
        if (angle < 0)
            angle += 180;
        if (angle >= 80 && angle <= 100) {
            line(out, Point(lines[i][0], lines[i][1]), Point(lines[i][2], lines[i][3]), Scalar(255), 2, LINE_4);
            angles.push_back(angle);
            upright.push_back(lines[i]);
        }
    }
    upright.swap(lines);
    return 0;
}

// The mean brightness along slanted lines, one for each place between from and to.
int integrate(Mat& image, double from, double to, double slope, vector<double>& places, vector<double>& sums)
{
    for (double place = from; place < to; place++) {
        double b = -place * slope;
        double sum = 0;
        for (double row = 0; row < image.rows; row++) {
            double col = 0;
            if (slope == DBL_MAX)
                col = place;
            else
                col = (row - b) / slope;
            uchar value = image.at<uchar>(row, col);
            sum += (double)value;
        }
        places.push_back(place);
        sums.push_back(sum / image.rows);
    }
    return 0;
}

int differences(vector<double>& gray_integral, int calculate_number, vector<double>& out)
{
    if (gray_integral.size() < calculate_number + 1) {
        cout << "gray_integral.size()<calculate_number" << endl;
        return -1;
    }
    out.clear();
    out.resize(calculate_number);
    for (int i = 0; i < calculate_number; i++) {
        out[i] = gray_integral[i + 1] - gray_integral[i];
        cout << out[i] << endl;
    }
    return 0;
}

int find_edge(Mat& image, double& place, bool mirrored)
{
    equalizeHist(image, image);
    Mat drawn;
    vector<Vec4f> lines;
    vector<double> angles;
    find_edge_lines(image, drawn, lines, angles, mirrored);
    if (lines.size() != 0) {
        vector<double> sums;
        vector<double> places;
        integrate(drawn, 0, drawn.cols, DBL_MAX, places, sums);
        vector<double> weights;
        gauss_weights(weights, sums.size());
        for (size_t i = 0; i < weights.size(); i++)
            sums[i] = sums[i] * weights[i];
        vector<double>::iterator most = max_element(sums.begin(), sums.end());
        double value = *max_element(sums.begin(), sums.end());
        int index = distance(sums.begin(), most);
        place = index;
    } else {
        place = 0;
    }
    return 0;
}

int draw_upright_lines(vector<vector<Mat>>& images, vector<vector<Mat>>& out)
{
    vector<vector<Vec4f>> all_lines;
    vector<vector<double>> all_angles;
    out.resize(7);
    double sum = 0;
    int count = 0;
    for (int i = 0; i < images.size(); i++) {
        for (int j = 0; j < 3; j++) {
            Mat drawn;
            vector<Vec4f> lines;
            vector<double> angles;
            count = 0;
            sum = 0;
            find_upright_lines(images[i][j], drawn, lines, angles);
            out[i].push_back(drawn);
        }
    }
    return 0;
}

int match_images(vector<vector<Mat>>& input_images, Mat& pattern, vector<vector<Point2f>>& centers)
{
    if (input_images.size() == 0) {
        cout << "input_images is empty" << endl;
        return -1;
    }
    centers.resize(7);
    for (int i = 0; i < input_images.size(); i++) {
        for (int j = 0; j < 3; j++) {
            int cols = input_images[i][j].cols - pattern.cols + 1;
            int rows = input_images[i][j].rows - pattern.rows + 1;
            Mat result = Mat::zeros(cols, rows, CV_32FC1);
            int method = TM_CCOEFF_NORMED;
            matchTemplate(input_images[i][j], pattern, result, method);
            double low, high;
            Point low_place, high_place, place;
            minMaxLoc(result, &low, &high, &low_place, &high_place, Mat());
            if (method == TM_SQDIFF || method == TM_SQDIFF_NORMED)
                place = low_place;
            else
                place = high_place;
            centers[i].push_back(Point2f(place.x + pattern.cols / 2.0, place.y + pattern.rows / 2.0));
        }
    }
    return 0;
}

// Puts the mean of the two others in the place of the value that lies farthest from them.
void replace_outlier(double& a, double& b, double& c)
{
    double from_a = abs(a - b) + abs(a - c);
    double from_b = abs(b - a) + abs(b - c);
    double from_c = abs(c - a) + abs(c - b);
    if (from_a > from_b && from_a > from_c) {
        cout << "异常数据是: " << a << endl;
        a = (b + c) / 2;
    } else if (from_b > from_a && from_b > from_c) {
        cout << "异常数据是: " << b << endl;
        b = (a + c) / 2;
    } else {
        cout << "异常数据是: " << c << endl;
        c = (a + b) / 2;
    }
}

double mean(double a, double b)
{
    return (a + b) / 2.0;
}

double mean(double a, double b, double c)
{
    return (a + b + c) / 3.0;
}

double join_values(double a, double b, double c, double)
{
    double ab = fabs(a - b);
    double bc = fabs(b - c);
    double ca = fabs(c - a);
    double value = 0;
    if (ab <= 0.5 && bc <= 0.5 && ca <= 0.5)
        return mean(a, b, c);
    if (ab < bc && ab < ca) {
        value = (a + b) / 2;
        if (ab <= 0.5)
            return value;
    } else if (bc < ab && bc < ca) {
        value = (b + c) / 2;
        if (bc <= 0.5)
            return value;
    } else {
        value = (a + c) / 2;
        if (ca <= 0.5)
            return value;
    }
    return fmin(a, fmin(b, c));
}

double nearest_value(const vector<double>& allowed, double value, double ratio)
{
    if (allowed.empty())
        return value - 2;
    double best = 0;
    double least = 3;
    if (ratio * 100 > 100 && value <= 105) {
        best = value - 1;
        least = 1;
    }
    if (ratio * 100 > 105 && value <= 110) {
        best = value - 2;
        least = 2;
    }
    if (ratio * 100 > 110) {
        best = value - 3;
        least = 3;
    }
    for (double candidate : allowed) {
        double distance = abs(value - candidate);
        if (distance <= least) {
            least = distance;
            best = candidate;
        }
    }
    return best;
}

double nearest_whole(double value, const vector<double>& allowed, double ratio)
{
    double least = 2147483647;
    double best = 100;
    double wanted = 3;
    int number = offset(generator);
    if (ratio * 100 > 100 && ratio * 100 <= 105) {
        best = value - 1;
        wanted = 1;
    }
    if (ratio * 100 > 105 && ratio * 100 <= 110) {
        best = value - 2;
        wanted = 1;
    }
    if (ratio * 100 > 110) {
        best = value - 3;
        wanted = 2;
    }
    if (ratio * 100 >= 95 && ratio * 100 < 100) {
        best = value - 1;
        wanted = 1;
    }
    if (ratio * 100 >= 90 && ratio * 100 < 95) {
        best = value - 2;
        wanted = 1;
    }
    if (ratio * 100 < 90) {
        best = value - 3;
        wanted = 2;
    }
    for (int candidate : allowed) {
        double distance = abs(value - candidate);
        double off = abs(distance - wanted);
        if (off >= 0 && off <= 1 && candidate != 95 && candidate != 105 && off < least) {
            least = off;
            best = candidate;
        }
    }
    return best;
}

void material_limits(const string& material, double& low, double& high, double& width, double& ratio)
{
    if (material == "PLA" || material == "PLA-CF") {
        low = 0.3;
        high = 0.23;
        width = 30;
        if (ratio >= 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.35;
            high = 0.3;
            width = 35;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.2;
            width = 25;
        }
    } else if (material == "PETG" || material == "PETG-CF") {
        low = 0.3;
        high = 0.23;
        width = 30;
        if (ratio >= 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.35;
            high = 0.3;
            width = 35;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.2;
            width = 25;
        }
    } else if (material == "TPU") {
        low = 0.5;
        high = 0.55;
        width = 44;
        if (ratio >= 1.15) {
            low = 0.5;
            high = 0.55;
            width = 55;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.4;
            high = 0.4;
            width = 50;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.3;
            width = 35;
        }
    } else if (material == "ABS") {
        low = 0.3;
        high = 0.23;
        width = 30;
        if (ratio >= 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.35;
            high = 0.3;
            width = 35;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.2;
            width = 25;
        }
    } else if (material == "ASA") {
        low = 0.3;
        high = 0.23;
        width = 30;
        if (ratio >= 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.35;
            high = 0.3;
            width = 35;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.2;
            width = 25;
        }
    } else if (material == "PVA") {
        low = 0.35;
        high = 0.3;
        width = 35;
        if (ratio >= 1.15) {
            low = 0.45;
            high = 0.4;
            width = 45;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.25;
            width = 30;
        }
    } else if (material == "BVOH") {
        low = 0.55;
        high = 0.55;
        width = 50;
        if (ratio >= 1.15) {
            low = 1;
            high = 1;
            width = 65;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.8;
            high = 0.8;
            width = 60;
        } else if (ratio < 0.9) {
            low = 0.5;
            high = 0.5;
            width = 45;
        }
    } else {
        low = 0.3;
        high = 0.23;
        width = 30;
        if (ratio >= 1.15) {
            low = 0.4;
            high = 0.35;
            width = 40;
        } else if (ratio >= 1.05 && ratio < 1.15) {
            low = 0.35;
            high = 0.3;
            width = 35;
        } else if (ratio < 0.9) {
            low = 0.3;
            high = 0.2;
            width = 25;
        }
    }
}

void adjust_value(string material, double& value, double ratio, vector<double> allowed)
{
    if (material == "PLA" || material == "PLA-CF") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 105)
                value = 104;
            if (value < 96)
                value = 96;
        }
    } else if (material == "PETG" || material == "PETG-CF") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 104)
                value = 104;
            if (value < 96)
                value = 96;
        }
    } else if (material == "TPU") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 104)
                value = 103;
            if (value < 97)
                value = 98;
        }
    } else if (material == "ABS") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 104)
                value = 103;
            if (value < 96)
                value = 97;
        }
    } else if (material == "ASA") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 104)
                value = 103;
            if (value < 96)
                value = 97;
        }
    } else if (material == "PVA") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 103)
                value = 102;
            if (value < 97)
                value = 98;
        }
    } else if (material == "BVOH") {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 104)
                value = 103;
            if (value < 97)
                value = 97;
        }
    } else {
        value = floor(value);
        if (ratio != 0.95) {
            value = 100 - (ratio * 100 - 95);
            value = nearest_whole(value, allowed, ratio);
        } else {
            if (value == 100)
                value = value - 1;
            if (value == 101)
                value = value - 3;
            if (value > 103)
                value = 102;
            if (value < 96)
                value = 97;
        }
    }
}

int main(int argc, char** argv)
{
    string keys =
        "{help || Calculate EM parameter program . }"
        "{path |D:\\image_test\\huizhou\\PETG1 | path to get input image data eg. --path=./em_test25/ }"
        "{material_name  || Consumable Name }"
        "{color_value || Consumable Name }"
        "{model_gcode_flow_ratio || Slicing EM }"
        "{model_gcode_layers || print layers}"
        "{output |D:\\image_test | path to save em parameter's output.txt file eg. --output=./output/ }"
        "{width || target line width }";
    CommandLineParser parser(argc, argv, keys);
    if (parser.has("help")) {
        parser.printMessage();
        return 0;
    }
    cout << "Program start !" << endl;
    string path;
    string output;
    string material = "PLA";
    string color = "white";
    double choice = 0;
    double ratio = 0.95;
    double width = 0.4;
    double results[2] = {0};
    vector<double> values;
    int again = 0;
    int round_number = 0;
    int layers = 2147483647;
    if (parser.has("path"))
        path = parser.get<string>("path");
    if (parser.has("output"))
        output = parser.get<string>("output");
    if (parser.has("width"))
        width = parser.get<double>("width");
    if (parser.has("model_gcode_flow_ratio"))
        ratio = parser.get<double>("model_gcode_flow_ratio");
    else
        cout << "No magnification for entering EM values" << endl;
    if (parser.has("model_gcode_layers"))
        layers = parser.get<int>("model_gcode_layers");
    if (parser.has("material_name")) {
        material = parser.get<string>("material_name");
        cout << "material_name : " << material << endl;
    }
    if (parser.has("color_value")) {
        color = parser.get<string>("color_value");
        cout << "color_name : " << color << endl;
    }
    width = width * 1.4523809;
    vector<string> files;
    read_files(files, path);
    vector<vector<Mat>> images;
    bool found = cut_images(files, images, color);
    if (!found)
        return 0;
    vector<vector<Mat>> drawn;
    draw_upright_lines(images, drawn);
    Mat pattern = Mat::zeros(Size(515, images[0][0].rows), CV_8UC1);
    line(pattern, Point(5, 0), Point(5, images[0][0].rows), Scalar(255), 3);
    line(pattern, Point(510, 0), Point(510, images[0][0].rows), Scalar(255), 3);
    vector<vector<Point2f>> centers;
    match_images(drawn, pattern, centers);
    for (int i = 0; i < centers.size(); i++)
        cout << "center_point" << i << " : " << centers[i] << endl;
    vector<double> means;
    vector<double> left_means;
    vector<double> center_means;
    double mean_width = 0;
    double left_sum = 0;
    double right_sum = 0;
    double center_sum = 0;
    double last_widths[2] = {0, 0};
    double last_means[2] = {0, 0};
    vector<vector<double>> sums(7);
    vector<vector<double>> lefts(7);
    vector<vector<double>> rights(7);
    double low = 0;
    double high = 0;
    double reach = 0;
    material_limits(material, low, high, reach, ratio);
MEASURE:
    for (int i = 0; i < images.size(); i++) {
        for (int j = 0; j < 3; j++) {
            Rect left_place(centers[i][j].x - reach, 0, reach, images[0][0].rows);
            Rect right_place(centers[i][j].x, 0, reach, images[0][0].rows);
            Mat left;
            Mat right;
            images[i][j](left_place).copyTo(left);
            images[i][j](right_place).copyTo(right);
            double left_edge = 0;
            double right_edge = 0;
            double sum = 0;
            find_edge(left, left_edge, false);
            find_edge(right, right_edge, true);
            if (left_edge != 0 && right_edge != 0) {
                sum = (reach - left_edge) + (reach - right_edge);
                double most[7] = {33.57 + low * 33.57, 31.97 + low * 31.97, 30.45 + high * 30.45, 29.0 + high * 29.0,
                    27.55 + high * 27.55, 26.17 + high * 26.17, 24.86 + high * 24.86};
                double least[7] = {33.57 - low * 33.57, 31.97 - low * 31.97, 30.45 - high * 30.45, 29.0 - high * 29.0,
                    27.55 - high * 27.55, 26.17 - high * 26.17, 24.86 - high * 24.86};
                if (sum < most[i] && sum > least[i]) {
                    sums[i].push_back(sum);
                    lefts[i].push_back(reach - left_edge);
                    rights[i].push_back(reach - right_edge);
                }
            }
        }
        mean_width = 0;
        left_sum = 0;
        right_sum = 0;
        sort(sums[i].begin(), sums[i].end());
        if (i < 4) {
            if (sums[i].size() >= 3) {
                mean_width = sums[i][1] + sums[i][2];
                mean_width = mean_width / 2;
            }
        } else {
            if (sums[i].size() >= 3) {
                mean_width = sums[i][0] + sums[i][1];
                mean_width = mean_width / 2;
            }
        }
        if (sums[i].size() >= 2 && sums[i].size() < 3) {
            mean_width = sums[i][0] + sums[i][1];
            mean_width = mean_width / 2;
        }
        if (sums[i].size() == 1)
            mean_width = sums[i][0];
        for (int j = 0; j < sums[i].size(); j++) {
            left_sum += lefts[i][j];
            right_sum += rights[i][j];
        }
        center_sum = 0;
        for (int j = 0; j < 3; j++)
            center_sum += centers[i][j].x;
        left_sum /= lefts[i].size();
        right_sum /= rights[i].size();
        center_sum /= 3;
        means.push_back(mean_width);
        left_means.push_back(left_sum);
        center_means.push_back(center_sum);
    }
CALCULATE:
    if (choice == 1) {
        means.clear();
        for (int i = 0; i < images.size(); i++) {
            if (sums[i].size() == 3)
                mean_width = max(max(sums[i][0], sums[i][1]), sums[i][2]);
            if (sums[i].size() == 2)
                mean_width = max(sums[i][0], sums[i][1]);
            if (sums[i].size() == 1)
                mean_width = sums[i][0];
            means.push_back(mean_width);
        }
        choice = 0;
    }
    if (choice == 2) {
        means.clear();
        for (int i = 0; i < images.size(); i++) {
            if (sums[i].size() == 3)
                mean_width = min(min(sums[i][0], sums[i][1]), sums[i][2]);
            if (sums[i].size() == 2)
                mean_width = min(sums[i][0], sums[i][1]);
            if (sums[i].size() == 1)
                mean_width = sums[i][0];
            means.push_back(mean_width);
        }
        choice = 0;
    }
    if (choice == 3) {
        means.clear();
        for (int i = 0; i < images.size(); i++) {
            sort(sums[i].begin(), sums[i].end());
            if (sums[i].size() == 3)
                mean_width = sums[i][1];
            if (sums[i].size() == 2)
                mean_width = sums[i][0];
            if (sums[i].size() == 1)
                mean_width = sums[i][0];
            means.push_back(mean_width);
        }
        choice = 0;
    }
    double widths[7] = {0};
    double standard[7] = {0};
    if (material == "PLA" || material == "PLA-CF") {
        double a[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        double b[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else if (material == "PETG" || material == "PETG-CF") {
        double a[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        double b[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else if (material == "TPU") {
        double a[7] = {33.57 * 1.3, 31.97 * 1.3, 30.45 * 1.3, 29.0 * 1.3, 27.55 * 1.3, 26.17 * 1.3, 24.86 * 1.3};
        double b[7] = {33.57 * 1.3, 31.97 * 1.3, 30.45 * 1.3, 29.0 * 1.3, 27.55 * 1.3, 26.17 * 1.3, 24.86 * 1.3};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else if (material == "ABS") {
        double a[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        double b[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        memcpy(widths, a, sizeof(a));
    } else if (material == "ASA") {
        double a[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        double b[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else if (material == "PVA") {
        double a[7] = {33.57 * 1.15, 31.97 * 1.15, 30.45 * 1.15, 29.0 * 1.15, 27.55 * 1.15, 26.17 * 1.15, 24.86 * 1.15};
        double b[7] = {33.57 * 1.15, 31.97 * 1.15, 30.45 * 1.15, 29.0 * 1.15, 27.55 * 1.15, 26.17 * 1.15, 24.86 * 1.15};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else if (material == "BVOH") {
        double a[7] = {33.57 * 1.4, 31.97 * 1.4, 30.45 * 1.4, 29.0 * 1.4, 27.55 * 1.4, 26.17 * 1.4, 24.86 * 1.4};
        double b[7] = {33.57 * 1.4, 31.97 * 1.4, 30.45 * 1.4, 29.0 * 1.4, 27.55 * 1.4, 26.17 * 1.4, 24.86 * 1.4};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    } else {
        double a[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        double b[7] = {33.57, 31.97, 30.45, 29.0, 27.55, 26.17, 24.86};
        memcpy(widths, a, sizeof(a));
        memcpy(standard, b, sizeof(b));
    }
    double percents[7] = {115, 110, 105, 100, 95, 90, 85};
    double count = 0;
    double from_means = 0;
    double total = 0;
    for (int i = 0; i < means.size(); i++) {
        if (isnan(means[i]) != true && means[i] != 0) {
            total += widths[i] / means[i];
            count++;
        }
    }
    if (count >= 5)
        from_means = total / count * 100;
    else
        from_means = 0;
    values.push_back(from_means);
    cout << "1: " << from_means << endl;
    double shift = 0;
    double shifts = 0;
    for (int i = 0; i < means.size(); i++) {
        double difference = widths[i] - means[i];
        if (abs(difference) < 10) {
            shift += difference;
            shifts++;
        }
    }
    shift = shift / shifts;
    for (int i = 0; i < means.size(); i++)
        widths[i] = widths[i] - shift;
    if (round_number == 0) {
        last_widths[0] = widths[6];
        last_means[0] = means[6];
    } else {
        last_widths[1] = (last_widths[0] + widths[6]) / 2;
        last_means[1] = (last_means[0] + means[6]) / 2;
    }
    if ((last_widths[0] >= 27 && last_means[0] >= 29 && again == 0) || (last_widths[1] >= 28.5 && last_means[1] >= 30 && again == 0)) {
        for (auto& row : sums)
            row.clear();
        for (auto& row : lefts)
            row.clear();
        for (auto& row : rights)
            row.clear();
        means.clear();
        left_means.clear();
        center_means.clear();
        reach = 40;
        low = 0.35;
        high = 0.3;
        again++;
        goto MEASURE;
    }
    double wanted = width / 0.02;
    double from_line = 0;
    for (int i = 1; i < means.size(); i++) {
        if (wanted > widths[i]) {
            from_line = line_y(widths[i - 1], percents[i - 1], widths[i], percents[i], wanted);
            break;
        }
    }
    values.push_back(from_line);
    cout << "2: " << from_line << endl;
    double number = 0;
    total = 0;
    for (int i = 0; i < means.size(); i++) {
        if (isnan(means[i]) != true) {
            total += standard[i] / widths[i];
            number++;
        }
    }
    double from_shift = 0;
    from_shift = total / number * 100;
    values.push_back(from_shift);
    cout << "3: " << from_shift << endl;
    double value = 0;
    if (again == 1) {
        again = 2;
        round_number = 0;
        results[0] = 0;
        results[1] = 0;
    }
    if (from_means < 100 && from_line < 100 && from_shift < 100) {
        if (from_means != 0 && from_line == 0 && from_shift == 0)
            value = from_means;
        else if (from_means == 0 && from_line != 0 && from_shift == 0)
            value = from_line;
        else if (from_means == 0 && from_line == 0 && from_shift != 0)
            value = from_shift;
        else
            value = from_means;
        results[round_number] = value;
        if (value < 98.7 && round_number == 0)
            choice = 1;
    } else if (from_means != 0 && from_line != 0 && isnan(from_shift) != true) {
        value = join_values(from_means, from_line, from_shift, 1);
        results[round_number] = value;
        if (value > 101 && round_number == 0) {
            choice = 1;
            round_number++;
            goto CALCULATE;
        }
    }
    double middle = 0;
    if (round_number != 0) {
        if (results[1] <= 101 && results[1] >= 98) {
            value = results[1];
        } else if (results[1] > 98 && results[1] < results[0]) {
            value = results[1];
        } else if (results[0] < 100 && results[1] < 100) {
            if (results[1] > results[0]) {
                value = results[1];
            } else if (abs(results[0] - results[1]) >= 8) {
                middle = (results[0] + results[1]) / 2;
                value = (results[1] + middle) / 2;
            } else {
                value = (results[0] + results[1]) / 2;
            }
        } else if (results[0] > 100 && results[1] < 100) {
            if (results[1] < 100 && results[1] >= 98)
                value = results[1];
            else
                value = (results[0] + results[1]) / 2;
        }
    } else {
        value = results[0];
    }
    double measured = 0;
    measured = value;
    adjust_value(material, value, ratio, values);
    if (layers == 1) {
        int unused = offset(generator);
        if (measured >= 97 && measured < 101) {
            if (trunc(measured) == 97)
                value = 99;
            if (trunc(measured) == 98)
                value = 99;
            if (trunc(measured) == 99)
                value = 99;
            if (trunc(measured) == 100)
                value = 99;
        } else if (measured >= 101 && measured < 104) {
            if (trunc(measured) == 101)
                value = 101;
            if (trunc(measured) == 102)
                value = 101;
            if (trunc(measured) == 103)
                value = 101;
        } else if (measured < 97 || measured >= 104) {
            if (trunc(measured) < 97)
                value = 99;
            if (trunc(measured) >= 104)
                value = 101;
        }
    }
    cout << "em_value: " << round(value) << endl;
}
