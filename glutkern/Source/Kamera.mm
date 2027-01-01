#import <AVFoundation/AVFoundation.h>
#import <Accelerate/Accelerate.h>
#import <AppKit/AppKit.h>
#import <CoreAudio/CoreAudio.h>
#import <Vision/Vision.h>
#include <algorithm>
#include <mutex>
#include "Kamera.h"
#if ! __has_feature(objc_arc)
 #error "Kamera.mm braucht -fobjc-arc"
#endif

namespace kamera
{
// ---- Bild
static CVPixelBufferRef px(void* p) { return static_cast<CVPixelBufferRef>(p); }
static Bild halte(CVPixelBufferRef b) { return { std::shared_ptr<void>(CVPixelBufferRetain(b), [](void* p) { CVPixelBufferRelease(px(p)); }), (int) CVPixelBufferGetWidth(b), (int) CVPixelBufferGetHeight(b) }; }
Bild machBild(int w, int h, const std::function<void(uint8_t*, int)>& fill)
{
    CVPixelBufferRef b = nullptr; NSDictionary* o = @{ (id) kCVPixelBufferIOSurfacePropertiesKey: @{} }; if (CVPixelBufferCreate(nullptr, (size_t) w, (size_t) h, kCVPixelFormatType_32BGRA, (__bridge CFDictionaryRef) o, &b) != kCVReturnSuccess) return {};
    CVPixelBufferLockBaseAddress(b, 0); fill(static_cast<uint8_t*>(CVPixelBufferGetBaseAddress(b)), (int) CVPixelBufferGetBytesPerRow(b)); CVPixelBufferUnlockBaseAddress(b, 0); auto r = halte(b); CVPixelBufferRelease(b); return r;
}
static bool shrink(const Bild& i, uint8_t* d, int w, int h, int stride)
{
    auto p = px(i.get()); if (! p || CVPixelBufferGetPixelFormatType(p) != kCVPixelFormatType_32BGRA || CVPixelBufferLockBaseAddress(p, kCVPixelBufferLock_ReadOnly) != kCVReturnSuccess) return false;
    vImage_Buffer a { CVPixelBufferGetBaseAddress(p), (vImagePixelCount) i.h, (vImagePixelCount) i.w, CVPixelBufferGetBytesPerRow(p) }, b { d, (vImagePixelCount) h, (vImagePixelCount) w, (size_t) stride };
    const bool ok = vImageScale_ARGB8888(&a, &b, nullptr, kvImageNoFlags) == kvImageNoError; CVPixelBufferUnlockBaseAddress(p, kCVPixelBufferLock_ReadOnly); return ok;
}
static std::string text(NSError* e) { return e ? std::string(e.localizedDescription.UTF8String) : std::string(); }
static std::string str(NSString* s) { return s ? std::string(s.UTF8String) : std::string(); }
} // namespace kamera

// ---- Kamera
@interface GKKameraZiel : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
{
@public
    std::mutex schloss; kamera::Empfaenger* ziel; AVCaptureSession* sitzung; NSString* geraet;
}
- (void) weg: (NSNotification*) n;
- (void) fehler: (NSNotification*) n;
@end
@implementation GKKameraZiel
- (void) captureOutput: (AVCaptureOutput*) o didOutputSampleBuffer: (CMSampleBufferRef) s fromConnection: (AVCaptureConnection*) c
{
    (void) o; (void) c; auto b = CMSampleBufferGetImageBuffer(s); if (! b) return; auto t = CMSampleBufferGetPresentationTimeStamp(s); if (! CMTIME_IS_NUMERIC(t)) return;
    // Die Kamera stempelt mit der Uhr der Sitzung, der Ton mit der Host-Uhr
    if (const auto k = sitzung.synchronizationClock; k && ! CFEqual(k, CMClockGetHostTimeClock())) t = CMSyncConvertTime(t, k, CMClockGetHostTimeClock());
    const auto ns = CMTimeConvertScale(t, 1000000000, kCMTimeRoundingMethod_RoundHalfAwayFromZero).value; const std::lock_guard<std::mutex> l(schloss); if (ziel) ziel->bild(kamera::halte(b), ns);
}
- (void) melde: (const std::string&) s { const std::lock_guard<std::mutex> l(schloss); if (ziel) ziel->verloren(s); }
- (void) weg: (NSNotification*) n { if ([((AVCaptureDevice*) n.object).uniqueID isEqualToString: geraet]) [self melde: std::string()]; }
- (void) fehler: (NSNotification*) n { [self melde: kamera::text(n.userInfo[AVCaptureSessionErrorKey])]; }
@end

