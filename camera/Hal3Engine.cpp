// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "Hal3Engine.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace chagall {

namespace {

int64_t steadyNowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool makeCancelPipe(int fds[2]) {
    if (pipe2(fds, O_CLOEXEC | O_NONBLOCK) != 0) {
        fds[0] = -1;
        fds[1] = -1;
        return false;
    }
    return true;
}

}  // namespace

Hal3Engine::Hal3Engine(int cameraId, IBackend* backend, IBufferWriter* writer,
                       EngineTimeouts timeouts)
    : cameraId_(cameraId),
      profile_(getSensorProfile(cameraId)),
      backend_(backend),
      writer_(writer),
      timeouts_(timeouts) {}

Hal3Engine::AdmissionScope::AdmissionScope(Hal3Engine& engine) : engine_(engine) {
    std::lock_guard<std::mutex> lock(engine_.mu_);
    ++engine_.enteringRequests_;
    active_ = true;
}

Hal3Engine::AdmissionScope::~AdmissionScope() {
    if (!active_) return;
    std::lock_guard<std::mutex> lock(engine_.mu_);
    if (engine_.enteringRequests_ > 0) {
        --engine_.enteringRequests_;
        if (engine_.enteringRequests_ == 0) {
            engine_.drainCv_.notify_all();
        }
    }
}

Hal3Engine::~Hal3Engine() {
    close();
}

bool Hal3Engine::isClosed() const {
    std::lock_guard<std::mutex> lock(mu_);
    return closing_ || closed_;
}

bool Hal3Engine::isCancelled() const {
    std::lock_guard<std::mutex> lock(mu_);
    return flushing_ || closing_ || fatal_.load(std::memory_order_acquire);
}

int Hal3Engine::open() {
    if (!profile_ || !backend_ || !writer_) return -EINVAL;

    {
        std::lock_guard<std::mutex> lock(mu_);
        if (opened_ || closing_ || closed_) return -EINVAL;
    }

    if (!makeCancelPipe(cancelPipe_)) {
        return -errno;
    }

    BackendCallbacks cb;
    cb.onPreviewFrame = [this](const uint8_t* data, size_t bytes, uint32_t w, uint32_t h,
                               int64_t tsNs) { onBackendPreview(data, bytes, w, h, tsNs); };
    cb.onShutter = [this](int64_t tsNs) { onBackendShutter(tsNs); };
    cb.onJpeg = [this](const uint8_t* data, size_t bytes) { onBackendJpeg(data, bytes); };
    cb.onAutoFocus = [this](bool focused) { onBackendAutoFocus(focused); };
    cb.onError = [this](int32_t code) { onBackendError(code); };

    const int rc = backend_->open(cameraId_, std::move(cb));
    if (rc != 0) {
        ::close(cancelPipe_[0]);
        ::close(cancelPipe_[1]);
        cancelPipe_[0] = -1;
        cancelPipe_[1] = -1;
        return rc;
    }

    std::lock_guard<std::mutex> lock(mu_);
    opened_ = true;
    return 0;
}

int Hal3Engine::initialize(EngineCallbacks callbacks) {
    if (!callbacks.onShutter || !callbacks.onError || !callbacks.onResult) {
        return -EINVAL;
    }
    std::lock_guard<std::mutex> lock(mu_);
    if (!opened_ || closing_ || closed_ || fatal_.load(std::memory_order_acquire)) return -ENODEV;
    if (initialized_) return -EINVAL;

    callbacks_ = std::move(callbacks);
    initialized_ = true;
    workerThread_ = std::thread(&Hal3Engine::workerLoop, this);
    dispatchThread_ = std::thread(&Hal3Engine::dispatchLoop, this);
    return 0;
}

