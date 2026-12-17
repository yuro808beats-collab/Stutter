#include "../Source/Capture.h"
#include <cassert>
int main(){CaptureBuffer c;c.prepare(100);c.arm();float quiet[10]={},signal[10]={.1f};c.push(quiet,quiet,10);assert(c.phase==CaptureBuffer::waiting&&c.frames==0);c.push(signal,signal,10);assert(c.phase==CaptureBuffer::recording&&c.frames==10);for(int i=0;i<20;i++)c.push(quiet,quiet,10);assert(c.frames==210&&c.phase==CaptureBuffer::recording);c.finish();assert(c.phase==CaptureBuffer::ready&&c.left[0]==.1f);c.arm();c.finish();assert(c.phase==CaptureBuffer::empty);c.arm();for(int i=0;i<605;i++)c.push(signal,signal,10);assert(c.phase==CaptureBuffer::ready&&c.frames==6000);
    // Capture starts at the first stored block, not the current playhead at STOP.
    c.arm();
    HostTiming t; t.playing=true;t.hasSamples=true;t.hasPpq=true;t.samples=1000;t.ppq=20;t.bpm=120;t.numerator=4;t.denominator=4;
    c.push(quiet,quiet,10,t);assert(c.phase==CaptureBuffer::waiting);
    t.samples+=10;t.ppq+=.2;c.push(signal,signal,10,t);
    assert(c.origin.samples==1010&&std::abs(c.origin.ppq-20.2)<1e-8&&c.musical);
    t.samples+=10;t.ppq+=.2;c.push(quiet,quiet,10,t);
    assert(c.frames==20&&c.musical);
    t.samples=0;t.ppq=0;c.push(signal,signal,10,t);
    assert(c.phase==CaptureBuffer::ready&&c.frames==20&&c.origin.samples==1010);
    // Stop preserves the original timeline. A changed tempo invalidates beat mapping.
    c.arm();t.samples=2000;t.ppq=4;t.bpm=120;c.push(signal,signal,10,t);
    t.samples+=10;t.ppq+=.2;t.bpm=130;c.push(signal,signal,10,t);
    assert(c.continuous&&!c.musical&&c.frames==20);
    t.playing=false;c.push(signal,signal,10,t);assert(c.phase==CaptureBuffer::ready&&c.frames==20);
    c.arm();c.push(signal,signal,10);assert(!c.continuous&&!c.musical);
    c.finish();assert(c.phase==CaptureBuffer::ready);
}
