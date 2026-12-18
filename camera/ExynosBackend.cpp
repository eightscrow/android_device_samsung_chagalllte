// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "ExynosBackend.h"

#include <android/log.h>
#include <camera/CameraParameters.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <hardware/camera.h>
#include <ion.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <new>
#include <unordered_map>

#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, "ChagallCameraHAL", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ChagallCameraHAL", __VA_ARGS__)

static_assert(sizeof(camera_memory_t) == 16);
static_assert(sizeof(android::CameraParameters) == 24);

namespace chagall {

namespace {

constexpr char kLibraryPath[] = "/vendor/lib/libexynoscamera.so";
constexpr size_t kHwImplSize = 4296;
constexpr size_t kGuardBytes = 64;
constexpr uint8_t kLeadCanary = 0xA5;
constexpr uint8_t kTailCanary = 0x5A;
constexpr uint32_t kIonMemMagic = 0x43484147u;
constexpr size_t kMaxIonHeapBytes = 64u * 1024u * 1024u;

bool sameFile(const char* path) {
    struct stat expected{}, actual{};
    return path && stat(kLibraryPath, &expected) == 0 && stat(path, &actual) == 0 &&
           expected.st_dev == actual.st_dev && expected.st_ino == actual.st_ino;
}

struct BackendApi {
    using CtorFn = void (*)(void*, int, camera_device_t*);
    using DtorFn = void (*)(void*);
    using SetCallbacksFn = void (*)(void*, camera_notify_callback, camera_data_callback,
                                    camera_data_timestamp_callback, camera_request_memory, void*);
    using MsgTypeFn = void (*)(void*, int32_t);
    using StartPreviewFn = int (*)(void*);
    using StopPreviewFn = void (*)(void*);
    using PreviewEnabledFn = bool (*)(const void*);
    using TakePictureFn = int (*)(void*);
    using CancelPictureFn = int (*)(void*);
    using AutoFocusFn = int (*)(void*);
    using CancelAutoFocusFn = int (*)(void*);
    using SetParamsFn = int (*)(void*, const android::CameraParameters&);
    using GetParamsFn = android::CameraParameters* (*)(android::CameraParameters*, const void*);

    CtorFn ctor = nullptr;
    DtorFn dtor = nullptr;
    SetCallbacksFn setCallbacks = nullptr;
    MsgTypeFn enableMsgType = nullptr;
    MsgTypeFn disableMsgType = nullptr;
    StartPreviewFn startPreviewLocked = nullptr;
    StopPreviewFn stopPreviewLocked = nullptr;
    PreviewEnabledFn previewEnabled = nullptr;
    TakePictureFn takePicture = nullptr;
    CancelPictureFn cancelPicture = nullptr;
    AutoFocusFn autoFocus = nullptr;
    CancelAutoFocusFn cancelAutoFocus = nullptr;
    SetParamsFn setParametersLocked = nullptr;
    GetParamsFn getParameters = nullptr;
};

template <typename Fn>
bool resolveSym(void* handle, const char* name, Fn& out) {
    Dl_info info{};
    void* sym = dlsym(handle, name);
    if (!sym || !dladdr(sym, &info) || !sameFile(info.dli_fname)) {
        LOGE("missing or foreign symbol: %s", name);
        return false;
    }
    out = reinterpret_cast<Fn>(sym);
    return true;
}

struct IonMem {
    camera_memory_t mem;
    void* base;
    size_t bufSize;
    unsigned count;
    size_t total;
    int fd;
    uint32_t magic;
    int refCount;
};

struct SharedVendorRuntime {
    std::mutex mu;
    void* dlHandle = nullptr;
    BackendApi api{};
    int ionClient = -1;
    std::atomic<int> activeHeaps{0};
    std::atomic<bool> quarantined{false};

    std::mutex heapsMu;
    std::unordered_map<const camera_memory_t*, IonMem*> liveHeaps;

    static SharedVendorRuntime& instance() {
        static SharedVendorRuntime rt;
        return rt;
    }