namespace kamera
{
namespace
{
// Hoechste Bildrate des gewaehlten Formats, fest: sonst halbiert die Kamera sie bei wenig Licht, und der Mund hinkt hinterher
void schnellste(AVCaptureDevice* d)
{
    AVFrameRateRange* best = nil; for (AVFrameRateRange* r in d.activeFormat.videoSupportedFrameRateRanges) if (! best || r.maxFrameRate > best.maxFrameRate) best = r; if (! best || ! [d lockForConfiguration: nil]) return;
    @try { d.activeVideoMinFrameDuration = best.minFrameDuration; d.activeVideoMaxFrameDuration = best.minFrameDuration; } @catch (NSException*) {} [d unlockForConfiguration];
}
struct MacGesicht : Gesicht
{
    // Bewusst jedes Mal die volle Suche, 7 bis 10 ms je Bild: nur mit dem Kasten aus dem vorigen Bild geht es schneller, aber dann folgen die Lippenpunkte dem Mund nicht
    bool sieh(const Bild& b, Mundform& f) override
    {
        @autoreleasepool
        {
            auto* h = [[VNImageRequestHandler alloc] initWithCVPixelBuffer: px(b.get()) options: @{}]; auto* l = [VNDetectFaceLandmarksRequest new]; VNFaceObservation* g = nil; if (! [h performRequests: @[ l ] error: nil]) return false; for (VNFaceObservation* o in l.results) if (! g || o.boundingBox.size.width > g.boundingBox.size.width) g = o;      // das groesste Gesicht gilt
            auto* p = g.landmarks; if (! p || p.confidence < 0.3f || p.innerLips.pointCount < 4 || p.outerLips.pointCount < 6 || p.leftPupil.pointCount < 1 || p.rightPupil.pointCount < 1) return false;
            const CGSize s = CGSizeMake(b.width(), b.height()); const CGPoint L = [p.leftPupil pointsInImageOfSize: s][0], R = [p.rightPupil pointsInImageOfSize: s][0]; const double dx = R.x - L.x, dy = R.y - L.y, d = std::hypot(dx, dy); if (d < 12) return false;
            const double ux = dx / d, uy = dy / d; const auto span = [&](VNFaceLandmarkRegion2D* r, bool quer) { const CGPoint* q = [r pointsInImageOfSize: s]; double lo = 1e9, hi = -1e9; for (NSUInteger i = 0; i < r.pointCount; ++i) { const double v = quer ? q[i].x * ux + q[i].y * uy : q[i].y * ux - q[i].x * uy; lo = std::min(lo, v); hi = std::max(hi, v); } return hi - lo; };      // entlang der Augenlinie, damit ein schiefer Kopf nichts aendert
            const double yaw = g.yaw ? g.yaw.doubleValue : 0, turn = std::max(0.6, std::cos(yaw)); f.hoch = float(span(p.innerLips, false) / (d / turn)); f.breit = float(span(p.outerLips, true) / d);
            const CGPoint* q = [p.outerLips pointsInImageOfSize: s]; f.lippen.clear(); for (NSUInteger i = 0; i < p.outerLips.pointCount; ++i) f.lippen.push_back({ float(q[i].x / s.width), float(1 - q[i].y / s.height) }); return true;
        }
    }
};
struct MacKamera : Kamera
{
    GKKameraZiel* z = [GKKameraZiel new]; dispatch_queue_t reihe = dispatch_queue_create("Glutkern Kamera", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INITIATED, 0)), bilder = dispatch_queue_create("Glutkern Kamerabilder", dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INITIATED, 0));
    MacKamera(AVCaptureDevice* d, Empfaenger& e, bool flott = false)
    {
        z->ziel = &e; z->geraet = d.uniqueID; auto* s = z->sitzung = [AVCaptureSession new]; auto* q = z; auto* c = NSNotificationCenter.defaultCenter; [c addObserver: q selector: @selector(weg:) name: AVCaptureDeviceWasDisconnectedNotification object: nil]; [c addObserver: q selector: @selector(fehler:) name: AVCaptureSessionRuntimeErrorNotification object: s];
        auto b = bilder; dispatch_async(reihe, ^{      // das Anlaufen dauert bis zu einer Sekunde
            NSError* err = nil; auto* in = [AVCaptureDeviceInput deviceInputWithDevice: d error: &err]; if (! in || ! [s canAddInput: in]) { [q melde: err ? text(err) : std::string("AVCaptureSession")]; return; }
            [s beginConfiguration]; [s addInput: in]; for (NSString* p in flott ? @[ AVCaptureSessionPreset1280x720, AVCaptureSessionPreset640x480, AVCaptureSessionPresetHigh ] : @[ AVCaptureSessionPreset1920x1080, AVCaptureSessionPreset1280x720, AVCaptureSessionPresetHigh ]) if ([s canSetSessionPreset: p]) { s.sessionPreset = p; break; }
            auto* out = [AVCaptureVideoDataOutput new]; out.videoSettings = @{ (id) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }; out.alwaysDiscardsLateVideoFrames = flott; [out setSampleBufferDelegate: q queue: b]; const bool ok = [s canAddOutput: out]; if (ok) [s addOutput: out]; [s commitConfiguration]; if (flott) schnellste(d);
            if (ok) [s startRunning]; else [q melde: std::string("AVCaptureVideoDataOutput")]; });
    }
    ~MacKamera() override
    {
        { const std::lock_guard<std::mutex> l(z->schloss); z->ziel = nullptr; } [NSNotificationCenter.defaultCenter removeObserver: z]; auto* s = z->sitzung; dispatch_async(reihe, ^{ [s stopRunning]; for (AVCaptureInput* i in s.inputs) [s removeInput: i]; });
    }
};

