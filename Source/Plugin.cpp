#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <BinaryData.h>
#include "Capture.h"
#include <atomic>
#include <cstring>
#include <optional>
#include <cstddef>

namespace {
using namespace juce;
using Resource = WebBrowserComponent::Resource;
constexpr size_t maxWavBytes = 20 * 1024 * 1024;

// PCM16 WAV for lossless transfer at native capture sample rate (relative to 16 bit).
std::vector<std::byte> captureWav(const CaptureBuffer& c) {
    const auto n = c.frames;
    std::vector<std::byte> v(44 + n * 4);
    auto str = [&](size_t p, const char* text) { std::memcpy(v.data() + p, text, 4); };
    auto u16 = [&](size_t p, unsigned x) { v[p] = std::byte(x & 255); v[p+1] = std::byte((x >> 8) & 255); };
    auto u32 = [&](size_t p, unsigned x) { u16(p, x); u16(p+2, x >> 16); };
    str(0,"RIFF"); u32(4, static_cast<unsigned>(36+n*4)); str(8,"WAVE");
    str(12,"fmt "); u32(16,16); u16(20,1); u16(22,2);
    auto sr = static_cast<unsigned>(c.sampleRate); u32(24,sr); u32(28,sr*4); u16(32,4); u16(34,16);
    str(36,"data"); u32(40, static_cast<unsigned>(n*4));
    auto pcm = [](float f) { if (!std::isfinite(f)) f=0; return static_cast<unsigned>(static_cast<int>(std::clamp(f,-1.0f,1.0f) * (f < 0 ? 32768.0f : 32767.0f))); };
    for (size_t i=0; i<n; ++i) { u16(44+4*i,pcm(c.left[i])); u16(46+4*i,pcm(c.right[i])); }
    return v;
}

class Processor final : public AudioProcessor {
public:
    Processor() : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true).withOutput("Output", AudioChannelSet::stereo(), true)) {}
    const String getName() const override { return "STUTTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int,const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        auto out=l.getMainOutputChannelSet();
        return (out==AudioChannelSet::mono() || out==AudioChannelSet::stereo()) && out==l.getMainInputChannelSet();
    }
    void prepareToPlay(double sr, int) override { const ScopedLock l(captureLock); capture.prepare(sr); }
    void releaseResources() override { const ScopedLock l(captureLock); capture.finish(); }
    void processBlock(AudioBuffer<float>& b, MidiBuffer&) override {
        ScopedNoDenormals noDenormals;
        HostTiming timing;
        if(auto* ph=getPlayHead()) if(auto pos=ph->getPosition()) {
            timing.playing=pos->getIsPlaying();
            if(auto t=pos->getTimeInSamples()) { timing.hasSamples=true; timing.samples=*t; }
            if(auto t=pos->getPpqPosition()) { timing.hasPpq=std::isfinite(*t); timing.ppq=*t; }
            if(auto tempo=pos->getBpm()) if(std::isfinite(*tempo) && *tempo>0) {
                timing.bpm=*tempo; hostBpm.store(*tempo, std::memory_order_relaxed);
            }
            if(auto meter=pos->getTimeSignature()) {
                timing.numerator=meter->numerator; timing.denominator=meter->denominator;
            }
        }
        // Never block the audio callback on the editor. Original mixer signal passes through unchanged.
        const ScopedTryLock l(captureLock);
        if(l.isLocked() && b.getNumChannels()>0) capture.push(b.getReadPointer(0),b.getReadPointer(jmin(1,b.getNumChannels()-1)),b.getNumSamples(),timing);
        for(int i=getTotalNumInputChannels(); i<getTotalNumOutputChannels(); ++i) b.clear(i,0,b.getNumSamples());
    }
    void toggleCapture() {
        const ScopedLock l(captureLock);
        if(capture.phase==CaptureBuffer::waiting || capture.phase==CaptureBuffer::recording) capture.finish();
        else { ++generation; capture.arm(); }
    }
    void stopCapture() { const ScopedLock l(captureLock); capture.finish(); }
    struct Snapshot { int phase; int generation; double seconds; HostTiming origin; bool timed, musical; double sampleRate; };
    Snapshot snapshot() { const ScopedLock l(captureLock); return {int(capture.phase),generation,double(capture.frames)/capture.sampleRate,capture.origin,capture.continuous,capture.musical,capture.sampleRate}; }
    std::optional<Resource> getCapture(int requestedGeneration) {
        const ScopedLock l(captureLock);
        if(requestedGeneration!=generation || capture.phase!=CaptureBuffer::ready || capture.frames==0) return std::nullopt;
        return Resource{captureWav(capture),"audio/wav"};
    }
    String getSettings() { const ScopedLock l(settingsLock); return settings; }
    void setSettings(String s) { if(s.length()<=100000) { const ScopedLock l(settingsLock); settings=std::move(s); } }
    void getStateInformation(MemoryBlock& dest) override { auto s=getSettings(); if(s.isEmpty()) dest.reset(); else dest.replaceAll(s.toRawUTF8(),size_t(s.getNumBytesAsUTF8())); }
    void setStateInformation(const void* data,int bytes) override { if(data && bytes>0 && bytes<=400000) setSettings(String::fromUTF8(static_cast<const char*>(data),bytes)); }
    std::atomic<double> hostBpm{0.0};