int Hal3Engine::configureStreams(const StreamSpec* specs, void* const* frameworkStreams,
                                 size_t count, std::vector<EngineStream>& outStreams) {
    if (!profile_ || !specs || !frameworkStreams || count == 0) return -EINVAL;

    StreamPlan plan{};
    if (!validateStreamConfig(*profile_, specs, count, plan)) {
        return -EINVAL;
    }
    for (size_t i = 0; i < count; ++i) {
        if (!frameworkStreams[i]) return -EINVAL;
        for (size_t j = i + 1; j < count; ++j) {
            if (frameworkStreams[i] == frameworkStreams[j]) return -EINVAL;
        }
    }

    {
        std::unique_lock<std::mutex> lock(mu_);
        if (closing_ || closed_ || fatal_.load(std::memory_order_acquire)) return -ENODEV;
        if (!opened_ || !initialized_) return -ENOSYS;
        if (configuring_ || flushing_) return -EBUSY;
        // Never wait on dispatcher under provider configureStreams (mInflightLock).
        if (inFlightCount_ != 0 || enteringRequests_ != 0 || !pendingQueue_.empty()) {
            return -EBUSY;
        }
        configuring_ = true;
        if (workerBusy_) {
            const bool workerIdle = drainCv_.wait_for(
                lock, std::chrono::milliseconds(timeouts_.flushWaitMs),
                [this] { return !workerBusy_ || closing_; });
            if (!workerIdle || closing_) {
                configuring_ = false;
                if (!workerIdle) {
                    latchFatalLocked(0);
                    maybeEmitPendingDeviceErrorLocked();
                }
                drainCv_.notify_all();
                return -ENODEV;
            }
            if (inFlightCount_ != 0 || enteringRequests_ != 0 || !pendingQueue_.empty()) {
                configuring_ = false;
                drainCv_.notify_all();
                return -EBUSY;
            }
        }
        configCmd_.pending = true;
        configCmd_.done = false;
        configCmd_.width = plan.previewSize.width;
        configCmd_.height = plan.previewSize.height;
        configCmd_.minFps = profile_->fpsRanges[0].minFps;
        configCmd_.maxFps = profile_->fpsRanges[0].maxFps;
        configCmd_.rc = 0;
        workerCv_.notify_one();

        const bool completed = cmdCv_.wait_for(
            lock, std::chrono::milliseconds(timeouts_.flushWaitMs),
            [this] { return configCmd_.done || closing_; });
        const int rc = completed ? configCmd_.rc : -ENODEV;
        configCmd_.pending = false;
        configCmd_.done = false;
        configuring_ = false;

        if (!completed || rc == -ENODEV) {
            latchFatalLocked(0);
        }

        if (closing_ || fatal_.load(std::memory_order_acquire)) {
            maybeEmitPendingDeviceErrorLocked();
            drainCv_.notify_all();
            return -ENODEV;
        }
        if (rc != 0) {
            drainCv_.notify_all();
            return rc;
        }

        std::vector<EngineStream> committed;
        committed.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            EngineStream st;
            st.id = nextStreamId_++;
            st.frameworkStream = frameworkStreams[i];
            st.width = specs[i].width;
            st.height = specs[i].height;
            st.isBlob = (specs[i].format == kFmtBlob);
            if (specs[i].format == kFmtImplDefined) {
                st.format = (specs[i].usage & kUsageVideoEncoder) != 0
                                ? kFmtExynosNv21M
                                : kFmtYCrCb420Sp;
            } else {
                st.format = specs[i].format;
            }
            st.maxBuffers = st.isBlob ? kMaxBlobBuffers : kMaxPreviewBuffers;
            committed.push_back(st);
        }

        activeStreams_ = committed;
        streamPlan_ = plan;
        configured_ = true;
        ++configEpoch_;
        controlsApplied_ = false;
        ++afGen_;
        afActiveGen_ = 0;
        afState_ = kAfStateInactive;
        lensState_ = kLensStateStationary;
        outStreams = std::move(committed);
    }

    drainCv_.notify_all();
    return 0;
}

int Hal3Engine::submitRequest(EngineRequest&& request, bool alreadyEntered) {
    if (request.buffers.empty()) return -EINVAL;

    std::unique_lock<std::mutex> lock(mu_);
    if (closing_ || closed_ || fatal_.load(std::memory_order_acquire)) return -ENODEV;
    if (!opened_ || !initialized_) return -ENOSYS;
    if (!configured_ || configuring_) return -EINVAL;

    struct EnteringGuard {
        size_t& count;
        std::condition_variable& cv;
        bool own;
        ~EnteringGuard() {
            if (own && count > 0) {
                --count;
                if (count == 0) cv.notify_all();
            }
        }
    } guard{enteringRequests_, drainCv_, !alreadyEntered};
    if (!alreadyEntered) {
        ++enteringRequests_;
    }

    if (inFlightFrames_.count(request.frameNumber) != 0) {
        return -EINVAL;
    }

    // Validate entire request before taking ownership of any acquire_fence fd.
    for (size_t i = 0; i < request.buffers.size(); ++i) {
        const auto& b = request.buffers[i];
        if (!b.frameworkStream || !b.bufferHandle) return -EINVAL;
        if (inFlightHandles_.count(b.bufferHandle) != 0) return -EINVAL;

        const EngineStream* matched = nullptr;
        for (const auto& s : activeStreams_) {
            if (s.frameworkStream == b.frameworkStream && s.id == b.streamId) {
                matched = &s;
                break;
            }
        }
        if (!matched) return -EINVAL;

        const uint32_t currentForStream = inFlightPerStream_[matched->id];
        if (currentForStream >= matched->maxBuffers) return -EINVAL;

        for (size_t j = i + 1; j < request.buffers.size(); ++j) {
            if (request.buffers[j].streamId == b.streamId ||
                request.buffers[j].bufferHandle == b.bufferHandle) {
                return -EINVAL;
            }
        }
    }

    InternalRequest internal;
    internal.frameNumber = request.frameNumber;
    internal.configEpoch = configEpoch_;
    internal.controls = request.controls;
    internal.afTrigger = request.afTrigger;
    internal.aePrecaptureTrigger = request.aePrecaptureTrigger;
    internal.buffers.reserve(request.buffers.size());
    for (auto& b : request.buffers) {
        InternalBuffer ib;
        ib.streamId = b.streamId;
        ib.frameworkStream = b.frameworkStream;
        ib.bufferHandle = b.bufferHandle;
        ib.width = b.width;
        ib.height = b.height;
        ib.format = b.format;
        ib.isBlob = b.isBlob;
        ib.fence = Fence(b.acquireFence);
        b.acquireFence = -1;
        internal.buffers.push_back(std::move(ib));
    }

    inFlightFrames_.insert(internal.frameNumber);
    for (const auto& b : internal.buffers) {
        inFlightHandles_.insert(b.bufferHandle);
        ++inFlightPerStream_[b.streamId];
    }
    pendingQueue_.push_back(std::move(internal));
    ++inFlightCount_;
    workerCv_.notify_one();
    return 0;
}

