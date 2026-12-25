// Dumps all temperature sensors visible without sudo: IOHID sensors and SMC "T*" keys.
// Build: clang -O2 -o sensors-dump sensors-dump.c -framework IOKit -framework CoreFoundation -lIOReport
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>
#include <unistd.h>

// ---------- IOHID (private API) ----------
typedef struct __IOHIDEvent *IOHIDEventRef;
typedef struct __IOHIDServiceClient *IOHIDServiceClientRef;
typedef struct __IOHIDEventSystemClient *IOHIDEventSystemClientRef;
IOHIDEventSystemClientRef IOHIDEventSystemClientCreate(CFAllocatorRef);
int IOHIDEventSystemClientSetMatching(IOHIDEventSystemClientRef, CFDictionaryRef);
CFArrayRef IOHIDEventSystemClientCopyServices(IOHIDEventSystemClientRef);
IOHIDEventRef IOHIDServiceClientCopyEvent(IOHIDServiceClientRef, int64_t, int32_t, int64_t);
CFTypeRef IOHIDServiceClientCopyProperty(IOHIDServiceClientRef, CFStringRef);
double IOHIDEventGetFloatValue(IOHIDEventRef, int32_t);

static void dump_hid(void) {
    int page = 0xff00, usage = 5;
    CFNumberRef n0 = CFNumberCreate(NULL, kCFNumberSInt32Type, &page);
    CFNumberRef n1 = CFNumberCreate(NULL, kCFNumberSInt32Type, &usage);
    const void *keys[] = {CFSTR("PrimaryUsagePage"), CFSTR("PrimaryUsage")};
    const void *vals[] = {n0, n1};
    CFDictionaryRef match = CFDictionaryCreate(NULL, keys, vals, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDEventSystemClientRef sys = IOHIDEventSystemClientCreate(kCFAllocatorDefault);
    if (!sys) { printf("HID: no event system\n"); return; }
    IOHIDEventSystemClientSetMatching(sys, match);
    CFArrayRef services = IOHIDEventSystemClientCopyServices(sys);
    long count = services ? CFArrayGetCount(services) : 0;
    printf("=== IOHID temperature sensors: %ld ===\n", count);
    for (long i = 0; i < count; i++) {
        IOHIDServiceClientRef sc = (IOHIDServiceClientRef)CFArrayGetValueAtIndex(services, i);
        CFStringRef name = (CFStringRef)IOHIDServiceClientCopyProperty(sc, CFSTR("Product"));
        char buf[256] = "(no name)";
        if (name) { CFStringGetCString(name, buf, sizeof buf, kCFStringEncodingUTF8); CFRelease(name); }
        IOHIDEventRef ev = IOHIDServiceClientCopyEvent(sc, 15, 0, 0);
        double t = ev ? IOHIDEventGetFloatValue(ev, 15 << 16) : -1;
        if (ev) CFRelease(ev);
        printf("HID  %-32s %6.1f C\n", buf, t);
    }
    if (services) CFRelease(services);
    CFRelease(sys); CFRelease(match); CFRelease(n0); CFRelease(n1);
}

// ---------- SMC ----------
typedef struct { char major, minor, build, reserved; UInt16 release; } smc_vers_t;
typedef struct { UInt16 version, length; UInt32 cpuPLimit, gpuPLimit, memPLimit; } smc_plimit_t;
typedef struct { UInt32 dataSize, dataType; char dataAttributes; } smc_keyinfo_t;
typedef struct {
    UInt32 key; smc_vers_t vers; smc_plimit_t pLimitData; smc_keyinfo_t keyInfo;
    char result, status, data8; UInt32 data32; unsigned char bytes[32];
} smc_data_t;

static io_connect_t conn;

static UInt32 str2key(const char *s) { return (UInt32)s[0] << 24 | (UInt32)s[1] << 16 | (UInt32)s[2] << 8 | (UInt32)s[3]; }
static void key2str(UInt32 k, char *s) { s[0] = k >> 24; s[1] = k >> 16; s[2] = k >> 8; s[3] = k; s[4] = 0; }

static kern_return_t smc_call(smc_data_t *in, smc_data_t *out) {
    size_t osz = sizeof(*out);
    return IOConnectCallStructMethod(conn, 2, in, sizeof(*in), out, &osz);
}

static int smc_read(UInt32 key, smc_keyinfo_t *info, unsigned char *bytes) {
    smc_data_t in = {0}, out = {0};
    in.key = key; in.data8 = 9; // READ_KEYINFO
    if (smc_call(&in, &out) != KERN_SUCCESS || out.result) return 0;
    *info = out.keyInfo;
    memset(&in, 0, sizeof in); memset(&out, 0, sizeof out);
    in.key = key; in.keyInfo.dataSize = info->dataSize; in.data8 = 5; // READ_BYTES
    if (smc_call(&in, &out) != KERN_SUCCESS || out.result) return 0;
    memcpy(bytes, out.bytes, 32);
    return 1;
}

static int smc_open(void) {
    io_iterator_t it;
    if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching("AppleSMC"), &it) != KERN_SUCCESS) return 0;
    io_object_t dev;
    while ((dev = IOIteratorNext(it))) {
        if (IOServiceOpen(dev, mach_task_self(), 0, &conn) == KERN_SUCCESS) {
            smc_keyinfo_t ki; unsigned char b[32];
            if (smc_read(str2key("#KEY"), &ki, b)) { IOObjectRelease(dev); IOObjectRelease(it); return 1; }
            IOServiceClose(conn);
        }
        IOObjectRelease(dev);
    }
    IOObjectRelease(it);
    return 0;
}