    bool ensureLoaded() {
        if (quarantined.load(std::memory_order_acquire)) {
            LOGE("backend runtime quarantined after prior memory anomaly");
            return false;
        }
        std::lock_guard<std::mutex> lock(mu);
        if (dlHandle && ionClient >= 0) return true;

        if (!dlHandle) {
            void* h = dlopen(kLibraryPath, RTLD_NOW | RTLD_LOCAL);
            if (!h) {
                LOGE("dlopen(%s) failed: %s", kLibraryPath, dlerror());
                return false;
            }
            BackendApi parsed{};
            const bool ok =
                resolveSym(h, "_ZN7android18ExynosCameraHWImplC1EiP13camera_device", parsed.ctor) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImplD1Ev", parsed.dtor) &&
                resolveSym(h,
                           "_ZN7android18ExynosCameraHWImpl12setCallbacksEPFviiiPvEPFviPK13camera_memoryjP21camera_frame_metadataS1_EPFvxiS6_jS1_EPFPS4_ijjS1_ES1_",
                           parsed.setCallbacks) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl13enableMsgTypeEi",
                           parsed.enableMsgType) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl14disableMsgTypeEi",
                           parsed.disableMsgType) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl18startPreviewLockedEv",
                           parsed.startPreviewLocked) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl17stopPreviewLockedEv",
                           parsed.stopPreviewLocked) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl14previewEnabledEv",
                           parsed.previewEnabled) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl11takePictureEv",
                           parsed.takePicture) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl13cancelPictureEv",
                           parsed.cancelPicture) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl9autoFocusEv", parsed.autoFocus) &&
                resolveSym(h, "_ZN7android18ExynosCameraHWImpl15cancelAutoFocusEv",
                           parsed.cancelAutoFocus) &&
                resolveSym(h,
                           "_ZN7android18ExynosCameraHWImpl19setParametersLockedERKNS_16CameraParametersE",
                           parsed.setParametersLocked) &&
                resolveSym(h, "_ZNK7android18ExynosCameraHWImpl13getParametersEv",
                           parsed.getParameters);
            if (!ok) {
                dlclose(h);
                return false;
            }
            dlHandle = h;
            api = parsed;
        }

        if (ionClient < 0) {
            const int c = ion_client_create();
            if (c < 0) {
                LOGE("ion_client_create failed errno=%d", errno);
                return false;
            }
            fcntl(c, F_SETFD, FD_CLOEXEC);
            ionClient = c;
        }
        return true;
    }
};

void destroyIonMem(IonMem* rec) {
    rec->magic = 0;
    if (rec->base && rec->base != MAP_FAILED) {
        munmap(rec->base, rec->total);
    }
    if (rec->fd >= 0) {
        ion_free(rec->fd);
    }
    SharedVendorRuntime::instance().activeHeaps.fetch_sub(1, std::memory_order_acq_rel);
    delete rec;
}

void ionReleaseMemory(camera_memory_t* mem) {
    if (!mem) return;
    auto& rt = SharedVendorRuntime::instance();

    IonMem* rec = nullptr;
    bool destroyNow = false;
    {
        std::lock_guard<std::mutex> lock(rt.heapsMu);
        auto it = rt.liveHeaps.find(mem);
        if (it == rt.liveHeaps.end()) {
            LOGE("ionReleaseMemory: untracked record %p", mem);
            return;
        }
        rec = it->second;
        if (!rec || rec->magic != kIonMemMagic || &rec->mem != mem) {
            LOGE("ionReleaseMemory: corrupt record %p", mem);
            rt.quarantined.store(true, std::memory_order_release);
            return;
        }
        rt.liveHeaps.erase(it);
        --rec->refCount;
        destroyNow = (rec->refCount == 0);
    }
    if (destroyNow) {
        destroyIonMem(rec);
    }
}