int Hal3Engine::flush() {
    std::unique_lock<std::mutex> lock(mu_);
    if (closing_ || closed_ || fatal_.load(std::memory_order_acquire)) return -ENODEV;
    if (!opened_ || !initialized_) return -ENOSYS;
    if (configuring_) return -EBUSY;

    flushing_ = true;
    flushStopRequested_ = true;
    activeStillTicket_ = 0;
    ++afGen_;
    afActiveGen_ = 0;
    triggerCancelPipe();
    workerCv_.notify_all();
    frameCv_.notify_all();
    stillCv_.notify_all();

    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeouts_.flushWaitMs);
    const bool drained = drainCv_.wait_until(lock, deadline, [this] {
        return pendingQueue_.empty() && inFlightCount_ == 0 && enteringRequests_ == 0 &&
               dispatchQueue_.empty() && !workerBusy_ && !dispatchBusy_ && !flushStopRequested_;
    });

    if (!drained) {
        latchFatalLocked(0);
        maybeEmitPendingDeviceErrorLocked();
        return -ENODEV;
    }

    drainCancelPipe();
    flushing_ = false;
    if (fatal_.load(std::memory_order_acquire)) {
        maybeEmitPendingDeviceErrorLocked();
        return -ENODEV;
    }
    return 0;
}

void Hal3Engine::close() {
    std::lock_guard<std::mutex> closeGuard(closeMu_);

    bool shouldJoin = false;
    bool shouldCloseBackend = false;
    {
        std::unique_lock<std::mutex> lock(mu_);
        if (closed_) return;
        closing_ = true;
        flushing_ = true;
        activeStillTicket_ = 0;
        ++afGen_;
        afActiveGen_ = 0;
        triggerCancelPipe();
        workerCv_.notify_all();
        frameCv_.notify_all();
        stillCv_.notify_all();
        cmdCv_.notify_all();
        dispatchCv_.notify_all();

        if (initialized_) {
            const auto deadline = std::chrono::steady_clock::now() +
                                  std::chrono::milliseconds(timeouts_.flushWaitMs);
            drainCv_.wait_until(lock, deadline, [this] {
                return pendingQueue_.empty() && inFlightCount_ == 0 && enteringRequests_ == 0 &&
                       dispatchQueue_.empty() && !workerBusy_ && !dispatchBusy_;
            });
            shouldJoin = true;
        }
        shouldCloseBackend = opened_;
    }

    if (shouldJoin) {
        if (workerThread_.joinable()) {
            workerThread_.join();
        }
        {
            std::lock_guard<std::mutex> lock(mu_);
            dispatchCv_.notify_all();
        }
        if (dispatchThread_.joinable()) {
            dispatchThread_.join();
        }
    }

    if (shouldCloseBackend) {
        backend_->close();
    }

    std::lock_guard<std::mutex> lock(mu_);
    if (cancelPipe_[0] >= 0) {
        ::close(cancelPipe_[0]);
        cancelPipe_[0] = -1;
    }
    if (cancelPipe_[1] >= 0) {
        ::close(cancelPipe_[1]);
        cancelPipe_[1] = -1;
    }
    previewBuf_.clear();
    stillJpeg_.clear();
    inFlightFrames_.clear();
    inFlightHandles_.clear();
    inFlightPerStream_.clear();
    previewRunning_ = false;
    opened_ = false;
    closed_ = true;
}

