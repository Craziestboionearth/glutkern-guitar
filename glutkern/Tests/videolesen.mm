#import <AVFoundation/AVFoundation.h>
#include <algorithm>
#include "videolesen.h"
Gelesen videoLesen(const std::string& pfad)
{
    @autoreleasepool {
    Gelesen g; auto* a = [AVURLAsset URLAssetWithURL: [NSURL fileURLWithPath: @(pfad.c_str())] options: @{ AVURLAssetPreferPreciseDurationAndTimingKey: @YES }]; auto s = dispatch_semaphore_create(0); [a loadValuesAsynchronouslyForKeys: @[ @"tracks", @"duration" ] completionHandler: ^{ dispatch_semaphore_signal(s); }]; dispatch_semaphore_wait(s, dispatch_time(DISPATCH_TIME_NOW, 20 * (int64_t) NSEC_PER_SEC));
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    auto* v = [a tracksWithMediaType: AVMediaTypeVideo].firstObject; auto* t = [a tracksWithMediaType: AVMediaTypeAudio].firstObject; if (! v || ! t) { g.fehler = "Spur fehlt"; return g; } g.w = (int) v.naturalSize.width; g.h = (int) v.naturalSize.height; g.dauer = CMTimeGetSeconds(a.duration); g.rate = v.estimatedDataRate;
    for (AVAssetTrack* q in @[ v, t ]) for (id d in q.formatDescriptions) { const auto c = CMFormatDescriptionGetMediaSubType((__bridge CMFormatDescriptionRef) d); for (int i = 3; i >= 0; --i) g.codec += char((c >> (8 * i)) & 255); g.codec += ' '; }
#pragma clang diagnostic pop
    NSError* e = nil; auto* r = [AVAssetReader assetReaderWithAsset: a error: &e]; auto* vo = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack: v outputSettings: @{ (id) kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
    auto* to = [AVAssetReaderAudioMixOutput assetReaderAudioMixOutputWithAudioTracks: @[ t ] audioSettings: @{ AVFormatIDKey: @(kAudioFormatLinearPCM), AVSampleRateKey: @48000, AVNumberOfChannelsKey: @2, AVLinearPCMBitDepthKey: @32, AVLinearPCMIsFloatKey: @YES, AVLinearPCMIsNonInterleaved: @NO, AVLinearPCMIsBigEndianKey: @NO }]; [r addOutput: vo]; [r addOutput: to]; if (! [r startReading]) { g.fehler = r.error.localizedDescription.UTF8String ?: ""; return g; }
    bool first = true, va = true, ta = true; while (va || ta) { @autoreleasepool {
        if (va) { if (auto b = [vo copyNextSampleBuffer]) { if (auto p = CMSampleBufferGetImageBuffer(b)) { CVPixelBufferLockBaseAddress(p, kCVPixelBufferLock_ReadOnly); const auto* d = (const uint8_t*) CVPixelBufferGetBaseAddress(p); const size_t st = CVPixelBufferGetBytesPerRow(p), w = CVPixelBufferGetWidth(p), h = CVPixelBufferGetHeight(p); double x = 0; int n = 0; for (size_t y = 4; y < h; y += 16) for (size_t i = 4; i < w; i += 16, ++n) x += d[y * st + i * 4 + 1]; CVPixelBufferUnlockBaseAddress(p, kCVPixelBufferLock_ReadOnly); g.bilder.push_back({ CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(b)), float(x / std::max(1, n) / 255) }); } CFRelease(b); } else va = false; }
        if (ta) { if (auto b = [to copyNextSampleBuffer]) { if (first) { g.tonAb = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(b)); first = false; } auto q = CMSampleBufferGetDataBuffer(b); const size_t n = CMBlockBufferGetDataLength(q) / 4; std::vector<float> f(n); CMBlockBufferCopyDataBytes(q, 0, n * 4, f.data()); for (size_t i = 0; i < n; i += 2) g.ton.push_back(f[i]); CFRelease(b); } else ta = false; } } }
    g.ok = r.status == AVAssetReaderStatusCompleted; if (! g.ok) g.fehler = r.error.localizedDescription.UTF8String ?: "?"; return g; }
}