camera_memory_t* ionGetMemory(int fd, size_t bufSize, unsigned int numBufs, void* user) {
    if (bufSize == 0 || numBufs == 0 || bufSize > kMaxIonHeapBytes / numBufs) {
        LOGE("ionGetMemory: invalid size=%zu count=%u", bufSize, numBufs);
        return nullptr;
    }
    const size_t total = bufSize * numBufs;
    int allocFd = -1;
    if (fd < 0) {
        const int client = SharedVendorRuntime::instance().ionClient;
        if (client < 0) return nullptr;
        const unsigned int cachedFlags =
            ION_FLAG_CACHED | ION_FLAG_CACHED_NEEDS_SYNC | ION_FLAG_PRESERVE_KMAP;
        allocFd = ion_alloc(client, total, 0, ION_HEAP_SYSTEM_MASK, cachedFlags);
        if (allocFd < 0) {
            allocFd = ion_alloc(client, total, 0, ION_HEAP_SYSTEM_MASK, 0);
        }
        if (allocFd < 0) {
            LOGE("ionGetMemory: ion_alloc failed total=%zu errno=%d", total, errno);
            return nullptr;
        }
        fcntl(allocFd, F_SETFD, FD_CLOEXEC);
    } else {
        allocFd = fcntl(fd, F_DUPFD_CLOEXEC, 0);
        if (allocFd < 0) {
            LOGE("ionGetMemory: dup fd=%d failed errno=%d", fd, errno);
            return nullptr;
        }
        struct stat st{};
        if (fstat(allocFd, &st) == 0 && st.st_size > 0 &&
            static_cast<size_t>(st.st_size) < total) {
            LOGE("ionGetMemory: supplied fd=%d shorter than %zu", fd, total);
            ion_free(allocFd);
            return nullptr;
        }
    }

    void* base = mmap(nullptr, total, PROT_READ | PROT_WRITE, MAP_SHARED, allocFd, 0);
    if (base == MAP_FAILED || base == nullptr) {
        if (base == nullptr) munmap(base, total);
        ion_free(allocFd);
        LOGE("ionGetMemory: mmap failed total=%zu fd=%d errno=%d", total, allocFd, errno);
        return nullptr;
    }

    auto* rec = new (std::nothrow) IonMem{
        camera_memory_t{base, total, nullptr, ionReleaseMemory},
        base,
        bufSize,
        numBufs,
        total,
        allocFd,
        kIonMemMagic,
        1,
    };
    if (!rec) {
        munmap(base, total);
        ion_free(allocFd);
        return nullptr;
    }
    rec->mem.handle = rec;

    if (user != nullptr) {
        *static_cast<int*>(user) = allocFd;
    }

    auto& rt = SharedVendorRuntime::instance();
    {
        std::lock_guard<std::mutex> lock(rt.heapsMu);
        rt.liveHeaps.emplace(&rec->mem, rec);
    }
    rt.activeHeaps.fetch_add(1, std::memory_order_acq_rel);
    return &rec->mem;
}

struct CallbackRegistry {
    std::mutex mu;
    std::condition_variable drainCv;
    uint32_t nextToken = 1;
    uint32_t activeToken = 0;
    uint32_t previewW = 0;
    uint32_t previewH = 0;
    int inFlight = 0;
    BackendCallbacks callbacks;

    static CallbackRegistry& instance() {
        static CallbackRegistry reg;
        return reg;
    }

    uint32_t registerSession(BackendCallbacks cb) {
        std::lock_guard<std::mutex> lock(mu);
        if (nextToken == 0) return 0;
        const uint32_t tok = nextToken++;
        activeToken = tok;
        callbacks = std::move(cb);
        return tok;
    }

    void updatePreviewGeometry(uint32_t token, uint32_t w, uint32_t h) {
        std::lock_guard<std::mutex> lock(mu);
        if (activeToken == token) {
            previewW = w;
            previewH = h;
        }
    }

    void drainInFlight() {
        std::unique_lock<std::mutex> lock(mu);
        drainCv.wait(lock, [this] { return inFlight == 0; });
    }

