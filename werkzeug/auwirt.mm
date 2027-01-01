// auwirt Glutkern.component speichern|laden zustand.plist aus.f32: laedt das AU ohne Installation und ohne JUCE im Host, sichert/holt den Zustand, rendert 2 s
#import <AudioToolbox/AudioToolbox.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <math.h>
#include <vector>
static OSStatus feed(void*, AudioUnitRenderActionFlags*, const AudioTimeStamp* t, UInt32, UInt32 n, AudioBufferList* b) { for (UInt32 c = 0; c < b->mNumberBuffers; ++c) for (UInt32 i = 0; i < n; ++i) { const long k = long(t->mSampleTime) + i; ((float*) b->mBuffers[c].mData)[i] = 0.2f * float(sin(2 * M_PI * 110 * k / 48000.0) * exp(-double(k % 24000) / 9000)); } return 0; }
#define DO(x) if (OSStatus e = (x)) { printf("FEHLER %d: %s\n", int(e), #x); return 1; }
int main(int c, char** a)
{
    @autoreleasepool {
    if (c < 5) return 2; NSString* p = [NSString stringWithFormat:@"%s/Contents/MacOS/Glutkern", a[1]]; void* h = dlopen(p.UTF8String, RTLD_NOW | RTLD_LOCAL); if (! h) { printf("%s\n", dlerror()); return 1; } auto f = (AudioComponentFactoryFunction) dlsym(h, "GlutkernAUFactory"); if (! f) { printf("keine Factory\n"); return 1; }
    AudioComponentDescription d { 'aumf', 'Gltx', 'Glut', 0, 0 }; AudioComponent k = AudioComponentRegister(&d, CFSTR("Glut: Probe"), 1, f); AudioUnit u; DO(AudioComponentInstanceNew(k, &u));
    AudioStreamBasicDescription s { 48000, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved, 4, 1, 4, 2, 32, 0 }; for (auto sc : { kAudioUnitScope_Input, kAudioUnitScope_Output }) DO(AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, sc, 0, &s, sizeof s));
    UInt32 m = 512; DO(AudioUnitSetProperty(u, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &m, 4)); AURenderCallbackStruct cb { feed, nullptr }; DO(AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb)); DO(AudioUnitInitialize(u));
    UInt32 z = 0; Boolean w; AudioUnitGetPropertyInfo(u, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, &z, &w); printf("Parameter %u\n", z / 4);
    NSURL* file = [NSURL fileURLWithPath:@(a[3])]; if (! strcmp(a[2], "laden")) { NSDictionary* st = [NSDictionary dictionaryWithContentsOfURL:file]; CFPropertyListRef r = (__bridge CFPropertyListRef) st; DO(AudioUnitSetProperty(u, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &r, sizeof r)); printf("Zustand geladen\n"); }
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 6, false);
    std::vector<float> l(512), r(512), out; std::vector<char> lb(sizeof(AudioBufferList) + sizeof(AudioBuffer)); auto* bl = (AudioBufferList*) lb.data(); AudioTimeStamp t {}; t.mFlags = kAudioTimeStampSampleTimeValid;
    for (int i = 0; i < 400; ++i) { bl->mNumberBuffers = 2; bl->mBuffers[0] = { 1, 2048, l.data() }; bl->mBuffers[1] = { 1, 2048, r.data() }; AudioUnitRenderActionFlags fl = 0; DO(AudioUnitRender(u, &fl, &t, 0, 512, bl)); t.mSampleTime += 512; if (i >= 200) for (int n = 0; n < 512; ++n) { out.push_back(l[n]); out.push_back(r[n]); } }
    double e = 0; for (float x : out) e += x * x; printf("Pegel %.2f dB, endlich %s\n", 10 * log10(e / double(out.size()) + 1e-20), isfinite(e) ? "ja" : "NEIN"); [[NSData dataWithBytes:out.data() length:out.size() * 4] writeToFile:@(a[4]) atomically:YES];
    if (! strcmp(a[2], "speichern")) { CFPropertyListRef q = nullptr; UInt32 n = sizeof q; DO(AudioUnitGetProperty(u, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &q, &n)); [(__bridge NSDictionary*) q writeToURL:file atomically:YES]; printf("Zustand gesichert\n"); }
    AudioUnitUninitialize(u); AudioComponentInstanceDispose(u); printf("fertig\n"); }
}
