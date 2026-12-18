// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Buffers.h"
#include "Fence.h"
#include "IBackend.h"
#include "SensorProfile.h"

namespace chagall {

constexpr int kErrDevice = 1;
constexpr int kErrRequest = 2;
constexpr int kErrBuffer = 4;

constexpr uint8_t kAfTriggerIdle = 0;
constexpr uint8_t kAfTriggerStart = 1;
constexpr uint8_t kAfTriggerCancel = 2;

constexpr uint8_t kAePrecaptureIdle = 0;
constexpr uint8_t kAePrecaptureStart = 1;
constexpr uint8_t kAePrecaptureCancel = 2;

constexpr uint8_t kAfStateInactive = 0;
constexpr uint8_t kAfStateActiveScan = 3;
constexpr uint8_t kAfStateFocusedLocked = 4;
constexpr uint8_t kAfStateNotFocusedLocked = 5;

constexpr uint8_t kAeStateConverged = 2;
constexpr uint8_t kAeStatePrecapture = 5;
constexpr uint8_t kAwbStateConverged = 2;
constexpr uint8_t kFlashStateUnavailable = 0;
constexpr uint8_t kLensStateStationary = 0;
constexpr uint8_t kLensStateMoving = 1;

struct EngineStream {
    uint32_t id = 0;
    void* frameworkStream = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    int format = 0;
    bool isBlob = false;
    uint32_t maxBuffers = kMaxPreviewBuffers;
};

struct EngineBufferReq {
    uint32_t streamId = 0;
    void* frameworkStream = nullptr;
    const void* bufferHandle = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    int format = 0;
    bool isBlob = false;
    int acquireFence = -1;
};

struct EngineRequest {
    uint32_t frameNumber = 0;
    BackendControls controls;
    uint8_t afTrigger = kAfTriggerIdle;
    uint8_t aePrecaptureTrigger = kAePrecaptureIdle;
    std::vector<EngineBufferReq> buffers;
};

struct EngineBufferResult {
    uint32_t streamId = 0;
    void* frameworkStream = nullptr;
    const void* bufferHandle = nullptr;
    bool ok = false;
    int releaseFence = -1;
};

struct EngineResult {
    uint32_t frameNumber = 0;
    bool hasMetadata = false;
    int64_t timestampNs = 0;
    BackendControls appliedControls;
    uint8_t afTrigger = kAfTriggerIdle;
    uint8_t aePrecaptureTrigger = kAePrecaptureIdle;
    uint8_t afState = kAfStateInactive;
    uint8_t aeState = kAeStateConverged;
    uint8_t awbState = kAwbStateConverged;
    uint8_t flashState = kFlashStateUnavailable;
    uint8_t lensState = kLensStateStationary;
    std::vector<EngineBufferResult> buffers;
};

struct EngineCallbacks {
    std::function<void(uint32_t frameNumber, int64_t timestampNs)> onShutter;
    std::function<void(uint32_t frameNumber, void* errorStream, int errorCode)> onError;
    std::function<void(const EngineResult& result)> onResult;
};

struct EngineTimeouts {
    int previewWaitMs = 900;
    int stillWaitMs = 3500;
    int fenceWaitMs = 800;
    int flushWaitMs = 900;
    int afTimeoutMs = 2000;
};

class Hal3Engine {
public:
    Hal3Engine(int cameraId, IBackend* backend, IBufferWriter* writer,
               EngineTimeouts timeouts = {});
    ~Hal3Engine();

    Hal3Engine(const Hal3Engine&) = delete;
    Hal3Engine& operator=(const Hal3Engine&) = delete;

    class AdmissionScope {
    public:
        explicit AdmissionScope(Hal3Engine& engine);
        ~AdmissionScope();
        AdmissionScope(const AdmissionScope&) = delete;
        AdmissionScope& operator=(const AdmissionScope&) = delete;
        bool active() const { return active_; }

    private:
        Hal3Engine& engine_;
        bool active_ = false;
    };

    int open();
    int initialize(EngineCallbacks callbacks);
    int configureStreams(const StreamSpec* specs, void* const* frameworkStreams, size_t count,
                         std::vector<EngineStream>& outStreams);
    int submitRequest(EngineRequest&& request, bool alreadyEntered = false);
    int flush();
    void close();

    bool isFatal() const { return fatal_.load(std::memory_order_acquire); }
    bool isClosed() const;
    uint64_t completedFrames() const { return completedFrames_.load(std::memory_order_relaxed); }
    uint64_t errorFrames() const { return errorFrames_.load(std::memory_order_relaxed); }

private:
    struct InternalBuffer {
        uint32_t streamId = 0;
        void* frameworkStream = nullptr;
        const void* bufferHandle = nullptr;
        uint32_t width = 0;
        uint32_t height = 0;
        int format = 0;
        bool isBlob = false;
        Fence fence{-1};
    };

    struct InternalRequest {
        uint32_t frameNumber = 0;
        uint64_t configEpoch = 0;
        BackendControls controls;
        uint8_t afTrigger = kAfTriggerIdle;
        uint8_t aePrecaptureTrigger = kAePrecaptureIdle;
        std::vector<InternalBuffer> buffers;
    };

    struct PreviewSample {
        std::vector<uint8_t> data;
        uint32_t width = 0;
        uint32_t height = 0;
        int64_t timestampNs = 0;
        bool valid = false;
    };