void Hal3Engine::triggerCancelPipe() {
    if (cancelPipe_[1] >= 0) {
        const uint8_t b = 1;
        for (;;) {
            const ssize_t rc = ::write(cancelPipe_[1], &b, 1);
            if (rc < 0 && errno == EINTR) continue;
            break;
        }
    }
}

void Hal3Engine::drainCancelPipe() {
    if (cancelPipe_[0] >= 0) {
        uint8_t buf[64];
        for (;;) {
            const ssize_t rc = ::read(cancelPipe_[0], buf, sizeof(buf));
            if (rc > 0) continue;
            if (rc < 0 && errno == EINTR) continue;
            break;
        }
    }
}

int64_t Hal3Engine::nextMonotonicTimestamp(int64_t candidateNs) {
    int64_t ts = candidateNs > 0 ? candidateNs : steadyNowNs();
    if (ts <= lastDeliveredTsNs_) {
        ts = lastDeliveredTsNs_ + 1;
    }
    lastDeliveredTsNs_ = ts;
    return ts;
}

void Hal3Engine::enqueueDispatch(DispatchItem&& item) {
    {
        std::lock_guard<std::mutex> lock(mu_);
        dispatchQueue_.push_back(std::move(item));
        dispatchCv_.notify_one();
    }
}

void Hal3Engine::retireRequestLocked(uint32_t frameNumber, const EngineResult& result) {
    inFlightFrames_.erase(frameNumber);
    for (const auto& br : result.buffers) {
        inFlightHandles_.erase(br.bufferHandle);
        auto it = inFlightPerStream_.find(br.streamId);
        if (it != inFlightPerStream_.end()) {
            if (it->second > 1) {
                --it->second;
            } else {
                inFlightPerStream_.erase(it);
            }
        }
    }
    if (inFlightCount_ > 0) {
        --inFlightCount_;
    }
}

void Hal3Engine::failRequest(InternalRequest& req, bool emitRequestError) {
    errorFrames_.fetch_add(1, std::memory_order_relaxed);
    if (emitRequestError) {
        DispatchItem err;
        err.kind = DispatchItem::Kind::Error;
        err.frameNumber = req.frameNumber;
        err.errorStream = nullptr;
        err.errorCode = kErrRequest;
        enqueueDispatch(std::move(err));
    }

    DispatchItem res;
    res.kind = DispatchItem::Kind::Result;
    res.frameNumber = req.frameNumber;
    res.completesRequest = true;
    res.result.frameNumber = req.frameNumber;
    res.result.hasMetadata = false;
    res.result.buffers.reserve(req.buffers.size());
    for (auto& b : req.buffers) {
        EngineBufferResult br;
        br.streamId = b.streamId;
        br.frameworkStream = b.frameworkStream;
        br.bufferHandle = b.bufferHandle;
        br.ok = false;
        br.releaseFence = b.fence.release();
        res.result.buffers.push_back(br);
    }
    enqueueDispatch(std::move(res));
}

void Hal3Engine::latchFatalLocked(uint32_t frameNumber) {
    fatal_.store(true, std::memory_order_release);
    if (!deviceErrorSent_) {
        pendingDeviceError_ = true;
        pendingDeviceErrorFrame_ = frameNumber;
    }
    activeStillTicket_ = 0;
    triggerCancelPipe();
    frameCv_.notify_all();
    stillCv_.notify_all();
    workerCv_.notify_all();
}

void Hal3Engine::maybeEmitPendingDeviceErrorLocked() {
    if (!pendingDeviceError_ || deviceErrorSent_ || !initialized_ || closing_ || configuring_) {
        return;
    }
    if (!pendingQueue_.empty() || workerBusy_ || inFlightCount_ != 0 ||
        !dispatchQueue_.empty() || dispatchBusy_) {
        return;
    }
    deviceErrorSent_ = true;
    pendingDeviceError_ = false;
    DispatchItem devErr;
    devErr.kind = DispatchItem::Kind::Error;
    devErr.frameNumber = pendingDeviceErrorFrame_;
    devErr.errorCode = kErrDevice;
    dispatchQueue_.push_back(std::move(devErr));
    dispatchCv_.notify_one();
}