private:
    CriticalSection captureLock,settingsLock;
    CaptureBuffer capture;
    int generation=0;
    String settings;
};

class LocalBrowser final : public WebBrowserComponent {
public:
    explicit LocalBrowser(Options o):WebBrowserComponent(o){}
    bool pageAboutToLoad(const String& url) override {
        return url=="about:blank" || url.startsWith(getResourceProviderRoot());
    }
    void newWindowAttemptingToLoad(const String&) override {}
};

class DragPad final : public Component {
public:
    std::function<void()> startDrag;
    bool ready=false;
    DragPad(){setMouseCursor(MouseCursor::DraggingHandCursor);setName("Drag WAV to FL Studio Playlist");}
    void paint(Graphics& g) override {
        g.setColour(Colour(ready ? 0xff376c59 : 0xff33373e));g.fillRoundedRectangle(getLocalBounds().toFloat(),6);
        g.setColour(Colour(ready ? 0xffe6fff2 : 0xffb3b8c2));g.setFont(14.0f);
        g.drawFittedText(ready?"DRAG WAV  >  PLAYLIST":"DRAG WAV  /  kein Render bereit",getLocalBounds().reduced(8),Justification::centred,1);
    }
    void mouseDown(const MouseEvent&) override { started=false; }
    void mouseDrag(const MouseEvent& e) override { if(ready && !started && e.getDistanceFromDragStart()>5){started=true;if(startDrag)startDrag();} }
private: bool started=false;
};

class Editor final : public AudioProcessorEditor, private Timer {
public:
    explicit Editor(Processor& p):AudioProcessorEditor(p),processor(p) {
        auto options=WebBrowserComponent::Options{}
            .withBackend(WebBrowserComponent::Options::Backend::webview2)
            .withWinWebView2Options(WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("29YURO").getChildFile("STUTTER-WebView")))
            .withNativeIntegrationEnabled()
            .withKeepPageLoadedWhenBrowserIsHidden()
            .withResourceProvider([this](const String& url)->std::optional<Resource>{
                if(url=="/" || url=="/index.html") {
                    std::vector<std::byte> data(static_cast<size_t>(BinaryData::index_htmlSize));
                    std::memcpy(data.data(),BinaryData::index_html,data.size());return Resource{std::move(data),"text/html; charset=utf-8"};
                }
                if(url.startsWith("/capture/")) return processor.getCapture(url.fromFirstOccurrenceOf("/capture/",false,false).getIntValue());
                return std::nullopt;
            })
            .withEventListener("stutterReady",[this](var){
                frontendReady=true; emit("stutterSettings",processor.getSettings());sendStatus();
            })
            .withEventListener("stutterCapture",[this](var){processor.toggleCapture();sendStatus();})
            .withEventListener("stutterStop",[this](var){processor.stopCapture();sendStatus();})
            .withEventListener("stutterSettingsSave",[this](var v){processor.setSettings(v.toString());})
            .withEventListener("stutterInvalidate",[this](var){invalidate();})
            .withEventListener("stutterWavBegin",[this](var v){
                invalidate(); transferId=int(v.getProperty("id",0));
                expected=size_t(jlimit(0,int(maxWavBytes),int(v.getProperty("bytes",0))));
                staging.reset(); filename=File::createLegalFileName(v.getProperty("name","STUTTER.wav").toString());
            })
            .withEventListener("stutterWavChunk",[this](var v){
                if(int(v.getProperty("id",-1))!=transferId || expected==0) return;
                auto encoded=v.getProperty("data",var()).toString();
                if(encoded.length()>180000) {invalidate();return;}
                MemoryOutputStream decoded;
                if(!Base64::convertFromBase64(decoded,encoded) || staging.getSize()+decoded.getDataSize()>expected){invalidate();return;}
                staging.append(decoded.getData(),decoded.getDataSize());
            })
            .withEventListener("stutterWavEnd",[this](var v){
                if(int(v.getProperty("id",-1))!=transferId || expected==0 || staging.getSize()!=expected) return;
                if(expected<44 || std::memcmp(staging.getData(),"RIFF",4)!=0 || std::memcmp(static_cast<const char*>(staging.getData())+8,"WAVE",4)!=0){invalidate();return;}
                render=std::move(staging); expected=0; pad.ready=true;pad.repaint();save.setEnabled(true);emit("stutterWavReady",transferId);
            })
            .withEventListener("stutterExport",[this](var){exportWav(true);});
        addAndMakeVisible(info);info.setColour(Label::textColourId,Colours::white);info.setFont(Font(FontOptions(13.0f)));
        addAndMakeVisible(pad);addAndMakeVisible(save);save.setEnabled(false);
        pad.startDrag=[this]{auto f=exportWav(false);if(f.existsAsFile()){StringArray paths;paths.add(f.getFullPathName());if(!DragAndDropContainer::performExternalDragDropOfFiles(paths,false,&pad)) info.setText("Drag nicht möglich. WAV gespeichert: "+f.getFileName(),dontSendNotification);}};
        save.onClick=[this]{exportWav(true);};
        if(WebBrowserComponent::areOptionsSupported(options)) {browser=std::make_unique<LocalBrowser>(options);addAndMakeVisible(*browser);browser->goToURL(WebBrowserComponent::getResourceProviderRoot());}
        else info.setText("Microsoft Edge WebView2 Runtime installieren und FL Studio neu starten.",dontSendNotification);
        setResizable(true,true);setResizeLimits(720,460,1800,1400);setSize(1180,800);startTimerHz(8);
    }
    ~Editor() override {stopTimer();browser.reset();}
    void paint(Graphics& g) override {g.fillAll(Colour(0xff15171b));}
    void resized() override {auto r=getLocalBounds();auto strip=r.removeFromBottom(46).reduced(7);save.setBounds(strip.removeFromRight(110));strip.removeFromRight(8);pad.setBounds(strip.removeFromRight(255));info.setBounds(strip);if(browser)browser->setBounds(r);}
