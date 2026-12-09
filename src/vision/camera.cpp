#include "vision/camera.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <string>

#ifdef __linux__
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {

bool canReadFrame(cv::VideoCapture& cap) {
    cv::Mat frame;
    return cap.isOpened() && cap.read(frame) && !frame.empty();
}

} // namespace

Camera::Camera() {
    setSaturationGain(1.0f);
}

Camera::~Camera() {
    close();
}

void Camera::setSaturationGain(float gain) {
    satGain_ = std::max(0.0f, gain);
    for (int i = 0; i < 256; ++i)
        satLut_[i] = cv::saturate_cast<uchar>(i * satGain_);
}

void Camera::probeHardwareSaturation_(int index) {
    hasHwSat_ = false;
#ifdef __linux__
    const std::string dev = "/dev/video" + std::to_string(index);
    const int fd = ::open(dev.c_str(), O_RDWR | O_NONBLOCK);
    if (fd >= 0) {
        v4l2_queryctrl qctrl{};
        qctrl.id = V4L2_CID_SATURATION;
        if (::ioctl(fd, VIDIOC_QUERYCTRL, &qctrl) == 0 &&
            !(qctrl.flags & V4L2_CTRL_FLAG_DISABLED) &&
            qctrl.maximum > qctrl.minimum) {
            const double cur = cap_.get(cv::CAP_PROP_SATURATION);
            if (cur >= qctrl.minimum && cur <= qctrl.maximum) {
                origSat_ = cur;
                boostedSat_ = std::clamp(
                    qctrl.default_value + cvRound(0.75 * (qctrl.maximum - qctrl.default_value)),
                    static_cast<int>(qctrl.minimum),
                    static_cast<int>(qctrl.maximum));
                hasHwSat_ = true;
            }
        }
        ::close(fd);
    }
#else
    (void)index;
#endif
}

void Camera::applyExtraSaturation_() {
    if (!cap_.isOpened()) {
        setSaturationGain(1.0f);
        return;
    }
    if (extraSatEnabled_) {
        bool hwBoosted = false;
        if (hasHwSat_)
            hwBoosted = cap_.set(cv::CAP_PROP_SATURATION, boostedSat_);
        setSaturationGain(hwBoosted ? 1.25f : 1.50f);
    } else {
        if (hasHwSat_)
            cap_.set(cv::CAP_PROP_SATURATION, origSat_);
        setSaturationGain(1.0f);
    }
}

void Camera::setExtraSaturation(bool enabled) {
    if (extraSatEnabled_ == enabled)
        return;
    extraSatEnabled_ = enabled;
    applyExtraSaturation_();
}

bool Camera::open(int index, int w, int h, int fps) {
    close();

    auto applyProps = [&](bool setMjpg) {
        if (setMjpg)
            cap_.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
        cap_.set(cv::CAP_PROP_FRAME_WIDTH, w);
        cap_.set(cv::CAP_PROP_FRAME_HEIGHT, h);
        cap_.set(cv::CAP_PROP_FPS, fps);
        cap_.set(cv::CAP_PROP_BUFFERSIZE, 1);
    };

#ifdef __linux__
    // No Linux, usar V4L2 diretamente evita falhas de negociacao do GStreamer
    // quando a camera nao suporta a resolucao/FPS pedidos no formato padrao (YUYV).
    if (cap_.open(index, cv::CAP_V4L2)) {
        applyProps(true);
        if (canReadFrame(cap_)) {
            probeHardwareSaturation_(index);
            applyExtraSaturation_();
            return true;
        }
        cap_.release();

        // Fallback em V4L2 com os parametros padrao da camera
        if (cap_.open(index, cv::CAP_V4L2)) {
            cap_.set(cv::CAP_PROP_BUFFERSIZE, 1);
            if (canReadFrame(cap_)) {
                probeHardwareSaturation_(index);
                applyExtraSaturation_();
                return true;
            }
            cap_.release();
        }
    }
#endif

    if (!cap_.open(index, cv::CAP_ANY))
        return false;
    applyProps(false);
    if (canReadFrame(cap_)) {
        probeHardwareSaturation_(index);
        applyExtraSaturation_();
        return true;
    }

    // Se a configuracao derrubou o pipeline (ex.: GStreamer), reabre com o padrao
    cap_.release();
    if (!cap_.open(index, cv::CAP_ANY))
        return false;
    if (!canReadFrame(cap_))
        return false;
    probeHardwareSaturation_(index);
    applyExtraSaturation_();
    return true;
}

bool Camera::read(cv::Mat& out) {
    if (!cap_.read(out) || out.empty()) return false;
    cv::flip(out, out, 1);
    if (satGain_ != 1.0f && out.channels() == 3) {
        cv::cvtColor(out, hsvBuf_, cv::COLOR_BGR2HSV);
        for (int y = 0; y < hsvBuf_.rows; ++y) {
            cv::Vec3b* row = hsvBuf_.ptr<cv::Vec3b>(y);
            for (int x = 0; x < hsvBuf_.cols; ++x)
                row[x][1] = satLut_[row[x][1]];
        }
        cv::cvtColor(hsvBuf_, out, cv::COLOR_HSV2BGR);
    }
    return true;
}

void Camera::close() {
    if (hasHwSat_ && extraSatEnabled_ && cap_.isOpened()) {
        cap_.set(cv::CAP_PROP_SATURATION, origSat_);
    }
    hasHwSat_ = false;
    cap_.release();
}