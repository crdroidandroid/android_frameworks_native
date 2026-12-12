/*
 * Copyright (C) 2026 crDroid Android Project
 * SPDX-License-Identifier: Apache-2.0
 */

#undef LOG_TAG
#define LOG_TAG "RefreshRateOverlayNode"

#include "RefreshRateOverlayNode.h"

#include <chrono>

#include <android-base/file.h>
#include <android-base/parseint.h>
#include <android-base/properties.h>
#include <android-base/strings.h>
#include <log/log.h>
#include <pthread.h>
#include <unistd.h>

namespace android {

using namespace std::chrono_literals;

namespace {
constexpr auto kPollInterval = 500ms;
constexpr const char* kNodeProperty = "ro.surface_flinger.refresh_rate_overlay_node";
} // namespace

std::unique_ptr<RefreshRateOverlayNode> RefreshRateOverlayNode::create() {
    std::string path = base::GetProperty(kNodeProperty, "");
    if (path.empty()) {
        return nullptr;
    }
    if (access(path.c_str(), R_OK | W_OK) != 0) {
        ALOGW("%s is not accessible, ignoring", path.c_str());
        return nullptr;
    }
    return std::make_unique<RefreshRateOverlayNode>(std::move(path));
}

RefreshRateOverlayNode::RefreshRateOverlayNode(std::string path) : mPath(std::move(path)) {}

RefreshRateOverlayNode::~RefreshRateOverlayNode() {
    stop();
}

void RefreshRateOverlayNode::start(Callback callback) {
    if (mThread.joinable()) {
        return;
    }
    {
        std::lock_guard lock(mMutex);
        mStopRequested = false;
    }
    mThread = std::thread(&RefreshRateOverlayNode::loop, this, std::move(callback));
}

void RefreshRateOverlayNode::stop() {
    if (!mThread.joinable()) {
        return;
    }
    {
        std::lock_guard lock(mMutex);
        mStopRequested = true;
    }
    mCondition.notify_all();
    mThread.join();
}

void RefreshRateOverlayNode::loop(Callback callback) {
    pthread_setname_np(pthread_self(), "RRONodePoll");
    write("1");

    std::optional<int> last;
    std::unique_lock lock(mMutex);
    while (!mStopRequested) {
        lock.unlock();
        const auto value = read();
        if (value && *value > 0 && value != last) {
            last = value;
            callback(Fps::fromValue(static_cast<float>(*value)));
        }
        lock.lock();
        mCondition.wait_for(lock, kPollInterval, [this] { return mStopRequested; });
    }
    lock.unlock();

    write("0");
}

std::optional<int> RefreshRateOverlayNode::read() const {
    std::string content;
    int value = 0;
    if (!base::ReadFileToString(mPath, &content) ||
        !base::ParseInt(base::Trim(content), &value)) {
        return std::nullopt;
    }
    return value;
}

void RefreshRateOverlayNode::write(const char* value) const {
    if (!base::WriteStringToFile(value, mPath)) {
        ALOGW("Failed to write %s to %s", value, mPath.c_str());
    }
}

} // namespace android