static void dump_smc(void) {
    if (!smc_open()) { printf("SMC: cannot open\n"); return; }
    smc_keyinfo_t ki; unsigned char b[32];
    smc_read(str2key("#KEY"), &ki, b);
    UInt32 total = (UInt32)b[0] << 24 | (UInt32)b[1] << 16 | (UInt32)b[2] << 8 | b[3];
    printf("\n=== SMC keys total: %u, temperature (T*) keys below ===\n", total);
    for (UInt32 i = 0; i < total; i++) {
        smc_data_t in = {0}, out = {0};
        in.data8 = 8; in.data32 = i; // READ_INDEX
        if (smc_call(&in, &out) != KERN_SUCCESS) continue;
        char k[5], t[5]; key2str(out.key, k);
        if (k[0] != 'T') continue;
        if (!smc_read(out.key, &ki, b)) continue;
        key2str(ki.dataType, t);
        double v = -1;
        if (!strcmp(t, "flt ") && ki.dataSize == 4) { float f; memcpy(&f, b, 4); v = f; }
        else if (!strcmp(t, "sp78")) v = (b[0] * 256 + b[1]) / 256.0;
        else if (!strcmp(t, "ui8 ")) v = b[0];
        printf("SMC  %s  %s  %7.2f\n", k, t, v);
    }
    IOServiceClose(conn);
}


// ---------- IOReport (private API) ----------
typedef struct IOReportSubscription *IOReportSubscriptionRef;
CFDictionaryRef IOReportCopyChannelsInGroup(CFStringRef, CFStringRef, uint64_t, uint64_t, uint64_t);
CFDictionaryRef IOReportCopyAllChannels(uint64_t, uint64_t);
IOReportSubscriptionRef IOReportCreateSubscription(void *, CFMutableDictionaryRef, CFMutableDictionaryRef *, uint64_t, CFTypeRef);
CFDictionaryRef IOReportCreateSamples(IOReportSubscriptionRef, CFMutableDictionaryRef, CFTypeRef);
CFDictionaryRef IOReportCreateSamplesDelta(CFDictionaryRef, CFDictionaryRef, CFTypeRef);
CFStringRef IOReportChannelGetGroup(CFDictionaryRef);
CFStringRef IOReportChannelGetSubGroup(CFDictionaryRef);
CFStringRef IOReportChannelGetChannelName(CFDictionaryRef);
CFStringRef IOReportChannelGetUnitLabel(CFDictionaryRef);
int64_t IOReportSimpleGetIntegerValue(CFDictionaryRef, int32_t);
int32_t IOReportChannelGetFormat(CFDictionaryRef);