    void revokeAndDrain(uint32_t token) {
        std::unique_lock<std::mutex> lock(mu);
        if (activeToken == token) {
            activeToken = 0;
        }
        drainCv.wait(lock, [this] { return inFlight == 0; });
        callbacks = {};
    }

    bool acquireLease(void* opaque, BackendCallbacks& cbOut, uint32_t& wOut, uint32_t& hOut) {
        const auto token = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(opaque));
        if (token == 0) return false;
        std::lock_guard<std::mutex> lock(mu);
        if (activeToken != token) return false;
        ++inFlight;
        cbOut = callbacks;
        wOut = previewW;
        hOut = previewH;
        return true;
    }

    void releaseLease() {
        std::lock_guard<std::mutex> lock(mu);
        if (inFlight > 0) --inFlight;
        if (inFlight == 0) {
            drainCv.notify_all();
        }
    }
};

int64_t monotonicNowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

void onHal1Notify(int32_t msgType, int32_t ext1, int32_t /*ext2*/, void* user) {
    BackendCallbacks cb;
    uint32_t w = 0, h = 0;
    if (!CallbackRegistry::instance().acquireLease(user, cb, w, h)) return;

    if (msgType == CAMERA_MSG_SHUTTER && cb.onShutter) {
        cb.onShutter(monotonicNowNs());
    } else if (msgType == CAMERA_MSG_FOCUS && cb.onAutoFocus) {
        cb.onAutoFocus(ext1 != 0);
    } else if (msgType == CAMERA_MSG_ERROR && cb.onError) {
        cb.onError(ext1);
    }

    CallbackRegistry::instance().releaseLease();
}

void onHal1Data(int32_t msgType, const camera_memory_t* mem, unsigned int index,
                camera_frame_metadata_t* /*metadata*/, void* user) {
    BackendCallbacks cb;
    uint32_t w = 0, h = 0;
    if (!CallbackRegistry::instance().acquireLease(user, cb, w, h)) return;

    if (mem) {
        auto& rt = SharedVendorRuntime::instance();
        IonMem* rec = nullptr;
        const uint8_t* slot = nullptr;
        size_t slotBytes = 0;

        {
            std::lock_guard<std::mutex> lock(rt.heapsMu);
            auto it = rt.liveHeaps.find(mem);
            if (it != rt.liveHeaps.end() && it->second != nullptr &&
                it->second->magic == kIonMemMagic && &it->second->mem == mem &&
                index < it->second->count) {
                IonMem* candidate = it->second;
                ++candidate->refCount;
                rec = candidate;
                slot = static_cast<const uint8_t*>(candidate->base) +
                       static_cast<size_t>(index) * candidate->bufSize;
                slotBytes = candidate->bufSize;
            }
        }

        if (rec) {
            if (msgType == CAMERA_MSG_PREVIEW_FRAME && cb.onPreviewFrame) {
                cb.onPreviewFrame(slot, slotBytes, w, h, monotonicNowNs());
            } else if (msgType == CAMERA_MSG_COMPRESSED_IMAGE && cb.onJpeg) {
                cb.onJpeg(slot, slotBytes);
            }

            bool destroyNow = false;
            {
                std::lock_guard<std::mutex> lock(rt.heapsMu);
                --rec->refCount;
                destroyNow = (rec->refCount == 0);
            }
            if (destroyNow) {
                destroyIonMem(rec);
            }
        }
    }

    CallbackRegistry::instance().releaseLease();
}

void onHal1DataTimestamp(int64_t /*ts*/, int32_t /*msgType*/, const camera_memory_t* /*mem*/,
                         unsigned int /*index*/, void* /*user*/) {
    // Native recording callbacks are disabled.
}

const char* mapAwbMode(uint8_t mode) {
    switch (mode) {
        case 2: return "incandescent";
        case 3: return "fluorescent";
        case 5: return "daylight";
        case 6: return "cloudy-daylight";
        default: return "auto";
    }
}

const char* mapAntibanding(uint8_t mode) {
    switch (mode) {
        case 0: return "off";
        case 1: return "50hz";
        case 2: return "60hz";
        default: return "auto";
    }
}