void Hal3Engine::runConfigureCommand() {
    uint32_t w = 0;
    uint32_t h = 0;
    int32_t minFps = 15;
    int32_t maxFps = 30;
    {
        std::lock_guard<std::mutex> lock(mu_);
        w = configCmd_.width;
        h = configCmd_.height;
        minFps = configCmd_.minFps;
        maxFps = configCmd_.maxFps;
    }

    if (profile_->hasAutoFocus) {
        backend_->cancelAutoFocus();
    }
    if (previewRunning_ || backend_->isPreviewRunning()) {
        backend_->stopPreview();
        previewRunning_ = false;
    }

    const int rc = backend_->configurePreview(w, h, minFps, maxFps);

    {
        std::lock_guard<std::mutex> lock(mu_);
        previewBuf_.clear();
        previewW_ = 0;
        previewH_ = 0;
        previewTsNs_ = 0;
        previewSeq_ = 0;
        lastConsumedPreviewSeq_ = 0;
        configCmd_.rc = rc;
        configCmd_.done = true;
        cmdCv_.notify_all();
    }
}

void Hal3Engine::runFlushStop() {
    if (profile_->hasAutoFocus) {
        backend_->cancelAutoFocus();
    }
    backend_->cancelPicture();
    if (previewRunning_ || backend_->isPreviewRunning()) {
        backend_->stopPreview();
        previewRunning_ = false;
    }
    std::lock_guard<std::mutex> lock(mu_);
    previewBuf_.clear();
    previewW_ = 0;
    previewH_ = 0;
    previewTsNs_ = 0;
    previewSeq_ = 0;
    lastConsumedPreviewSeq_ = 0;
    afState_ = kAfStateInactive;
    lensState_ = kLensStateStationary;
    flushStopRequested_ = false;
    drainCv_.notify_all();
}

void Hal3Engine::workerLoop() {
    for (;;) {
        bool doConfigure = false;
        bool doFlushStop = false;
        InternalRequest req;
        bool hasReq = false;

        {
            std::unique_lock<std::mutex> lock(mu_);
            workerCv_.wait(lock, [this] {
                return !pendingQueue_.empty() || (configCmd_.pending && !configCmd_.done) ||
                       flushStopRequested_ || closing_;
            });

            if (!pendingQueue_.empty()) {
                req = std::move(pendingQueue_.front());
                pendingQueue_.pop_front();
                hasReq = true;
                workerBusy_ = true;
            } else if (configCmd_.pending && !configCmd_.done) {
                doConfigure = true;
                workerBusy_ = true;
            } else if (flushStopRequested_) {
                doFlushStop = true;
                workerBusy_ = true;
            } else if (closing_) {
                workerExited_ = true;
                dispatchCv_.notify_all();
                break;
            }
        }

        if (hasReq) {
            processOneRequest(req);
        } else if (doConfigure) {
            runConfigureCommand();
        } else if (doFlushStop) {
            runFlushStop();
        }

        {
            std::lock_guard<std::mutex> lock(mu_);
            workerBusy_ = false;
            maybeEmitPendingDeviceErrorLocked();
            drainCv_.notify_all();
        }
    }
}

void Hal3Engine::dispatchLoop() {
    for (;;) {
        DispatchItem item;
        {
            std::unique_lock<std::mutex> lock(mu_);
            dispatchCv_.wait(lock, [this] {
                return !dispatchQueue_.empty() || (closing_ && workerExited_);
            });
            if (dispatchQueue_.empty()) {
                if (closing_ && workerExited_) break;
                continue;
            }
            item = std::move(dispatchQueue_.front());
            dispatchQueue_.pop_front();
            if (item.completesRequest) {
                retireRequestLocked(item.frameNumber, item.result);
            }
            dispatchBusy_ = true;
        }

        if (item.kind == DispatchItem::Kind::Shutter) {
            callbacks_.onShutter(item.frameNumber, item.timestampNs);
        } else if (item.kind == DispatchItem::Kind::Error) {
            callbacks_.onError(item.frameNumber, item.errorStream, item.errorCode);
        } else {
            callbacks_.onResult(item.result);
        }

        {
            std::lock_guard<std::mutex> lock(mu_);
            dispatchBusy_ = false;
            maybeEmitPendingDeviceErrorLocked();
            drainCv_.notify_all();
        }
    }
}

