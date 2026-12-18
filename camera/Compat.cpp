// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/time.h>

namespace android {

// Removed from Android libutils; libexynoscamera.so allocates 16 bytes
// (two 32-bit timevals) and reads the 64-bit durationUsecs() return in r0:r1.
class DurationTimer {
public:
    void start();
    void stop();
    long long durationUsecs() const;

private:
    struct timeval mStartWhen;
    struct timeval mStopWhen;
};

static_assert(sizeof(DurationTimer) == 16);

void DurationTimer::start() {
    gettimeofday(&mStartWhen, nullptr);
}

void DurationTimer::stop() {
    gettimeofday(&mStopWhen, nullptr);
}

long long DurationTimer::durationUsecs() const {
    const long long start =
        static_cast<long long>(mStartWhen.tv_sec) * 1000000LL +
        static_cast<long long>(mStartWhen.tv_usec);
    const long long stop =
        static_cast<long long>(mStopWhen.tv_sec) * 1000000LL +
        static_cast<long long>(mStopWhen.tv_usec);
    return stop - start;
}

}  // namespace android

// Legacy Samsung DVFS hints invoked in still-capture threads; return ignored.
extern "C" int acquire_dvfs_lock(int /*type*/, int /*duration_ms*/) {
    return 0;
}

extern "C" int release_dvfs_lock(int /*type*/) {
    return 0;
}

// Minimal NDK sensor/looper surface needed by libvdis.so in the vendor
// linker namespace where /system/lib/libandroid.so is not visible.
extern "C" void* ALooper_forThread() {
    return nullptr;
}

extern "C" void* ALooper_prepare(int /*opts*/) {
    return nullptr;
}

extern "C" int ALooper_pollOnce(int /*timeoutMillis*/, int* /*outFd*/,
                                int* /*outEvents*/, void** /*outData*/) {
    return -1;
}

extern "C" void* ASensorManager_getInstance() {
    return nullptr;
}

extern "C" const void* ASensorManager_getDefaultSensor(void* /*manager*/, int /*type*/) {
    return nullptr;
}

extern "C" void* ASensorManager_createEventQueue(void* /*manager*/, void* /*looper*/,
                                                 int /*ident*/, void* /*callback*/,
                                                 void* /*data*/) {
    return nullptr;
}

extern "C" int ASensorManager_destroyEventQueue(void* /*manager*/, void* /*queue*/) {
    return -EINVAL;
}

extern "C" int ASensorEventQueue_enableSensor(void* /*queue*/, const void* /*sensor*/) {
    return -EINVAL;
}

extern "C" int ASensorEventQueue_setEventRate(void* /*queue*/, const void* /*sensor*/,
                                              int32_t /*usec*/) {
    return -EINVAL;
}

extern "C" ssize_t ASensorEventQueue_getEvents(void* /*queue*/, void* /*events*/,
                                               size_t /*count*/) {
    return -EINVAL;
}