const char* mapFocusMode(uint8_t afMode, bool hasAutoFocus) {
    if (!hasAutoFocus) return "fixed";
    switch (afMode) {
        case 0: return "auto";
        case 1: return "auto";
        case 2: return "macro";
        case 3: return "continuous-video";
        case 4: return "continuous-picture";
        default: return "continuous-picture";
    }
}

}  // namespace

struct ExynosBackend::Impl {
    int cameraId = -1;
    const SensorProfile* profile = nullptr;
    uint32_t token = 0;
    bool constructed = false;
    uint32_t previewW = 1920;
    uint32_t previewH = 1080;
    int32_t minFps = 15;
    int32_t maxFps = 30;
    camera_device_t dummyDev{};
    alignas(8) uint8_t slab[kGuardBytes + kHwImplSize + kGuardBytes]{};

    void* obj() { return slab + kGuardBytes; }

    android::CameraParameters fetchParams(const BackendApi& api) {
        alignas(android::CameraParameters) uint8_t raw[sizeof(android::CameraParameters)];
        auto* p = reinterpret_cast<android::CameraParameters*>(raw);
        api.getParameters(p, obj());
        android::CameraParameters copy(*p);
        p->~CameraParameters();
        return copy;
    }
};

ExynosBackend::ExynosBackend() = default;

ExynosBackend::~ExynosBackend() {
    close();
}

int ExynosBackend::open(int cameraId, BackendCallbacks callbacks) {
    if (impl_) return -EBUSY;
    const SensorProfile* profile = getSensorProfile(cameraId);
    if (!profile) return -EINVAL;

    auto& rt = SharedVendorRuntime::instance();
    if (!rt.ensureLoaded()) {
        return -ENODEV;
    }

    auto* im = new (std::nothrow) Impl();
    if (!im) return -ENOMEM;

    const uint32_t token = CallbackRegistry::instance().registerSession(std::move(callbacks));
    if (token == 0) {
        delete im;
        return -ENODEV;
    }

    im->cameraId = cameraId;
    im->profile = profile;
    im->token = token;
    memset(im->slab, kLeadCanary, kGuardBytes);
    memset(im->slab + kGuardBytes, 0, kHwImplSize);
    memset(im->slab + kGuardBytes + kHwImplSize, kTailCanary, kGuardBytes);

    im->dummyDev.common.tag = HARDWARE_DEVICE_TAG;
    im->dummyDev.common.version = 1;
    im->dummyDev.priv = im->obj();

    rt.api.ctor(im->obj(), cameraId, &im->dummyDev);
    im->constructed = true;

    void* cookie = reinterpret_cast<void*>(static_cast<uintptr_t>(im->token));
    rt.api.setCallbacks(im->obj(), onHal1Notify, onHal1Data, onHal1DataTimestamp,
                        ionGetMemory, cookie);
    rt.api.enableMsgType(im->obj(), CAMERA_MSG_ERROR | CAMERA_MSG_FOCUS);

    impl_ = im;
    return 0;
}