struct MacDatei : Datei
{
    AVAssetWriter* w = nil; AVAssetWriterInput *v = nil, *a = nil; AVAssetWriterInputPixelBufferAdaptor* ad = nil; CMAudioFormatDescriptionRef art = nullptr;
    ~MacDatei() override { if (w && w.status == AVAssetWriterStatusWriting) [w cancelWriting]; if (art) CFRelease(art); }
    bool open(const std::string& pfad, int breite, int hoehe, std::string& f)
    {
        NSError* e = nil; w = [[AVAssetWriter alloc] initWithURL: [NSURL fileURLWithPath: @(pfad.c_str())] fileType: AVFileTypeMPEG4 error: &e]; if (! w) { f = text(e); return false; }
        breite &= ~1; hoehe &= ~1; const double rate = std::clamp(double(breite) * hoehe * 30 * 0.19, 1.0e6, 24.0e6);      // 1080p: rund 12 MBit/s
        v = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeVideo outputSettings: @{ AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(breite), AVVideoHeightKey: @(hoehe), AVVideoScalingModeKey: AVVideoScalingModeResizeAspectFill,
            AVVideoColorPropertiesKey: @{ AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2, AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2, AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2 },
            AVVideoCompressionPropertiesKey: @{ AVVideoAverageBitRateKey: @(rate), AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel, AVVideoMaxKeyFrameIntervalDurationKey: @2, AVVideoExpectedSourceFrameRateKey: @30 } }];
        v.expectsMediaDataInRealTime = YES; v.mediaTimeScale = 90000; ad = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput: v sourcePixelBufferAttributes: nil];
        a = [AVAssetWriterInput assetWriterInputWithMediaType: AVMediaTypeAudio outputSettings: @{ AVFormatIDKey: @(kAudioFormatMPEG4AAC), AVSampleRateKey: @(Rate), AVNumberOfChannelsKey: @2, AVEncoderBitRateKey: @256000 }]; a.expectsMediaDataInRealTime = YES;
        AudioStreamBasicDescription d {}; d.mSampleRate = Rate; d.mFormatID = kAudioFormatLinearPCM; d.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked; d.mBitsPerChannel = 32; d.mChannelsPerFrame = 2; d.mFramesPerPacket = 1; d.mBytesPerFrame = d.mBytesPerPacket = 8; if (CMAudioFormatDescriptionCreate(nullptr, &d, 0, nullptr, 0, nullptr, nullptr, &art) != noErr) { f = "CMAudioFormatDescription"; return false; }
        if (! [w canAddInput: v] || ! [w canAddInput: a]) { f = "AVAssetWriterInput"; return false; } [w addInput: v]; [w addInput: a]; w.shouldOptimizeForNetworkUse = NO; w.movieFragmentInterval = CMTimeMake(5, 1);      // nach einem Absturz bleibt alles bis auf die letzten Sekunden abspielbar
        if (! [w startWriting]) { f = text(w.error); return false; } [w startSessionAtSourceTime: kCMTimeZero]; return true;
    }
    bool bereit(bool ton) override { return w.status == AVAssetWriterStatusWriting && (ton ? a : v).readyForMoreMediaData; }
    bool video(const Bild& b, int64_t ns) override { @autoreleasepool { return [ad appendPixelBuffer: px(b.get()) withPresentationTime: CMTimeMake(ns, 1000000000)]; } }
    bool ton(const float* lr, int n, int64_t at) override
    {
        @autoreleasepool { CMBlockBufferRef b = nullptr; const size_t len = (size_t) n * 8; if (CMBlockBufferCreateWithMemoryBlock(nullptr, nullptr, len, nullptr, nullptr, 0, len, kCMBlockBufferAssureMemoryNowFlag, &b) != noErr) return false; CMSampleBufferRef s = nullptr;
        bool ok = CMBlockBufferReplaceDataBytes(lr, b, 0, len) == noErr && CMAudioSampleBufferCreateReadyWithPacketDescriptions(nullptr, b, art, n, CMTimeMake(at, Rate), nullptr, &s) == noErr; if (ok) ok = [a appendSampleBuffer: s]; if (s) CFRelease(s); CFRelease(b); return ok; }
    }
    bool fertig(int64_t ende) override
    {
        if (w.status != AVAssetWriterStatusWriting) return false; [w endSessionAtSourceTime: CMTimeMake(ende, 1000000000)]; [v markAsFinished]; [a markAsFinished]; auto s = dispatch_semaphore_create(0); [w finishWritingWithCompletionHandler: ^{ dispatch_semaphore_signal(s); }];
        return dispatch_semaphore_wait(s, dispatch_time(DISPATCH_TIME_NOW, 30 * (int64_t) NSEC_PER_SEC)) == 0 && w.status == AVAssetWriterStatusCompleted;
    }
    bool kaputt() const override { return w.status == AVAssetWriterStatusFailed || w.status == AVAssetWriterStatusCancelled; }
    std::string fehler() const override { return text(w.error); }
};