static void cfs(CFStringRef s, char *buf, size_t n) {
    buf[0] = 0;
    if (s) CFStringGetCString(s, buf, n, kCFStringEncodingUTF8);
}

static void dump_ioreport_groups(void) {
    CFDictionaryRef all = IOReportCopyAllChannels(0, 0);
    if (!all) { printf("IOReport: no channels\n"); return; }
    CFArrayRef arr = CFDictionaryGetValue(all, CFSTR("IOReportChannels"));
    long n = arr ? CFArrayGetCount(arr) : 0;
    printf("\n=== IOReport groups/subgroups (channel count) ===\n");
    char last[512] = ""; int cnt = 0;
    for (long i = 0; i <= n; i++) {
        char cur[512] = "";
        if (i < n) {
            CFDictionaryRef it = CFArrayGetValueAtIndex(arr, i);
            char g[200], sg[200];
            cfs(IOReportChannelGetGroup(it), g, sizeof g);
            cfs(IOReportChannelGetSubGroup(it), sg, sizeof sg);
            snprintf(cur, sizeof cur, "%s / %s", g, sg);
        }
        if (strcmp(cur, last) != 0) {
            if (cnt) printf("GRP  %-60s %d\n", last, cnt);
            strcpy(last, cur); cnt = 0;
        }
        cnt++;
    }
    CFRelease(all);
}

static void dump_energy(void) {
    CFDictionaryRef ch = IOReportCopyChannelsInGroup(CFSTR("Energy Model"), NULL, 0, 0, 0);
    if (!ch) { printf("IOReport: no Energy Model\n"); return; }
    CFMutableDictionaryRef mch = CFDictionaryCreateMutableCopy(NULL, CFDictionaryGetCount(ch), ch);
    CFMutableDictionaryRef subd = NULL;
    IOReportSubscriptionRef sub = IOReportCreateSubscription(NULL, mch, &subd, 0, NULL);
    if (!sub) { printf("IOReport: subscription failed\n"); return; }
    CFDictionaryRef s1 = IOReportCreateSamples(sub, mch, NULL);
    sleep(1);
    CFDictionaryRef s2 = IOReportCreateSamples(sub, mch, NULL);
    CFDictionaryRef d = IOReportCreateSamplesDelta(s1, s2, NULL);
    CFArrayRef arr = CFDictionaryGetValue(d, CFSTR("IOReportChannels"));
    long n = arr ? CFArrayGetCount(arr) : 0;
    printf("\n=== Energy Model channels over 1 s: %ld ===\n", n);
    for (long i = 0; i < n; i++) {
        CFDictionaryRef it = CFArrayGetValueAtIndex(arr, i);
        char sg[200], name[200], unit[64];
        cfs(IOReportChannelGetSubGroup(it), sg, sizeof sg);
        cfs(IOReportChannelGetChannelName(it), name, sizeof name);
        cfs(IOReportChannelGetUnitLabel(it), unit, sizeof unit);
        int fmt = IOReportChannelGetFormat(it);
        int64_t v = fmt == 1 ? IOReportSimpleGetIntegerValue(it, 0) : 0;
        double w = (double)v;
        if (strstr(unit, "nJ")) w /= 1e9;
        else if (strstr(unit, "uJ") || strstr(unit, "\xc2\xb5J")) w /= 1e6;
        else if (strstr(unit, "mJ")) w /= 1e3;
        printf("EM   %-28s %-20s fmt=%d unit=%-4s raw=%-14lld %8.3f W\n", name, sg, fmt, unit, (long long)v, w);
    }
}

int main(void) {
    char chip[128] = ""; size_t sz = sizeof chip;
    sysctlbyname("machdep.cpu.brand_string", chip, &sz, NULL, 0);
    printf("Chip: %s\n\n", chip);
    dump_hid();
    dump_smc();
    dump_energy();
    dump_ioreport_groups();
    return 0;
}