int ExynosBackend::configurePreview(uint32_t width, uint32_t height,
                                    int32_t minFps, int32_t maxFps) {
    if (!impl_ || !impl_->constructed) return -ENODEV;
    auto& rt = SharedVendorRuntime::instance();

    const android::CameraParameters previous = impl_->fetchParams(rt.api);
    android::CameraParameters params = previous;
    params.setPreviewSize(static_cast<int>(width), static_cast<int>(height));
    params.setPreviewFormat("yuv420sp");
    char fpsStr[32];
    snprintf(fpsStr, sizeof(fpsStr), "%d,%d", minFps * 1000, maxFps * 1000);
    params.set("preview-fps-range", fpsStr);

    const int rc = rt.api.setParametersLocked(impl_->obj(), params);
    if (rc != 0) {
        LOGE("cam%d configurePreview(%ux%u) failed rc=%d", impl_->cameraId, width, height, rc);
        if (rt.api.setParametersLocked(impl_->obj(), previous) != 0) {
            return -ENODEV;
        }
        return rc;
    }

    const android::CameraParameters applied = impl_->fetchParams(rt.api);
    int actualW = 0;
    int actualH = 0;
    applied.getPreviewSize(&actualW, &actualH);
    if (actualW != static_cast<int>(width) || actualH != static_cast<int>(height)) {
        LOGE("cam%d configurePreview(%ux%u) readback mismatch %dx%d",
             impl_->cameraId, width, height, actualW, actualH);
        if (rt.api.setParametersLocked(impl_->obj(), previous) != 0) {
            return -ENODEV;
        }
        return -EINVAL;
    }

    impl_->previewW = width;
    impl_->previewH = height;
    impl_->minFps = minFps;
    impl_->maxFps = maxFps;
    CallbackRegistry::instance().updatePreviewGeometry(impl_->token, width, height);
    return 0;
}

int ExynosBackend::applyControls(const BackendControls& ctrl) {
    if (!impl_ || !impl_->constructed) return -ENODEV;
    auto& rt = SharedVendorRuntime::instance();
    const SensorProfile& prof = *impl_->profile;

    android::CameraParameters params = impl_->fetchParams(rt.api);

    int32_t comp = ctrl.aeExposureComp;
    if (comp < prof.aeCompMin) comp = prof.aeCompMin;
    if (comp > prof.aeCompMax) comp = prof.aeCompMax;
    params.set("exposure-compensation", comp);
    params.set("whitebalance", mapAwbMode(ctrl.awbMode));
    params.set("antibanding", mapAntibanding(ctrl.antibanding));
    params.set("focus-mode", mapFocusMode(ctrl.afMode, prof.hasAutoFocus));
    params.set("flash-mode", "off");

    int32_t zoom = ctrl.zoomIndex;
    if (zoom < 0) zoom = 0;
    if (zoom > 30) zoom = 30;
    params.set("zoom", zoom);

    if (ctrl.minFps > 0 && ctrl.maxFps >= ctrl.minFps) {
        char fpsStr[32];
        snprintf(fpsStr, sizeof(fpsStr), "%d,%d", ctrl.minFps * 1000, ctrl.maxFps * 1000);
        params.set("preview-fps-range", fpsStr);
    }

    if (ctrl.pictureWidth > 0 && ctrl.pictureHeight > 0) {
        params.setPictureSize(static_cast<int>(ctrl.pictureWidth),
                              static_cast<int>(ctrl.pictureHeight));
    }
    params.set("jpeg-quality", static_cast<int>(ctrl.jpegQuality));
    params.set("jpeg-thumbnail-quality", static_cast<int>(ctrl.thumbQuality));
    params.set("jpeg-thumbnail-width", static_cast<int>(ctrl.thumbWidth));
    params.set("jpeg-thumbnail-height", static_cast<int>(ctrl.thumbHeight));
    params.set("rotation", ctrl.jpegOrientation);

    params.remove("gps-latitude");
    params.remove("gps-longitude");
    params.remove("gps-altitude");
    params.remove("gps-timestamp");
    params.remove("gps-processing-method");
    if (ctrl.hasGps) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%.7f", ctrl.gpsLat);
        params.set("gps-latitude", buf);
        snprintf(buf, sizeof(buf), "%.7f", ctrl.gpsLon);
        params.set("gps-longitude", buf);
        snprintf(buf, sizeof(buf), "%.2f", ctrl.gpsAlt);
        params.set("gps-altitude", buf);
        snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(ctrl.gpsTime));
        params.set("gps-timestamp", buf);
    }

    const int rc = rt.api.setParametersLocked(impl_->obj(), params);
    if (rc != 0) {
        LOGW("cam%d applyControls setParametersLocked rc=%d", impl_->cameraId, rc);
    }
    return rc;
}

