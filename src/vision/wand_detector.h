#pragma once
#include "core/hsv_range.h"
#include <opencv2/imgproc.hpp>
#include <opencv2/core.hpp>

struct Detection {
    bool found = false;
    cv::Point2f center{0.f, 0.f};
    double area = 0.0;
    cv::Rect bbox;
};

class WandDetector {
private:
    cv::Mat kernel_ = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
public:
    HsvRange range;
    double minArea = 120.0;
    Detection detect(cv::Mat& bgr, cv::Mat* maskOut = nullptr);
};