bool Hal3Engine::applyRequestControlsAndStart(InternalRequest& req) {
    if (isCancelled()) return false;

    if (!controlsApplied_ || req.controls != appliedControls_) {
        const int rc = backend_->applyControls(req.controls);
        if (rc != 0) {
            controlsApplied_ = false;
            return false;
        }
        appliedControls_ = req.controls;
        controlsApplied_ = true;
    }

    if (isCancelled()) return false;

    if (!previewRunning_) {
        const int rc = backend_->startPreview();
        if (rc != 0) {
            std::lock_guard<std::mutex> lock(mu_);
            latchFatalLocked(req.frameNumber);
            return false;
        }
        previewRunning_ = true;
    }

    if (profile_->hasAutoFocus) {
        const bool afActiveMode = (appliedControls_.afMode != 0);
        if (!afActiveMode) {
            std::lock_guard<std::mutex> lock(mu_);
            if (afActiveGen_ != 0) {
                ++afGen_;
                afActiveGen_ = 0;
            }
            afState_ = kAfStateInactive;
            lensState_ = kLensStateStationary;
        } else if (req.afTrigger == kAfTriggerStart) {
            {
                std::lock_guard<std::mutex> lock(mu_);
                ++afGen_;
                afActiveGen_ = afGen_;
                afStartTime_ = std::chrono::steady_clock::now();
                afState_ = kAfStateActiveScan;
                lensState_ = kLensStateMoving;
            }
            if (backend_->autoFocus() != 0) {
                std::lock_guard<std::mutex> lock(mu_);
                afActiveGen_ = 0;
                afState_ = kAfStateNotFocusedLocked;
                lensState_ = kLensStateStationary;
            }
        } else if (req.afTrigger == kAfTriggerCancel) {
            backend_->cancelAutoFocus();
            std::lock_guard<std::mutex> lock(mu_);
            ++afGen_;
            afActiveGen_ = 0;
            afState_ = kAfStateInactive;
            lensState_ = kLensStateStationary;
        } else {
            bool timedOut = false;
            {
                std::lock_guard<std::mutex> lock(mu_);
                if (afActiveGen_ != 0 && afState_ == kAfStateActiveScan) {
                    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                             std::chrono::steady_clock::now() - afStartTime_)
                                             .count();
                    if (elapsed >= timeouts_.afTimeoutMs) {
                        timedOut = true;
                        afActiveGen_ = 0;
                        afState_ = kAfStateNotFocusedLocked;
                        lensState_ = kLensStateStationary;
                    }
                }
            }
            if (timedOut) {
                backend_->cancelAutoFocus();
            }
        }
    }
    return true;
}

Hal3Engine::PreviewSample Hal3Engine::acquirePreviewFrame() {
    PreviewSample out;
    std::unique_lock<std::mutex> lock(mu_);
    const uint64_t wantSeq = lastConsumedPreviewSeq_ + 1;
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeouts_.previewWaitMs);
    frameCv_.wait_until(lock, deadline, [this, wantSeq] {
        return previewSeq_ >= wantSeq || flushing_ || closing_ ||
               fatal_.load(std::memory_order_acquire);
    });
    if (flushing_ || closing_ || fatal_.load(std::memory_order_acquire)) {
        return out;
    }
    if (previewSeq_ >= wantSeq && !previewBuf_.empty()) {
        out.data = previewBuf_;
        out.width = previewW_;
        out.height = previewH_;
        out.timestampNs = previewTsNs_;
        lastConsumedPreviewSeq_ = previewSeq_;
        out.valid = true;
    }
    return out;
}

Hal3Engine::StillSample Hal3Engine::captureStillJpeg(uint32_t expectedW, uint32_t expectedH) {
    StillSample out;
    uint64_t myTicket = 0;
    {
        std::lock_guard<std::mutex> lock(mu_);
        if (flushing_ || closing_ || fatal_.load(std::memory_order_acquire)) {
            return out;
        }
        myTicket = nextStillTicket_++;
        activeStillTicket_ = myTicket;
        stillShutterSeen_ = false;
        stillShutterTsNs_ = 0;
        stillJpegReady_ = false;
        stillFailed_ = false;
        stillJpeg_.clear();
    }

    bool needCancel = false;
    const int takeRc = backend_->takePicture();
    if (takeRc == 0) {
        std::unique_lock<std::mutex> lock(mu_);
        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::milliseconds(timeouts_.stillWaitMs);
        stillCv_.wait_until(lock, deadline, [this, myTicket] {
            return (activeStillTicket_ == myTicket && (stillJpegReady_ || stillFailed_)) ||
                   flushing_ || closing_ || fatal_.load(std::memory_order_acquire);
        });

        if (activeStillTicket_ == myTicket && stillJpegReady_ &&
            !flushing_ && !closing_ && !fatal_.load(std::memory_order_acquire)) {
            out.jpeg = std::move(stillJpeg_);
            if (stillShutterSeen_ && stillShutterTsNs_ > 0) {
                out.shutterTsNs = stillShutterTsNs_;
            }
            size_t trimmedLen = 0;
            if (validateJpegPayload(out.jpeg.data(), out.jpeg.size(), expectedW, expectedH,
                                    trimmedLen)) {
                out.jpeg.resize(trimmedLen);
                out.valid = true;
            } else {
                out.jpeg.clear();
            }
        } else {
            needCancel = true;
        }
        activeStillTicket_ = 0;
    } else {
        std::lock_guard<std::mutex> lock(mu_);
        activeStillTicket_ = 0;
    }

    if (needCancel || isCancelled()) {
        backend_->cancelPicture();
    }

    previewRunning_ = backend_->isPreviewRunning();
    if (!isCancelled() && !previewRunning_) {
        if (backend_->startPreview() == 0) {
            previewRunning_ = true;
        } else {
            std::lock_guard<std::mutex> lock(mu_);
            latchFatalLocked(0);
        }
    }
    return out;
}

