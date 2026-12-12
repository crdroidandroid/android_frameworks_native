/*
 * Copyright (C) 2026 crDroid Android Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include <scheduler/Fps.h>

namespace android {

// Polls a kernel node reporting the panel's actual refresh rate.
class RefreshRateOverlayNode {
public:
    using Callback = std::function<void(Fps)>;

    static std::unique_ptr<RefreshRateOverlayNode> create();

    explicit RefreshRateOverlayNode(std::string path);
    ~RefreshRateOverlayNode();

    void start(Callback callback);
    void stop();

private:
    void loop(Callback callback);
    std::optional<int> read() const;
    void write(const char* value) const;

    const std::string mPath;
    std::thread mThread;
    std::mutex mMutex;
    std::condition_variable mCondition;
    bool mStopRequested = false;
};

} // namespace android