    struct StillSample {
        std::vector<uint8_t> jpeg;
        int64_t shutterTsNs = 0;
        bool valid = false;
    };

    struct ConfigureCmd {
        bool pending = false;
        bool done = false;
        uint32_t width = 0;
        uint32_t height = 0;
        int32_t minFps = 15;
        int32_t maxFps = 30;
        int rc = 0;
    };

    struct DispatchItem {
        enum class Kind { Shutter, Error, Result };
        Kind kind = Kind::Result;
        uint32_t frameNumber = 0;
        int64_t timestampNs = 0;
        void* errorStream = nullptr;
        int errorCode = 0;
        EngineResult result;
        bool completesRequest = false;
    };

    void workerLoop();
    void dispatchLoop();
    void runConfigureCommand();
    void runFlushStop();
    void processOneRequest(InternalRequest& req);
    bool applyRequestControlsAndStart(InternalRequest& req);
    PreviewSample acquirePreviewFrame();
    StillSample captureStillJpeg(uint32_t expectedW, uint32_t expectedH);
    size_t writeOutputBuffers(InternalRequest& req, const PreviewSample& preview,
                              const StillSample& still, std::vector<EngineBufferResult>& outBufs);
    void deliverOutcome(InternalRequest& req, std::vector<EngineBufferResult>&& outBufs,
                        size_t okCount, int64_t frameTsNs);
    void failRequest(InternalRequest& req, bool emitRequestError);
    void retireRequestLocked(uint32_t frameNumber, const EngineResult& result);
    void latchFatalLocked(uint32_t frameNumber);
    void maybeEmitPendingDeviceErrorLocked();
    void enqueueDispatch(DispatchItem&& item);
    bool isCancelled() const;
    void triggerCancelPipe();
    void drainCancelPipe();
    int64_t nextMonotonicTimestamp(int64_t candidateNs);

    void onBackendPreview(const uint8_t* data, size_t bytes, uint32_t w, uint32_t h, int64_t tsNs);
    void onBackendShutter(int64_t tsNs);
    void onBackendJpeg(const uint8_t* data, size_t bytes);
    void onBackendAutoFocus(bool focused);
    void onBackendError(int32_t code);

    const int cameraId_;
    const SensorProfile* const profile_;
    IBackend* const backend_;
    IBufferWriter* const writer_;
    const EngineTimeouts timeouts_;

    int cancelPipe_[2]{-1, -1};

    std::mutex closeMu_;
    mutable std::mutex mu_;
    std::condition_variable workerCv_;
    std::condition_variable dispatchCv_;
    std::condition_variable drainCv_;
    std::condition_variable cmdCv_;
    std::condition_variable frameCv_;
    std::condition_variable stillCv_;

    bool opened_ = false;
    bool initialized_ = false;
    bool configured_ = false;
    bool configuring_ = false;
    bool flushing_ = false;
    bool flushStopRequested_ = false;
    bool closing_ = false;
    bool closed_ = false;
    std::atomic<bool> fatal_{false};
    bool pendingDeviceError_ = false;
    uint32_t pendingDeviceErrorFrame_ = 0;
    bool deviceErrorSent_ = false;

    ConfigureCmd configCmd_{};
    EngineCallbacks callbacks_;
    uint64_t configEpoch_ = 0;
    uint32_t nextStreamId_ = 1;
    std::vector<EngineStream> activeStreams_;
    StreamPlan streamPlan_{};

    // The worker owns capture state while processing requests. Reset it only
    // after draining or joining the worker.
    bool previewRunning_ = false;
    bool controlsApplied_ = false;
    BackendControls appliedControls_{};

    uint64_t afGen_ = 0;
    uint64_t afActiveGen_ = 0;
    std::chrono::steady_clock::time_point afStartTime_{};
    uint8_t afState_ = kAfStateInactive;
    uint8_t lensState_ = kLensStateStationary;

    std::vector<uint8_t> previewBuf_;
    uint32_t previewW_ = 0;
    uint32_t previewH_ = 0;
    int64_t previewTsNs_ = 0;
    uint64_t previewSeq_ = 0;
    uint64_t lastConsumedPreviewSeq_ = 0;

    uint64_t activeStillTicket_ = 0;
    uint64_t nextStillTicket_ = 1;
    bool stillShutterSeen_ = false;
    int64_t stillShutterTsNs_ = 0;
    bool stillJpegReady_ = false;
    bool stillFailed_ = false;
    std::vector<uint8_t> stillJpeg_;

    std::deque<InternalRequest> pendingQueue_;
    std::deque<DispatchItem> dispatchQueue_;
    std::unordered_set<uint32_t> inFlightFrames_;
    std::unordered_set<const void*> inFlightHandles_;
    std::unordered_map<uint32_t, uint32_t> inFlightPerStream_;
    size_t inFlightCount_ = 0;
    size_t enteringRequests_ = 0;
    bool workerBusy_ = false;
    bool workerExited_ = false;
    bool dispatchBusy_ = false;
    int64_t lastDeliveredTsNs_ = 0;

    std::atomic<uint64_t> completedFrames_{0};
    std::atomic<uint64_t> errorFrames_{0};

    std::thread workerThread_;
    std::thread dispatchThread_;
};

}  // namespace chagall