size_t Hal3Engine::writeOutputBuffers(InternalRequest& req, const PreviewSample& preview,
                                      const StillSample& still,
                                      std::vector<EngineBufferResult>& outBufs) {
    const auto fenceDeadline = std::chrono::steady_clock::now() +
                               std::chrono::milliseconds(timeouts_.fenceWaitMs);
    outBufs.clear();
    outBufs.reserve(req.buffers.size());
    size_t okCount = 0;

    for (auto& b : req.buffers) {
        EngineBufferResult br;
        br.streamId = b.streamId;
        br.frameworkStream = b.frameworkStream;
        br.bufferHandle = b.bufferHandle;
        br.ok = false;
        br.releaseFence = -1;

        if (isCancelled() || !b.fence.wait(fenceDeadline, cancelPipe_[0]) || isCancelled()) {
            br.releaseFence = b.fence.release();
            outBufs.push_back(br);
            continue;
        }

        if (b.isBlob) {
            if (still.valid) {
                br.ok = writer_->writeBlob(b.bufferHandle, still.jpeg.data(), still.jpeg.size());
            }
        } else {
            if (preview.valid) {
                br.ok = writer_->writeYuv(b.bufferHandle, b.width, b.height, b.format,
                                          preview.data.data(), preview.data.size(),
                                          preview.width, preview.height);
            }
        }
        if (br.ok) {
            ++okCount;
        }
        outBufs.push_back(br);
    }
    return okCount;
}

void Hal3Engine::deliverOutcome(InternalRequest& req, std::vector<EngineBufferResult>&& outBufs,
                                size_t okCount, int64_t frameTsNs) {
    if (okCount == 0) {
        errorFrames_.fetch_add(1, std::memory_order_relaxed);
        DispatchItem err;
        err.kind = DispatchItem::Kind::Error;
        err.frameNumber = req.frameNumber;
        err.errorStream = nullptr;
        err.errorCode = kErrRequest;
        enqueueDispatch(std::move(err));

        DispatchItem res;
        res.kind = DispatchItem::Kind::Result;
        res.frameNumber = req.frameNumber;
        res.completesRequest = true;
        res.result.frameNumber = req.frameNumber;
        res.result.hasMetadata = false;
        res.result.buffers = std::move(outBufs);
        enqueueDispatch(std::move(res));
        return;
    }

    uint8_t afSnap = kAfStateInactive;
    uint8_t lensSnap = kLensStateStationary;
    int64_t tsNs = 0;
    {
        std::lock_guard<std::mutex> lock(mu_);
        tsNs = nextMonotonicTimestamp(frameTsNs);
        afSnap = profile_->hasAutoFocus ? afState_ : kAfStateInactive;
        lensSnap = profile_->hasAutoFocus ? lensState_ : kLensStateStationary;
    }

    DispatchItem shutter;
    shutter.kind = DispatchItem::Kind::Shutter;
    shutter.frameNumber = req.frameNumber;
    shutter.timestampNs = tsNs;
    enqueueDispatch(std::move(shutter));

    for (const auto& br : outBufs) {
        if (!br.ok) {
            DispatchItem bufErr;
            bufErr.kind = DispatchItem::Kind::Error;
            bufErr.frameNumber = req.frameNumber;
            bufErr.errorStream = br.frameworkStream;
            bufErr.errorCode = kErrBuffer;
            enqueueDispatch(std::move(bufErr));
        }
    }

    DispatchItem res;
    res.kind = DispatchItem::Kind::Result;
    res.frameNumber = req.frameNumber;
    res.completesRequest = true;
    res.result.frameNumber = req.frameNumber;
    res.result.hasMetadata = true;
    res.result.timestampNs = tsNs;
    res.result.appliedControls = appliedControls_;
    res.result.appliedControls.captureIntent = req.controls.captureIntent;
    res.result.afTrigger = req.afTrigger;
    res.result.aePrecaptureTrigger = req.aePrecaptureTrigger;
    res.result.afState = afSnap;
    res.result.aeState = (req.aePrecaptureTrigger == kAePrecaptureStart) ? kAeStatePrecapture
                                                                         : kAeStateConverged;
    res.result.awbState = kAwbStateConverged;
    res.result.flashState = kFlashStateUnavailable;
    res.result.lensState = lensSnap;
    res.result.buffers = std::move(outBufs);
    completedFrames_.fetch_add(1, std::memory_order_relaxed);
    enqueueDispatch(std::move(res));
}

