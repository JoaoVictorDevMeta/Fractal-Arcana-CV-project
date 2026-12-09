#pragma once
#include <array>
#include <opencv2/videoio.hpp>
#include <opencv2/core.hpp>

class Camera {
public:
    Camera();
    ~Camera();
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    bool open(int index, int w = 1280, int h = 720, int fps = 60);
    bool read(cv::Mat& out);
    void close();
    bool isOpen() { return cap_.isOpened(); }
    void setSaturationGain(float gain);
    void setExtraSaturation(bool enabled);
    bool extraSaturation() const { return extraSatEnabled_; }

private:
    void probeHardwareSaturation_(int index);
    void applyExtraSaturation_();

    cv::VideoCapture cap_;
    bool hasHwSat_ = false;
    bool extraSatEnabled_ = false;
    double origSat_ = 0.0;
    double boostedSat_ = 0.0;
    float satGain_ = 1.0f;
    std::array<uchar, 256> satLut_{};
    cv::Mat hsvBuf_;
};