int ExynosBackend::startPreview() {
    if (!impl_ || !impl_->constructed) return -ENODEV;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.enableMsgType(impl_->obj(),
                         CAMERA_MSG_ERROR | CAMERA_MSG_FOCUS | CAMERA_MSG_PREVIEW_FRAME);
    if (rt.api.previewEnabled(impl_->obj())) {
        return 0;
    }
    const int rc = rt.api.startPreviewLocked(impl_->obj());
    if (rc != 0) {
        LOGE("cam%d startPreviewLocked failed rc=%d", impl_->cameraId, rc);
    }
    return rc;
}

void ExynosBackend::stopPreview() {
    if (!impl_ || !impl_->constructed) return;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.disableMsgType(impl_->obj(), CAMERA_MSG_PREVIEW_FRAME);
    if (rt.api.previewEnabled(impl_->obj())) {
        rt.api.stopPreviewLocked(impl_->obj());
    }
    CallbackRegistry::instance().drainInFlight();
}

bool ExynosBackend::isPreviewRunning() {
    if (!impl_ || !impl_->constructed) return false;
    auto& rt = SharedVendorRuntime::instance();
    return rt.api.previewEnabled(impl_->obj());
}

int ExynosBackend::takePicture() {
    if (!impl_ || !impl_->constructed) return -ENODEV;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.enableMsgType(impl_->obj(),
                         CAMERA_MSG_ERROR | CAMERA_MSG_SHUTTER | CAMERA_MSG_COMPRESSED_IMAGE);
    const int rc = rt.api.takePicture(impl_->obj());
    if (rc != 0) {
        LOGE("cam%d takePicture failed rc=%d", impl_->cameraId, rc);
    }
    return rc;
}

void ExynosBackend::cancelPicture() {
    if (!impl_ || !impl_->constructed) return;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.disableMsgType(impl_->obj(), CAMERA_MSG_SHUTTER | CAMERA_MSG_COMPRESSED_IMAGE);
    rt.api.cancelPicture(impl_->obj());
    CallbackRegistry::instance().drainInFlight();
}

int ExynosBackend::autoFocus() {
    if (!impl_ || !impl_->constructed) return -ENODEV;
    if (!impl_->profile->hasAutoFocus) return 0;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.enableMsgType(impl_->obj(), CAMERA_MSG_FOCUS);
    return rt.api.autoFocus(impl_->obj());
}

void ExynosBackend::cancelAutoFocus() {
    if (!impl_ || !impl_->constructed) return;
    if (!impl_->profile->hasAutoFocus) return;
    auto& rt = SharedVendorRuntime::instance();
    rt.api.cancelAutoFocus(impl_->obj());
}

void ExynosBackend::close() {
    if (!impl_) return;
    auto* im = impl_;
    impl_ = nullptr;

    auto& rt = SharedVendorRuntime::instance();
    if (im->constructed) {
        rt.api.disableMsgType(im->obj(), ~0);
        if (rt.api.previewEnabled(im->obj())) {
            rt.api.stopPreviewLocked(im->obj());
        }
        CallbackRegistry::instance().revokeAndDrain(im->token);
        // D1 invokes release() internally; do not call release() explicitly.
        rt.api.dtor(im->obj());
        im->constructed = false;

        int leadBad = -1;
        int tailBad = -1;
        for (size_t i = 0; i < kGuardBytes; ++i) {
            if (im->slab[i] != kLeadCanary && leadBad < 0) leadBad = static_cast<int>(i);
            if (im->slab[kGuardBytes + kHwImplSize + i] != kTailCanary && tailBad < 0) {
                tailBad = static_cast<int>(i);
            }
        }
        const int heaps = rt.activeHeaps.load(std::memory_order_acquire);
        if (leadBad >= 0 || tailBad >= 0 || heaps != 0) {
            LOGE("cam%d close anomaly: leadBad=%d tailBad=%d activeHeaps=%d",
                 im->cameraId, leadBad, tailBad, heaps);
            rt.quarantined.store(true, std::memory_order_release);
        }
    }
    delete im;
}

}  // namespace chagall