template <typename T> T wert(AudioObjectID o, AudioObjectPropertySelector s, AudioObjectPropertyScope sc) { T x {}; UInt32 n = sizeof(T); const AudioObjectPropertyAddress a { s, sc, kAudioObjectPropertyElementMain }; return AudioObjectGetPropertyData(o, &a, 0, nullptr, &n, &x) == noErr ? x : T {}; }
std::vector<AudioObjectID> liste(AudioObjectID o, AudioObjectPropertySelector s, AudioObjectPropertyScope sc) { const AudioObjectPropertyAddress a { s, sc, kAudioObjectPropertyElementMain }; UInt32 n = 0; if (AudioObjectGetPropertyDataSize(o, &a, 0, nullptr, &n) != noErr) return {}; std::vector<AudioObjectID> v(n / sizeof(AudioObjectID)); if (n == 0 || AudioObjectGetPropertyData(o, &a, 0, nullptr, &n, v.data()) != noErr) return {}; v.resize(n / sizeof(AudioObjectID)); return v; }

struct Mac : System
{
    Freigabe freigabe() override { switch ([AVCaptureDevice authorizationStatusForMediaType: AVMediaTypeVideo]) { case AVAuthorizationStatusAuthorized: return Freigabe::Ja; case AVAuthorizationStatusDenied: return Freigabe::Nein; case AVAuthorizationStatusRestricted: return Freigabe::Gesperrt; default: return Freigabe::Offen; } }
    void fragen(std::function<void()> f) override { [AVCaptureDevice requestAccessForMediaType: AVMediaTypeVideo completionHandler: ^(BOOL) { f(); }]; }
    void einstellungen() override { [NSWorkspace.sharedWorkspace openURL: [NSURL URLWithString: @"x-apple.systempreferences:com.apple.preference.security?Privacy_Camera"]]; }
    std::vector<Geraet> geraete() override
    {
        NSMutableArray* arten = [NSMutableArray arrayWithObject: AVCaptureDeviceTypeBuiltInWideAngleCamera]; if (@available(macOS 14.0, *)) { [arten addObject: AVCaptureDeviceTypeExternal]; [arten addObject: AVCaptureDeviceTypeContinuityCamera]; } else [arten addObject: @"AVCaptureDeviceTypeExternalUnknown"];
        std::vector<Geraet> r; for (AVCaptureDevice* d in [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes: arten mediaType: AVMediaTypeVideo position: AVCaptureDevicePositionUnspecified].devices) r.push_back({ str(d.uniqueID), str(d.localizedName) }); return r;
    }
    std::unique_ptr<Gesicht> gesicht() override { return std::make_unique<MacGesicht>(); } std::unique_ptr<Kamera> oeffnen(const std::string& id, Empfaenger& e) override { return auf(id, e, false); } std::unique_ptr<Kamera> schnell(const std::string& id, Empfaenger& e) override { return auf(id, e, true); }
    std::unique_ptr<Kamera> auf(const std::string& id, Empfaenger& e, bool flott) { AVCaptureDevice* d = id.empty() ? nil : [AVCaptureDevice deviceWithUniqueID: @(id.c_str())]; if (! d) d = [AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeVideo]; if (! d) return nullptr; return std::make_unique<MacKamera>(d, e, flott); }
    std::unique_ptr<Datei> datei(const std::string& p, int w, int h, std::string& f) override { auto d = std::make_unique<MacDatei>(); if (! d->open(p, w, h, f)) return nullptr; return d; }
    bool verkleinern(const Bild& b, uint8_t* d, int w, int h, int st) override { return shrink(b, d, w, h, st); }
    double wandler(const std::string& name, bool in) override
    {
        const auto sc = in ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput; for (auto o : liste(kAudioObjectSystemObject, kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal))
        {
            const auto st = liste(o, kAudioDevicePropertyStreams, sc); if (st.empty()) continue; auto n = (CFStringRef) wert<const void*>(o, kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal); const bool same = n && str((__bridge NSString*) n) == name; if (n) CFRelease(n); if (! same) continue;
            const auto sr = wert<Float64>(o, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal); return sr > 0 ? (wert<UInt32>(o, kAudioDevicePropertyLatency, sc) + wert<UInt32>(st.front(), kAudioStreamPropertyLatency, sc)) / sr : 0;
        }
        return 0;
    }
};
struct Anmelden { Mac m; Anmelden() { system() = &m; } } anmelden;
}
} // namespace kamera