void Hal3Engine::processOneRequest(InternalRequest& req) {
    bool abortNow = false;
    {
        std::lock_guard<std::mutex> lock(mu_);
        abortNow = flushing_ || closing_ || fatal_.load(std::memory_order_acquire) ||
                   (req.configEpoch != configEpoch_);
    }
    if (abortNow) {
        failRequest(req, true);
        return;
    }

    bool hasBlob = false;
    bool hasYuv = false;
    uint32_t blobW = 0;
    uint32_t blobH = 0;
    for (const auto& b : req.buffers) {
        if (b.isBlob) {
            hasBlob = true;
            blobW = b.width;
            blobH = b.height;
        } else {
            hasYuv = true;
        }
    }

    if (hasBlob) {
        req.controls.pictureWidth = blobW;
        req.controls.pictureHeight = blobH;
    } else if (streamPlan_.hasJpeg) {
        req.controls.pictureWidth = streamPlan_.jpegSize.width;
        req.controls.pictureHeight = streamPlan_.jpegSize.height;
    }

    if (!applyRequestControlsAndStart(req)) {
        failRequest(req, true);
        return;
    }

    PreviewSample preview;
    if (hasYuv) {
        preview = acquirePreviewFrame();
        if (isCancelled()) {
            failRequest(req, true);
            return;
        }
    }

    StillSample still;
    if (hasBlob) {
        still = captureStillJpeg(blobW, blobH);
        if (isCancelled()) {
            failRequest(req, true);
            return;
        }
    }

    int64_t frameTsNs = preview.valid ? preview.timestampNs : 0;
    if (still.valid && still.shutterTsNs > 0) {
        frameTsNs = still.shutterTsNs;
    }

    std::vector<EngineBufferResult> outBufs;
    const size_t okCount = writeOutputBuffers(req, preview, still, outBufs);
    deliverOutcome(req, std::move(outBufs), okCount, frameTsNs);
}

void Hal3Engine::onBackendPreview(const uint8_t* data, size_t bytes, uint32_t w, uint32_t h,
                                  int64_t tsNs) {
    if (!data || w == 0 || h == 0 || (w & 1) || (h & 1)) return;
    if (w > SIZE_MAX / h) return;
    const size_t yLen = static_cast<size_t>(w) * h;
    if (yLen > SIZE_MAX - yLen / 2) return;
    const size_t need = yLen + yLen / 2;
    if (bytes < need) return;

    std::lock_guard<std::mutex> lock(mu_);
    if (closing_ || flushing_ || configuring_ || !configured_) return;
    previewBuf_.resize(need);
    std::memcpy(previewBuf_.data(), data, need);
    previewW_ = w;
    previewH_ = h;
    previewTsNs_ = tsNs > 0 ? tsNs : steadyNowNs();
    ++previewSeq_;
    frameCv_.notify_one();
}

void Hal3Engine::onBackendShutter(int64_t tsNs) {
    std::lock_guard<std::mutex> lock(mu_);
    if (activeStillTicket_ != 0 && !stillShutterSeen_) {
        stillShutterSeen_ = true;
        stillShutterTsNs_ = tsNs > 0 ? tsNs : steadyNowNs();
    }
}

void Hal3Engine::onBackendJpeg(const uint8_t* data, size_t bytes) {
    std::lock_guard<std::mutex> lock(mu_);
    if (activeStillTicket_ == 0 || stillJpegReady_ || stillFailed_ || closing_ || flushing_) {
        return;
    }
    if (!data || bytes < 16 || bytes > profile_->maxJpegBytes) {
        stillFailed_ = true;
    } else {
        stillJpeg_.assign(data, data + bytes);
        stillJpegReady_ = true;
    }
    stillCv_.notify_one();
}

void Hal3Engine::onBackendAutoFocus(bool focused) {
    std::lock_guard<std::mutex> lock(mu_);
    if (!profile_->hasAutoFocus || afActiveGen_ == 0 || afState_ != kAfStateActiveScan) return;
    afActiveGen_ = 0;
    afState_ = focused ? kAfStateFocusedLocked : kAfStateNotFocusedLocked;
    lensState_ = kLensStateStationary;
}

void Hal3Engine::onBackendError(int32_t /*code*/) {
    std::lock_guard<std::mutex> lock(mu_);
    latchFatalLocked(0);
    maybeEmitPendingDeviceErrorLocked();
}

}  // namespace chagall