private:
    void emit(const Identifier& id,const var& value){if(browser)browser->emitEventIfBrowserIsVisible(id,value);}
    void timerCallback() override {if(frontendReady)sendStatus();}
    void sendStatus(){
        auto s=processor.snapshot(); auto obj=new DynamicObject();obj->setProperty("phase",s.phase);obj->setProperty("generation",s.generation);obj->setProperty("seconds",s.seconds);obj->setProperty("bpm",processor.hostBpm.load(std::memory_order_relaxed));
        obj->setProperty("timed",s.timed);obj->setProperty("musical",s.musical);
        if(s.timed) obj->setProperty("originSeconds",double(s.origin.samples)/s.sampleRate);
        if(s.musical) {
            obj->setProperty("originBeat",s.origin.ppq);obj->setProperty("captureBpm",s.origin.bpm);
            obj->setProperty("numerator",s.origin.numerator);obj->setProperty("denominator",s.origin.denominator);
        }
        emit("stutterStatus",var(obj));
        String message=s.phase==CaptureBuffer::waiting?"LISTENING – Vocal abspielen":s.phase==CaptureBuffer::recording?"REC – "+String(s.seconds,1)+" s":s.phase==CaptureBuffer::ready?"Vocal aufgenommen – "+String(s.seconds,1)+" s":"FL Mixer Input · Passthrough";
        if(info.getText()!=message) info.setText(message,dontSendNotification);
    }
    void invalidate(){expected=0;transferId=-1;staging.reset();render.reset();exportedFile=File();pad.ready=false;pad.repaint();save.setEnabled(false);}
    File exportWav(bool reveal){
        if(!pad.ready || render.getSize()<44){emit("stutterFileError","Bitte zuerst Render abwarten.");return {};}
        if(exportedFile.existsAsFile()){
            auto event=new DynamicObject();event->setProperty("name",exportedFile.getFileName());
            emit("stutterFileSaved",var(event));if(reveal)exportedFile.revealToUser();return exportedFile;
        }
        auto dir=File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("STUTTER Exports");
        if(!dir.createDirectory().wasOk()){emit("stutterFileError","Exportordner konnte nicht erstellt werden.");return {};}
        auto base=filename.upToLastOccurrenceOf(".",false,false);if(base.isEmpty())base="STUTTER";
        auto file=dir.getNonexistentChildFile(base,".wav",false);
        if(!file.replaceWithData(render.getData(),render.getSize())){emit("stutterFileError","WAV konnte nicht gespeichert werden.");return {};}
        exportedFile=file;
        auto event=new DynamicObject();event->setProperty("name",file.getFileName());
        emit("stutterFileSaved",var(event));
        if(reveal)file.revealToUser();return file;
    }
    Processor& processor;
    Label info; DragPad pad; TextButton save{"ADD TO FL"}; File exportedFile;
    MemoryBlock staging,render; size_t expected=0; int transferId=-1; String filename; bool frontendReady=false;
    std::unique_ptr<LocalBrowser> browser;
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
