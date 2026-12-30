#include "Rack.h"
#include "BinaryData.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "Mixing.h"
#include "LiveLayout.h"
#include "ControlValues.h"
#include <map>
#include <cmath>
#include <cstring>
namespace tr {
Engine::Engine(){
    for(auto& map:mappings)map=-1;
    auto previous=XmlDocument::parse(appFolder().getChildFile("devices.xml"));
    deviceError=devices.initialise(0,2,previous.get(),true);
    loadClickPreferences();
    devices.addAudioCallback(this);
    devices.addMidiInputDeviceCallback({},this);
    if(!previous)for(auto& d:MidiInput::getAvailableDevices())devices.setMidiInputDeviceEnabled(d.identifier,true);
}
Engine::~Engine(){
    if(auto state=devices.createStateXml())state->writeTo(appFolder().getChildFile("devices.xml"));
    devices.removeMidiInputDeviceCallback({},this);devices.removeAudioCallback(this);
    devices.closeAudioDevice();
    saveClickPreferences();
    for(int i=0;i<=slots;++i)for(auto& p:chainFor(i))if(p)p->requestQuit();
}
void Engine::audioDeviceAboutToStart(AudioIODevice* d){
    rate=(int)std::lround(d->getCurrentSampleRate());block=d->getCurrentBufferSizeSamples();
    {const ScopedLock guard(midiMutex);midiIngress.clear();}
    OutputLayout layout;
    layout.deviceType=d->getTypeName();layout.deviceName=d->getName();
    layout.names=d->getOutputChannelNames();
    const auto active=d->getActiveOutputChannels();
    for(int c=active.findNextSetBit(0);c>=0;c=active.findNextSetBit(c+1))layout.active.push_back(c);
    {const ScopedLock guard(mutex);
        layout.assignMaster(outputLayout.masterSelection);
        outputLayout=std::move(layout);
    }
    resetClock=true;
    running=true;
}
void Engine::audioDeviceStopped(){
    running=false;
    const ScopedLock guard(mutex);
    // Keep the saved selection through device restarts/disconnections.
    auto selection=std::move(outputLayout.masterSelection);
    outputLayout={};outputLayout.assignMaster(selection);masterPeak=0;
}
OutputLayout Engine::getOutputLayout(){
    const ScopedLock guard(mutex);return outputLayout;
}
bool Engine::setOutputRoute(int i,const OutputRoute& route){
    if(i<0||i>=slots||!validOutputRoute(route.first))return false;
    const ScopedLock guard(mutex);
    if(route.first!=masterOutputRoute&&outputLayout.indexFor(route)<0)return false;
    rack[(size_t)i].output=route;return true;
}
bool Engine::setMasterOutputRoute(const OutputRoute& route){
    if(!validOutputRoute(route.first))return false;
    const ScopedLock guard(mutex);
    const int first=outputLayout.resolveMaster(route);
    if(route.first!=masterOutputRoute&&first<0)return false;
    // Never seize a currently assigned direct hardware pair during a live
    // edit. Recheck under the audio lock in case the open menu is stale.
    for(const auto& lane:rack)if(outputLayout.directUsesPair(lane.output,first))return false;
    outputLayout.assignMaster(route);masterPeak=0;
    return true;
}
void Engine::restoreMasterOutputRoute(const OutputRoute& route){
    // Recall already validated the XML. Keep an offline or conflicting
    // selection intact; indexFor prevents a direct lane from sharing it.
    const ScopedLock guard(mutex);
    outputLayout.assignMaster(route);masterPeak=0;
}
Engine::ClickSettings Engine::getClickSettings(){
    const ScopedLock lock(mutex);return clickSettings;
}
void Engine::setClickMeter(ClickMeter meter){
    if(meter.numerator<1||meter.numerator>32||!validDivision(meter.denominator)||!validDivision(meter.division))return;
    const ScopedLock lock(mutex);clickSettings.meter=meter;metronome.meter=meter;clickReset=true;
}
void Engine::setClickOutput(const OutputRoute& output){
    if(!validOutputRoute(output.first))return;
    const ScopedLock lock(mutex);clickSettings.output=output;
}
bool Engine::setClickSound(int index,const File& file){
    if(index<0||index>=clickSounds)return false;
    ClickSample next;
    if(file!=File()){
        if(!file.existsAsFile()||!file.hasFileExtension("wav"))return false;
        WavAudioFormat format;
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(new FileInputStream(file),true));
        if(!reader||reader->sampleRate<8000||reader->sampleRate>192000
            ||reader->numChannels<1||reader->numChannels>2||reader->lengthInSamples<1
            ||reader->lengthInSamples>reader->sampleRate*5.)return false;
        const int frames=(int)reader->lengthInSamples;
        AudioBuffer<float> buffer(2,frames);
        if(!reader->read(&buffer,0,frames,0,true,true))return false;
        next.rate=reader->sampleRate;
        for(int c=0;c<2;++c){
            auto* data=buffer.getReadPointer(reader->numChannels==1?0:c);
            auto& target=c==0?next.left:next.right;
            target.assign(data,data+frames);
            for(auto& x:target)x=cleanSample(x);
        }
    }
    {const ScopedLock lock(mutex);
        std::swap(next,metronome.sounds[(size_t)index]);
        clickSettings.paths[(size_t)index]=file==File()?String():file.getFullPathName();
        clickSettings.loaded[(size_t)index]=file!=File();
        metronome.clearVoices();
    }
    return true;
}
void Engine::loadClickPreferences(){
    auto xml=XmlDocument::parse(appFolder().getChildFile("metronome.xml"));
    if(!xml||!xml->hasTagName("Metronome"))return;
    setClickMeter({xml->getIntAttribute("numerator",4),xml->getIntAttribute("denominator",4),xml->getIntAttribute("division",4)});
    clickGain=jlimit(0.f,1.f,cleanSample((float)xml->getDoubleAttribute("volume",.35)));
    clickPan=jlimit(-1.f,1.f,cleanSample((float)xml->getDoubleAttribute("pan",0)));
    setClickOutput({xml->getIntAttribute("outputPair",-1),xml->getStringAttribute("outputDeviceType"),xml->getStringAttribute("outputDeviceName")});
    for(int i=0;i<clickSounds;++i){
        auto path=xml->getStringAttribute("sound"+String(i));
        if(path.isNotEmpty()&&!setClickSound(i,File(path)))clickSettings.paths[(size_t)i]=path; // preserve missing path for UI
    }
}
void Engine::saveClickPreferences(){
    const auto config=getClickSettings();
    XmlElement xml("Metronome");
    xml.setAttribute("numerator",config.meter.numerator);xml.setAttribute("denominator",config.meter.denominator);
    xml.setAttribute("division",config.meter.division);xml.setAttribute("volume",(double)clickGain.load());xml.setAttribute("pan",(double)clickPan.load());
    xml.setAttribute("outputPair",config.output.first);xml.setAttribute("outputDeviceType",config.output.deviceType);
    xml.setAttribute("outputDeviceName",config.output.deviceName);
    for(int i=0;i<clickSounds;++i)xml.setAttribute("sound"+String(i),config.paths[(size_t)i]);
    TemporaryFile tmp(appFolder().getChildFile("metronome.xml"));
    if(xml.writeTo(tmp.getFile()))tmp.overwriteTargetFileWithTemporary();
}
void Engine::load(int i,int j,const File& file,Bits bits,const String& id){
    if(i<0||i>slots||j<0||j>effects||(i==slots&&j==0)||!canHostPlugin(hostBits(),bits))return;
    auto p=std::make_unique<Bridge>(file,bits,j==0,rate.load(),block.load(),id);
    std::unique_ptr<Bridge> old;
    {const ScopedLock lock(mutex);old=std::move(chainFor(i)[j]);chainFor(i)[j]=std::move(p);}
}
void Engine::remove(int i,int j){
    if(i<0||i>slots||j<0||j>effects||(i==slots&&j==0))return;
    std::unique_ptr<Bridge> old;
    {const ScopedLock lock(mutex);old=std::move(chainFor(i)[j]);}
}
void Engine::move(int i,int a,int b){
    if(i<0||i>slots||a<1||b<1||a>effects||b>effects)return;
    const ScopedLock lock(mutex);std::swap(chainFor(i)[a],chainFor(i)[b]);
}
bool Engine::queuePatch(int i,bool forward){
    const ScopedLock lock(mutex);
    auto& lane=rack[(size_t)i];auto* p=lane.chain[0].get();
    if(snapshotPaused.load()||!p)return false;
    return p->queueProgramStep(forward?1:-1);
}
MidiSourceToken Engine::tokenForLocked(const String& identifier){
    if(identifier.isEmpty())return anyMidiSource;
    auto found=midiSourceTokens.find(identifier);
    if(found!=midiSourceTokens.end())return found->second;
    const auto token=nextMidiSource++;
    midiSourceTokens.emplace(identifier,token);return token;
}
MidiRoute Engine::makeMidiRoute(const String& identifier,const String& name,int channel){
    const ScopedLock guard(midiMutex);
    return {identifier,name,jlimit(0,16,channel),tokenForLocked(identifier)};
}
void Engine::setMidiRoute(int i,const MidiRoute& route){
    if(i<0||i>=slots)return;
    const ScopedLock lock(mutex);
    auto& lane=rack[(size_t)i];
    if(lane.route.identifier!=route.identifier||lane.route.channel!=route.channel)lane.routePanic=true;
    lane.route=route;
}
void Engine::releaseMidiDevice(const String& identifier){
    {
        const ScopedLock guard(midiMutex);
        auto found=midiSourceTokens.find(identifier);
        if(found!=midiSourceTokens.end())midiIngress.discardSource(found->second);
    }
    const ScopedLock guard(mutex);
    for(auto& lane:rack)
        if(lane.route.identifier.isEmpty()||lane.route.identifier==identifier)lane.routePanic=true;
    masterMidiPanic=true;
}
void Engine::handleIncomingMidiMessage(MidiInput* source,const MidiMessage& message){
    const int bytes=message.getRawDataSize();
    if(bytes<1||bytes>3)return; // The existing worker protocol transports short messages only.
    const auto identifier=source?source->getIdentifier():String();
    const ScopedLock guard(midiMutex);
    TimedMidi event;
    event.receivedMs=Time::getMillisecondCounterHiRes();
    event.source=tokenForLocked(identifier);event.size=(uint8_t)bytes;
    std::memcpy(event.data,message.getRawData(),(size_t)bytes);
    midiIngress.push(event);
}
void Engine::toggleBypass(int i,int j){
    const ScopedLock lock(mutex);
    if(auto* p=chainFor(i)[j].get()){
        panic();p->bypass=!p->bypass.load();
    }
}
void Engine::maintenance(){
    const ScopedTryLock lock(mutex);
    if(!lock.isLocked())return;
    for(int i=0;i<=slots;++i)for(auto& p:chainFor(i))if(p)p->configure(rate,block);
}
bool Engine::handleCC(int ch,int cc,int value){
    const int key=midiKey(ch,cc);
    auto target=learnTarget.exchange(-1);
    if(target>=0&&target<learnTargets){
        for(auto& m:mappings)if(m.load()==key)m=-1;
        mappings[(size_t)target]=key;lastLearned=target;
    }
    bool consumed=false;
    for(int k=0;k<learnTargets;++k)if(mappings[(size_t)k].load()==key){
        consumed=true;
        if(k==0)master=ccGain(value,(float)maxVolumeGain);
        else if(k<=5)rack[(size_t)(k-1)].gain=ccGain(value,(float)maxVolumeGain);
        else if(k<=10)rack[(size_t)(k-6)].mute=value>=64;
        else if(k<=15)rack[(size_t)(k-11)].solo=value>=64;
        else bpm=40.f+ccGain(value,200.f);
    }
    return consumed;
}
void Engine::audioDeviceIOCallbackWithContext(const float* const*,int,float* const* out,int numOut,int n,const AudioIODeviceCallbackContext&){
    const double started=Time::getMillisecondCounterHiRes();
    const int sr=rate,bs=block;
    bool dropped=false;
    struct Measure {
        Engine& engine;double start,budget;bool& dropped;
        ~Measure(){
            auto elapsed=Time::getMillisecondCounterHiRes()-start;
            auto load=(float)(100*elapsed/budget);
            engine.cpu=engine.cpu.load()*.9f+load*.1f;
            if(dropped||elapsed>budget)++engine.dropouts;
        }
    } measure{*this,started,1000.0*jmax(1,n)/jmax(1,sr),dropped};
    if(n<1){dropped=true;return;}
    for(int c=0;c<numOut;++c)if(out[c])std::memset(out[c],0,n*sizeof(float));
    if(n>maxFrames){dropped=true;return;}
    std::size_t incomingCount=0;
    bool midiLost=false;
    {
        // Never block the audio callback on a MIDI callback or device registration.
        const ScopedTryLock midiGuard(midiMutex);
        if(midiGuard.isLocked())incomingCount=midiIngress.drain(incomingMidi,midiLost);
    }
    if(midiLost){panic();dropped=true;}
    if(snapshotPaused.load()){if(incomingCount)panic();return;}
    const ScopedTryLock lock(mutex);
    if(!lock.isLocked()){if(incomingCount)panic();dropped=true;return;}
    const auto deadline=started+.85*1000.0*n/jmax(1,sr);
    const bool external=externalClock.load();
    if(resetClock.exchange(false)){clock.reset();clickReset=true;}
    clock.setMode(external,bpm.load(),playing.load());
    auto transport=clock.position;
    if(clickReset){metronome.reset();clickReset=false;}
    std::memset(clickAudio[0],0,n*sizeof(float));std::memset(clickAudio[1],0,n*sizeof(float));
    // Render between MIDI clock events so external Start/Stop/SPP is applied
    // at its actual sample offset, not at the next GUI timer tick.
    auto advance=[&](int offset,int frames){
        if(frames<=0)return;
        const bool follows=clock.position.playing!=0;
        metronome.render(clickAudio[0]+offset,clickAudio[1]+offset,frames,sr,clock.position.bpm,
            clickEnabled.load()&&(!external||follows),follows,clock.position.ppq,
            [&](bool,int frame){
                const double interval=60000./clock.position.bpm*4./clickSettings.meter.division;
                clickFlashDuration=jlimit(8,75,(int)(interval*.42));
                clickFlash=Time::getMillisecondCounter()+(uint32_t)((offset+frame)*1000./sr);
            });
        clock.advance(frames,sr);
    };
    bool panicNow=panicRequested.exchange(false),anySolo=false;
    int masterCount=0;
    auto broadcast=[&](MidiPacket packet,bool global,MidiSourceToken source=anyMidiSource){
        if(masterCount<maxMidi)masterMessages[masterCount++]=packet;
        else {panic();dropped=true;}
        for(auto& s:rack){
            if(!global&&!midiRouteMatches(s.route.source,s.route.channel,source,packet.data[0]))continue;
            if(s.count<maxMidi)s.messages[s.count++]=packet;
            else {panic();dropped=true;}
        }
    };
    for(auto& s:rack){
        s.count=0;
        std::memset(s.audio[0],0,n*sizeof(float));std::memset(s.audio[1],0,n*sizeof(float));
        if(panicNow||s.routePanic)for(int k=0;k<16;++k)for(int cc:{64,120,123})
            s.messages[s.count++]={0,3,{(uint8_t)(0xb0+k),(uint8_t)cc,0}};
        s.routePanic=false;
    }
    if(panicNow||masterMidiPanic)for(int k=0;k<16;++k)for(int cc:{64,120,123})
        masterMessages[masterCount++]={0,3,{(uint8_t)(0xb0+k),(uint8_t)cc,0}};
    masterMidiPanic=false;
    if(!external){
        if((transport.playing!=0)!=previousInternalPlaying){
            broadcast({0,1,{(uint8_t)(transport.playing?0xfa:0xfc),0,0}},true);
        }
        if(transport.playing){
            auto step=transport.bpm/(60*sr);
            auto end=transport.ppq+n*step;
            auto tick=(int64_t)std::ceil(transport.ppq*24-1e-8);
            for(;tick/24.0<end-1e-10;++tick){
                int frame=jlimit(0,n-1,(int)std::lround((tick/24.0-transport.ppq)/step));
                broadcast({frame,1,{0xf8,0,0}},true);
            }
        }
        previousInternalPlaying=transport.playing!=0;
    }else previousInternalPlaying=false;
    int cursor=0;
    for(std::size_t index=0;index<incomingCount;++index){
        const auto& meta=incomingMidi[index];
        const uint8_t status=meta.data[0];
        const int frame=midiReceiptFrame(meta.receivedMs,started,n,sr);
        if(status>=0xf0){
            if(external && (status==0xf8||status==0xfa||status==0xfb||status==0xfc||status==0xf2)){
                advance(cursor,jmax(0,frame-cursor));cursor=frame;
                const int spp=(status==0xf2&&meta.size==3)?(meta.data[1]&127)+128*(meta.data[2]&127):0;
                clock.event(status,clock.timeline,spp,sr);
                if(status==0xfa||status==0xfc||status==0xf2)metronome.reset();
                MidiPacket m{};m.frame=frame;m.size=(uint8_t)meta.size;std::memcpy(m.data,meta.data,m.size);broadcast(m,false,meta.source);
            }
            continue;
        }
        if(status<0x80)continue;
        if((status&0xf0)==0xb0&&meta.size==3&&handleCC((status&15)+1,meta.data[1],meta.data[2]))continue;
        MidiPacket m{};m.frame=frame;m.size=(uint8_t)meta.size;std::memcpy(m.data,meta.data,m.size);broadcast(m,false,meta.source);
    }
    advance(cursor,n-cursor);clockLocked=clock.locked(sr);actualBpm=(float)clock.position.bpm;actualPlaying=clock.position.playing!=0;
    for(auto& s:rack)anySolo|=s.solo.load();
    // All workers in a stage receive an identical transport snapshot.
    for(int stage=0;stage<=effects;++stage){
        if(Time::getMillisecondCounterHiRes()>=deadline){
            for(auto& s:rack)for(int j=stage;j<=effects;++j)if(s.chain[j]&&s.chain[j]->usable()&&!s.chain[j]->bypass.load())dropped=true;
            break;
        }
        for(auto& s:rack){
            if(!s.chain[0])continue;
            if(auto* p=s.chain[stage].get())if(stage==0||s.chain[0]->usable())
                if(!p->begin(stage?s.audio[0]:nullptr,stage?s.audio[1]:nullptr,n,s.messages,s.count,sr,bs,transport)&&p->isLate()){++workerMisses;dropped=true;}
        }
        for(auto& s:rack)if(auto* p=s.chain[stage].get())if(p->pending)
            if(!p->finish(s.audio[0],s.audio[1],n,deadline)){++workerMisses;dropped=true;}
    }
    // Track inserts are complete. Each lane feeds exactly one destination.
    // Resolve physical output pairs into the backend callback layout.
    const int masterIndex=callbackPairIndex(outputLayout.active,outputLayout.masterFirst,numOut);
    std::memset(masterAudio[0],0,n*sizeof(float));std::memset(masterAudio[1],0,n*sizeof(float));
    for(auto& s:rack){
        const bool available=s.chain[0]&&s.chain[0]->usable()&&!s.chain[0]->bypass.load();
        const bool audible=laneAudible(s.mute.load(),s.solo.load(),anySolo,available);
        s.peak=mixRoutedLane(s.output.first,masterAudio[0],masterAudio[1],out,numOut,
            outputLayout.indexFor(s.output,numOut),s.audio[0],s.audio[1],n,s.gain.load(),audible,s.pan.load());
    }
    // The master receives only lanes assigned to Master.
    // Each failed or late insert leaves the preceding stage's audio intact (dry/fail-open).
    runMasterChain(masterAudio[0],masterAudio[1],n,effects,masterFxBypass.load(),
        [&](int j,float* left,float* right){
            auto* p=masterChain[j].get();
            if(!p||p->bypass.load())return;
            if(Time::getMillisecondCounterHiRes()>=deadline){
                if(p->usable())dropped=true;
                return;
            }
            if(p->begin(left,right,n,masterMessages,masterCount,sr,bs,transport)){
                if(!p->finish(left,right,n,deadline)){++workerMisses;dropped=true;}
            }else if(p->isLate()){++workerMisses;dropped=true;}
        });
    const auto peak=mixStereoOutput(out,numOut,masterIndex,masterAudio[0],masterAudio[1],n,master.load());
    // Click is a monitor source, mixed AFTER the master effects/fader. It
    // can share ANY enabled stereo pair, including the reserved master pair.
    const auto& clickOutput=clickSettings.output;
    const int clickIndex=clickOutput.first==masterOutputRoute?masterIndex:
        (outputLayout.sameDevice(clickOutput)?callbackPairIndex(outputLayout.active,clickOutput.first,numOut):-1);
    mixStereoOutput(out,numOut,clickIndex,clickAudio[0],clickAudio[1],n,clickGain.load(),true,clickPan.load());
    const bool muted=masterMuted.load();
    finishDeviceOutputs(out,numOut,n,muted);
    masterPeak=muted?0.f:peak;

}
// Inspired by the supplied Flexstyle artwork: night-black, violet, electric
// blue, cyan-teal and magenta. Keep red and amber for performance alerts.
namespace liveColour {
constexpr unsigned background=0xff101019, header=0xff1b1d30, lane=0xff202237;
// Use a brighter panel only behind the top-level controls. Dialogs retain
// their existing header colour.
constexpr unsigned headerPanel=0xff2b2e43;
constexpr unsigned instrument=0xff245da8, instrumentEmpty=0xff253f73;
constexpr unsigned step=0xff6242a5, picker=0xff34374e;
constexpr unsigned fx=0xff176c68, fxEmpty=0xff285b5b;
constexpr unsigned preset=0xff8d286a, presetEmpty=0xff50304e, presetActive=0xffb03280;
constexpr unsigned fader=0xff42dbe6, faderWell=0xff111421, faderThumb=0xfff3f5ff;
constexpr unsigned tempoFader=0xfff5c76f, tempoThumb=0xffffe8b3;
constexpr unsigned tempoPanel=0xff1d2333, tempoBorder=0xff8e7956;
constexpr unsigned presetPanel=0xff252034, presetBorder=0xff825779;
constexpr unsigned accent=0xff91dce6, warning=0xffffd690, meter=0xffb4e66e;
constexpr unsigned cpuMeter=0xffdd83ea, cpuWell=0xff3e4058, cpuOverload=0xffff637d;
}
class RackView::Skin:public LookAndFeel_V4 {
public:
    Skin(){
        setColour(TextButton::buttonColourId,Colour(0xff34374e));
        setColour(TextButton::buttonOnColourId,Colour(0xff444763));
        setColour(TextButton::textColourOffId,Colour(0xfff6f5ff));
        setColour(TextButton::textColourOnId,Colours::white);
        setColour(ComboBox::backgroundColourId,Colour(0xff24263a));
        setColour(ComboBox::outlineColourId,Colour(0xff555976));
        setColour(Slider::trackColourId,Colour(0xff38bfc3));
        setColour(Slider::thumbColourId,Colour(0xffd5f6f5));
        setColour(PopupMenu::backgroundColourId,Colour(liveColour::header));
        setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff454964));
    }
    // Neutral surface at rest, even after mouse/touch hover or keyboard
    // focus. Keep actual toggle colour (Mute, Solo, transport, active rack)
    // distinct from the transient physical press.
    void drawButtonBackground(Graphics& g,Button& b,const Colour& backgroundColour,
                              bool, bool down) override {
        const auto bounds=b.getLocalBounds().toFloat().reduced(0.75f);
        if(bounds.isEmpty())return;
        const bool pressed=down&&b.isMouseButtonDown();
        auto fill=pressed?backgroundColour.darker(0.28f):backgroundColour;
        if(!b.isEnabled())fill=fill.withMultipliedAlpha(0.48f);
        g.setColour(fill);g.fillRoundedRectangle(bounds,5.f);
        g.setColour(Colours::white.withAlpha(b.isEnabled()?0.15f:0.07f));
        g.drawRoundedRectangle(bounds,5.f,1.f);
        // Only menu keyboard navigation has a focus outline; it is not a
        // depressed-button effect, and disappears with the menu.
        if(b.getComponentID()=="optionsItem"&&b.hasKeyboardFocus(false)){
            g.setColour(Colour(liveColour::accent));g.drawRoundedRectangle(bounds.reduced(1.f),4.f,1.f);
        }
    }
    Font getTextButtonFont(TextButton& b,int height) override{
        if(b.getComponentID()=="panicAction")return Font(jlimit(20.f,26.f,height*.46f),Font::bold);
        if(b.getComponentID()=="rackPreset")return Font(jlimit(22.f,36.f,jmin(height*.72f,b.getWidth()*.64f)),Font::bold);
        if(b.getComponentID()=="pluginSlot")return Font(jlimit(13.f,20.f,height*.35f),Font::bold);
        if(b.getComponentID()=="patchAction"||b.getComponentID()=="fxAction")
            return Font(jlimit(13.f,21.f,jmin(height*.38f,b.getWidth()*.23f)),Font::bold);
        if(b.getComponentID()=="masterMute")return Font(jlimit(13.f,18.f,jmin(height*.32f,b.getWidth()*.13f)),Font::bold);
        if(b.getComponentID()=="laneAction")return Font(jlimit(15.f,22.f,jmin(height*.38f,b.getWidth()*.235f)),Font::bold);
        return Font(jlimit(12.0f,18.0f,height*0.32f));
    }
    void drawButtonText(Graphics& g,TextButton& b,bool,bool down) override{
        if(b.getComponentID()=="optionsItem"){
            auto bounds=b.getLocalBounds().reduced(10,3);
            auto mark=bounds.removeFromLeft(23);
            g.setColour(Colours::white.withMultipliedAlpha(b.isEnabled()?1.f:0.45f));
            if(b.getToggleState()){
                const float x=(float)mark.getCentreX(),y=(float)mark.getCentreY();
                Path tick;tick.startNewSubPath(x-6,y);tick.lineTo(x-2,y+4);tick.lineTo(x+7,y-5);
                g.strokePath(tick,PathStrokeType(2.4f));
            }
            g.setFont(Font(17.f,Font::bold));
            g.drawFittedText(b.getButtonText(),bounds,Justification::centredLeft,1);
            return;
        }
        if(b.getComponentID()=="transportPlay"||b.getComponentID()=="transportStop"){
            auto bounds=b.getLocalBounds().reduced(5,3);
            auto icon=bounds.removeFromLeft(jmin(32,bounds.getWidth()/2));
            const float size=(float)jmin(25,jmin(icon.getWidth()-4,icon.getHeight()-4));
            if(size>0){
                const float cx=(float)icon.getCentreX(),cy=(float)icon.getCentreY();
                g.setColour(Colours::white.withMultipliedAlpha(b.isEnabled()?1.f:0.5f));
                if(b.getComponentID()=="transportPlay"){
                    Path triangle;
                    triangle.startNewSubPath(cx-size*.45f,cy-size*.5f);
                    triangle.lineTo(cx+size*.55f,cy);
                    triangle.lineTo(cx-size*.45f,cy+size*.5f);
                    triangle.closeSubPath();g.fillPath(triangle);
                }else g.fillRect(cx-size*.43f,cy-size*.43f,size*.86f,size*.86f);
                g.setFont(Font(16.f,Font::bold));
                g.drawFittedText(b.getButtonText(),bounds,Justification::centred,1);
            }
            return;
        }
        if(b.getComponentID()=="midiRoute"||b.getComponentID()=="outputRoute"){
            auto bounds=b.getLocalBounds().reduced(4,3);
            auto arrow=bounds.removeFromRight(11);
            auto colour=b.findColour(TextButton::textColourOffId).withMultipliedAlpha(b.isEnabled()?1.f:0.55f);
            g.setColour(colour);
            const auto cx=(float)arrow.getCentreX(),cy=(float)arrow.getCentreY();
            Path chevron;chevron.startNewSubPath(cx-4,cy-2);chevron.lineTo(cx+4,cy-2);
            chevron.lineTo(cx,cy+3);chevron.closeSubPath();g.fillPath(chevron);
            StringArray lines;lines.addLines(b.getButtonText());
            if(lines.size()<=1){
                g.setFont(Font(17.f,Font::bold));g.drawFittedText(b.getButtonText(),bounds,Justification::centred,1,0.8f);
            }else{
                auto top=bounds.removeFromTop(bounds.getHeight()/2);
                g.setFont(Font(14.f,Font::bold));g.drawFittedText(lines[0],top,Justification::centred,1,0.8f);
                g.setFont(Font(13.f));g.drawFittedText(lines[1],bounds,Justification::centred,1,0.8f);
            }
            return;
        }
        if(b.getComponentID()=="rackPreset"){
            const auto bounds=b.getLocalBounds().reduced(4);
            const auto ink=b.findColour(b.getToggleState()?TextButton::textColourOnId:TextButton::textColourOffId)
                .withMultipliedAlpha(b.isEnabled()?1.0f:0.55f);
            g.setColour(ink);
            g.setFont(getTextButtonFont(b,b.getHeight()));
            auto numberBounds=bounds;
            if(b.getButtonText().containsChar('*'))numberBounds.removeFromTop(9);
            g.drawFittedText(b.getButtonText().replace("*","").trim(),numberBounds,Justification::centred,1);
            if(b.getButtonText().containsChar('*')){
                auto mark=bounds;
                g.setFont(Font(15.0f,Font::bold));
                g.drawFittedText("*",mark.removeFromRight(13).removeFromTop(16),Justification::centred,1);
            }
            if(b.getToggleState()){
                g.setColour(ink);
                g.drawRoundedRectangle(b.getLocalBounds().toFloat().reduced(2.5f),5.0f,2.0f);
            }
            return;
        }
        if((b.getComponentID()!="pluginSlot"&&b.getComponentID()!="fxAction")||!b.getButtonText().containsChar('\n')){
            LookAndFeel_V4::drawButtonText(g,b,false,down&&b.isMouseButtonDown());
            return;
        }
        StringArray lines;
        lines.addLines(b.getButtonText());
        // Reserve a fourth line for the patch name on loaded instrument
        // tiles, even when the plug-in reports no name. addLines may omit
        // terminal empty lines, so explicitly pad instead of shifting text.
        if(b.getComponentID()=="pluginSlot")
            while(lines.size()<4)lines.add(String());
        auto bounds=b.getLocalBounds().reduced(6,3);
        if(bounds.isEmpty()||lines.isEmpty())return;
        const int count=lines.size();
        // Allocate independent, single-line rectangles instead of JUCE's
        // automatic word-wrapping across the entire button. Long names elide.
        const int titleHeight=jmin(24,bounds.getHeight()/count+2);
        const int detailHeight=jmin(18,(bounds.getHeight()-titleHeight)/jmax(1,count-1));
        const int totalHeight=titleHeight+detailHeight*(count-1);
        bounds.removeFromTop(jmax(0,(bounds.getHeight()-totalHeight)/2));
        const auto ink=b.findColour(b.getToggleState()?TextButton::textColourOnId:TextButton::textColourOffId);
        for(int i=0;i<count;++i){
            const int lineHeight=i==0?titleHeight:detailHeight;
            if(lineHeight<=0)break;
            auto line=bounds.removeFromTop(lineHeight);
            g.setColour(ink.withMultipliedAlpha((b.isEnabled()?1.0f:0.55f)*(i==0?1.0f:0.86f)));
            g.setFont(Font(jmin(i==0?18.0f:14.0f,lineHeight*0.86f),i==0?Font::bold:Font::plain));
            g.drawFittedText(lines[i],line,Justification::centred,1,0.9f);
        }
    }
    int getSliderThumbRadius(Slider& slider) override{
        if(slider.getComponentID()=="panFader")return 7;
        if(slider.getComponentID()=="volumeFader"||slider.getComponentID()=="tempoFader")
            return jlimit(10,18,slider.getHeight()/3);
        return LookAndFeel_V4::getSliderThumbRadius(slider);
    }
    void drawLinearSlider(Graphics& g,int x,int y,int width,int height,float sliderPos,
                          float minSliderPos,float maxSliderPos,const Slider::SliderStyle style,Slider& slider) override{
        if(slider.getComponentID()=="panFader"&&style==Slider::LinearVertical){
            const float top=slider.getPositionOfValue(1),bottom=slider.getPositionOfValue(-1);
            const float mid=slider.getPositionOfValue(0),cx=x+width*.5f;
            if(bottom<=top||width<=0)return;
            const float pos=jlimit(top,bottom,sliderPos);
            g.setColour(Colour(liveColour::faderWell));
            g.fillRoundedRectangle(cx-3,top,6,bottom-top,3);
            g.setColour(Colour(liveColour::fader));
            g.fillRoundedRectangle(cx-3,jmin(mid,pos),6,std::abs(mid-pos),3);
            g.drawHorizontalLine((int)mid,cx-9,cx+9);
            g.setColour(Colour(liveColour::faderThumb));
            const float thumbWidth=(float)jmin(26,width-2);
            if(thumbWidth>0)g.fillRoundedRectangle(cx-thumbWidth*.5f,pos-5,thumbWidth,10,3);
            return;
        }
        const bool isTempo=slider.getComponentID()=="tempoFader";
        if((!isTempo&&slider.getComponentID()!="volumeFader")||style!=Slider::LinearHorizontal){
            LookAndFeel_V4::drawLinearSlider(g,x,y,width,height,sliderPos,minSliderPos,maxSliderPos,style,slider);
            return;
        }
        if(width<=0||height<=0)return;
        const float radius=(float)jmin(getSliderThumbRadius(slider),jmax(1,width/2));
        // Use JUCE's actual value endpoints, matching mouse/touch hit testing.
        const float left=slider.getPositionOfValue(slider.getMinimum());
        const float right=slider.getPositionOfValue(slider.getMaximum());
        const float cy=y+height*.5f;
        if(right<=left)return;
        const float pos=jlimit(left,right,sliderPos);
        const float trackH=jmin(12.0f,height*.35f);
        const float handleH=jmin(38.0f,height-2.0f);
        const float handleW=radius*2.0f;
        g.setColour(Colour(liveColour::faderWell));
        g.fillRoundedRectangle(left,cy-trackH*.5f,right-left,trackH,trackH*.5f);
        g.setColour(Colour(isTempo?liveColour::tempoFader:liveColour::fader).withMultipliedAlpha(slider.isEnabled()?1.f:0.5f));
        if(pos>left)g.fillRoundedRectangle(left,cy-trackH*.5f,pos-left,trackH,trackH*.5f);
        if(handleH<=0)return;
        const juce::Rectangle<float> thumb(pos-radius,cy-handleH*.5f,handleW,handleH);
        g.setColour(Colour(isTempo?liveColour::tempoThumb:liveColour::faderThumb).withMultipliedAlpha(slider.isEnabled()?1.f:0.65f));
        g.fillRoundedRectangle(thumb,5.0f);
        g.setColour(Colour(isTempo?0xff70502d:0xff594d88));
        g.fillRoundedRectangle(pos-1.5f,cy-handleH*.26f,3.0f,handleH*.52f,1.5f);
    }
    Font getPopupMenuFont() override{return Font(19.0f);}
};
struct RackView::PendingRack {
    struct Lane {
        std::array<std::unique_ptr<Bridge>,effects+1> chain;
        float gain=defaultVolumeGain,pan=0;
        MidiRoute route;
        OutputRoute output;
        bool mute=false,solo=false;
    };
    std::array<Lane,slots> lanes;
    Engine::Chain masterChain;
    OutputRoute masterOutput;
    bool masterFxBypass=false;
    std::array<int,learnTargets> maps{};
    float master=defaultVolumeGain,bpm=120.f;
    bool external=false;
    String name;
    ~PendingRack(){for(auto& lane:lanes)for(auto& p:lane.chain)if(p)p->requestQuit();for(auto& p:masterChain)if(p)p->requestQuit();}
};
static String targetName(int k){
    if(k==0)return "Master level";
    if(k<=5)return "Slot "+String(k)+" level";
    if(k<=10)return "Slot "+String(k-5)+" mute";
    if(k<=15)return "Slot "+String(k-10)+" solo";
    return "Tempo";
}
namespace {
Image touchRackLogo(){
    return ImageCache::getFromMemory(BinaryData::logo_png,BinaryData::logo_pngSize);
}
class AboutPage final:public Component {
public:
    AboutPage():logo(touchRackLogo()){
        credit.setText("This app dreamed up by",dontSendNotification);
        creditPeriod.setText(".",dontSendNotification);
        for(auto* label:{&credit,&creditPeriod}){
            label->setFont(creditFont);
            label->setColour(Label::textColourId,Colours::white);
            label->setBorderSize(BorderSize<int>(0));
            label->setJustificationType(Justification::centredLeft);
            addAndMakeVisible(*label);
        }
        flexstyleLink.setFont(creditFont,false,Justification::centred);
        flexstyleLink.setColour(HyperlinkButton::textColourId,Colour(liveColour::accent));
        flexstyleLink.setTooltip("Open flexstylemusic.com in your browser");
        addAndMakeVisible(flexstyleLink);
        flexstyleLogo.setImage(ImageCache::getFromMemory(BinaryData::flexstyle_png,BinaryData::flexstyle_pngSize),
                               RectanglePlacement::centred);
        addAndMakeVisible(flexstyleLogo);
        auto* app=JUCEApplication::getInstance();
        version.setText("Version "+(app?app->getApplicationVersion():String("0.6.6")),dontSendNotification);
        version.setFont(Font(16.f));
        version.setColour(Label::textColourId,Colour(liveColour::accent));
        version.setJustificationType(Justification::centred);
        addAndMakeVisible(version);
        title.setText("Licensing and attribution",dontSendNotification);
        title.setFont(Font(18.f,Font::bold));
        title.setColour(Label::textColourId,Colours::white);
        addAndMakeVisible(title);
        notices.setMultiLine(true,true);
        notices.setReadOnly(true);
        notices.setScrollbarsShown(true);
        notices.setCaretVisible(false);
        notices.setFont(Font(15.f));
        notices.setColour(TextEditor::backgroundColourId,Colour(liveColour::background));
        notices.setColour(TextEditor::textColourId,Colours::white);
        notices.setColour(TextEditor::outlineColourId,Colour(0xff555976));
        notices.setText(String::fromUTF8(BinaryData::about_notices_txt,BinaryData::about_notices_txtSize),false);
        notices.setCaretPosition(0);
        addAndMakeVisible(notices);
        close.setColour(TextButton::buttonColourId,Colour(0xff6242a5));
        close.setColour(TextButton::textColourOffId,Colours::white);
        close.onClick=[this]{
            if(auto* window=findParentComponentOfClass<DialogWindow>())window->exitModalState(0);
        };
        addAndMakeVisible(close);
        setSize(700,660);
    }
    void paint(Graphics& g) override{
        g.fillAll(Colour(liveColour::header));
        if(logo.isValid())g.drawImageWithin(logo,16,14,getWidth()-32,64,RectanglePlacement::centred,false);
    }
    void resized() override{
        auto area=getLocalBounds().reduced(16);
        area.removeFromTop(68);
        auto line=area.removeFromTop(44);
        const int prefixWidth=creditFont.getStringWidth(credit.getText())+2;
        const int gap=creditFont.getStringWidth(" ");
        const int linkWidth=creditFont.getStringWidth(flexstyleLink.getButtonText())+4;
        const int periodWidth=creditFont.getStringWidth(".")+3;
        auto sentence=line.withSizeKeepingCentre(prefixWidth+gap+linkWidth+periodWidth,line.getHeight());
        credit.setBounds(sentence.removeFromLeft(prefixWidth));
        sentence.removeFromLeft(gap);
        flexstyleLink.setBounds(sentence.removeFromLeft(linkWidth));
        creditPeriod.setBounds(sentence);
        auto brand=area.removeFromTop(65);
        flexstyleLogo.setBounds(brand.withSizeKeepingCentre(jmin(300,brand.getWidth()),brand.getHeight()));
        version.setBounds(area.removeFromTop(26));
        area.removeFromTop(8);
        title.setBounds(area.removeFromTop(28));
        close.setBounds(area.removeFromBottom(48).removeFromRight(160));
        area.removeFromBottom(10);
        notices.setBounds(area);
    }
private:
    Image logo;
    const Font creditFont{22.f,Font::bold};
    Label credit,creditPeriod,version,title;
    HyperlinkButton flexstyleLink{"Flexstyle",URL("https://flexstylemusic.com")};
    ImageComponent flexstyleLogo;
    TextEditor notices;
    TextButton close{"CLOSE"};
};
}
RackView::LogoButton::LogoButton():Button("About TouchRack"),logo(touchRackLogo()){
    setTooltip("About TouchRack - licensing and attribution");
    setTitle("About TouchRack");
    setWantsKeyboardFocus(true);
}
void RackView::LogoButton::paintButton(Graphics& g,bool,bool){
    // The wordmark is a static image in every button state. Keep its
    // About action and keyboard activation, but never paint a state effect.
    if(logo.isValid())
        g.drawImageWithin(logo,0,0,getWidth(),getHeight(),RectanglePlacement::centred,false);
    else{
        g.setColour(Colours::white);g.setFont(Font(27.f,Font::bold));
        g.drawFittedText("TouchRack",getLocalBounds(),Justification::centredLeft,1);
    }
}
void RackView::showAbout(){
    if(auto* page=aboutPage.getComponent()){
        if(auto* window=page->findParentComponentOfClass<DialogWindow>())window->toFront(true);
        return;
    }
    auto* page=new AboutPage();
    aboutPage=page;
    DialogWindow::LaunchOptions options;
    options.content.setOwned(page);
    options.dialogTitle="About TouchRack";
    options.dialogBackgroundColour=Colour(liveColour::header);
    options.escapeKeyTriggersCloseButton=true;
    options.useNativeTitleBar=true;
    options.resizable=true;
    options.componentToCentreAround=this;
    if(auto* window=options.launchAsync())window->setResizeLimits(480,480,1400,1200);
}
RackView::CpuMeter::CpuMeter():Component("CPU activity"){
    setTitle("Audio CPU activity");
    refreshTooltip();
}
void RackView::CpuMeter::refreshTooltip(){
    setTooltip(running?"CPU (audio callback): "+String(percent,1)+"%":String("CPU: no audio device running"));
    lastTipUpdate=Time::getMillisecondCounter();
}
void RackView::CpuMeter::mouseEnter(const MouseEvent&){
    // Sample immediately on hover, then hold long enough for the existing
    // 700 ms TooltipWindow delay to elapse even when the load fluctuates.
    refreshTooltip();
}
void RackView::CpuMeter::update(double value,bool active){
    const bool stateChanged=running!=active;
    running=active;
    percent=active?cpuUsagePercent(value):0.0;
    // Keep the bar responsive at 10 Hz while updating tooltip text at a
    // slower cadence, so it doesn't flicker or continually restart its delay.
    if(stateChanged||Time::getMillisecondCounter()-lastTipUpdate>=1500u)
        refreshTooltip();
    repaint();
}
void RackView::CpuMeter::paint(Graphics& g){
    auto area=getLocalBounds();
    const auto label=area.removeFromLeft(35);
    g.setFont(Font(12.f,Font::bold));
    g.setColour(Colour(0xffb4c5d5));
    g.drawFittedText("CPU",label,Justification::centredLeft,1);
    const auto well=area.reduced(1,5).toFloat();
    if(well.isEmpty())return;
    g.setColour(Colour(liveColour::cpuWell));
    g.fillRoundedRectangle(well,4.f);
    const auto fill=well.withWidth((float)(well.getWidth()*cpuMeterFraction(percent)));
    if(fill.getWidth()>0.f){
        g.setColour(Colour(cpuMeterWarning(percent)?liveColour::cpuOverload:liveColour::cpuMeter));
        g.fillRoundedRectangle(fill,jmin(4.f,fill.getWidth()*.5f));
    }
    g.setColour(Colour(0xff66627c));
    g.drawRoundedRectangle(well,4.f,1.f);
}
void RackView::RackPresetButton::showContext(){
    stopTimer();gesture.cancel();setState(Button::buttonNormal);
    if(isEnabled()&&onContext)onContext();
}
void RackView::RackPresetButton::mouseDown(const MouseEvent& e){
    stopTimer();gesture.cancel();
    if(!isEnabled())return;
    if(e.mods.isPopupMenu()){
        if(gesture.begin(true)==PresetGestureAction::menu)showContext();
        return;
    }
    if(!e.mods.isLeftButtonDown()&&!e.source.isTouch())return;
    gesture.begin(false);setState(Button::buttonDown);
    startTimer(presetHoldMilliseconds);
}
void RackView::RackPresetButton::mouseDrag(const MouseEvent& e){
    if(!gesture.move(e.getDistanceFromDragStart(),getLocalBounds().contains(e.getPosition()))){
        stopTimer();setState(Button::buttonNormal);
    }
}
void RackView::RackPresetButton::mouseUp(const MouseEvent& e){
    stopTimer();
    const auto action=gesture.release(getLocalBounds().contains(e.getPosition()));
    setState(Button::buttonNormal);
    if(isEnabled()&&action==PresetGestureAction::recall)triggerClick();
}
void RackView::RackPresetButton::timerCallback(){
    stopTimer();
    if(isEnabled()&&gesture.hold()==PresetGestureAction::menu)showContext();
    else{gesture.cancel();setState(Button::buttonNormal);}
}
// A rack-local dropdown is deliberately non-modal so the very same
// Options button remains clickable while the menu is open. A transparent
// shield consumes outside taps instead of activating a control underneath.
class RackView::OptionsOverlay final:public Component {
public:
    explicit OptionsOverlay(RackView& owner):rackView(owner){
        setWantsKeyboardFocus(true);
        for(int i=0;i<(int)items.size();++i){
            auto& item=items[(size_t)i];
            addAndMakeVisible(item);item.setComponentID("optionsItem");
            item.setColour(TextButton::buttonColourId,Colour(0xff34374e));
            item.setColour(TextButton::buttonOnColourId,Colour(0xff34374e));
            item.onClick=[this,i]{rackView.closeOptions();rackView.handleOptionsChoice(i+1);};
        }
    }
    void refresh(){
        auto* window=rackView.findParentComponentOfClass<DocumentWindow>();
        const bool fullscreen=window&&Desktop::getInstance().getKioskModeComponent()==window;
        items[0].setButtonText("Audio / MIDI");
        items[0].setEnabled(!rackView.pendingRack&&rackView.pendingSave==File());
        items[1].setButtonText(fullscreen?"Exit Full Screen (F11)":"Full Screen (F11)");
        items[1].setEnabled(window!=nullptr&&rackView.onToggleFullScreen!=nullptr);
        items[2].setButtonText("Show Stats");
        items[2].setToggleState(rackView.showStats,dontSendNotification);
        items[3].setButtonText("Show CPU Meter");
        items[3].setToggleState(rackView.showCpuMeter,dontSendNotification);
        items[4].setButtonText("Reset Stats");
        items[5].setButtonText("Round Tap Tempo");
        items[5].setToggleState(rackView.roundTapTempo,dontSendNotification);
        items[6].setButtonText("Plug-in Scan Paths");
        items[7].setButtonText(rackView.engine.learnTarget.load()>=0?"MIDI Learn (waiting for CC)":"MIDI Learn");
        items[7].setEnabled(!rackView.pendingRack&&rackView.pendingSave==File());
        items[8].setButtonText("Metronome Settings");
    }
    void resized() override{
        const auto anchor=rackView.optionsButton.getBounds();
        const int width=jmin(290,getWidth());
        const int height=(int)items.size()*52+12;
        const int x=jlimit(0,jmax(0,getWidth()-width),anchor.getRight()-width);
        const int y=jlimit(0,jmax(0,getHeight()-height),anchor.getBottom()+4);
        panel={x,y,width,height};
        auto area=panel.reduced(6);
        for(auto& item:items)item.setBounds(area.removeFromTop(52).reduced(0,2));
    }
    void paint(Graphics& g) override{
        g.setColour(Colour(liveColour::header));g.fillRoundedRectangle(panel.toFloat(),8.f);
        g.setColour(Colour(0xff555976));g.drawRoundedRectangle(panel.toFloat().reduced(.75f),8.f,1.5f);
    }
    void mouseDown(const MouseEvent& e) override{
        if(!panel.contains(e.getPosition()))rackView.closeOptions();
    }
    bool keyPressed(const KeyPress& key) override{
        if(key.getKeyCode()==KeyPress::escapeKey){rackView.closeOptions();return true;}
        if(key.getKeyCode()==KeyPress::F11Key){
            rackView.closeOptions();
            if(rackView.onToggleFullScreen)rackView.onToggleFullScreen();
            return true;
        }
        if(key.getKeyCode()==KeyPress::upKey||key.getKeyCode()==KeyPress::downKey){
            const int direction=key.getKeyCode()==KeyPress::downKey?1:-1;
            int index=direction>0?-1:0;
            const int count=(int)items.size();
            for(int i=0;i<count;++i)if(items[(size_t)i].hasKeyboardFocus(false)){index=i;break;}
            for(int i=0;i<count;++i){
                index=(index+direction+count)%count;
                if(items[(size_t)index].isEnabled()){items[(size_t)index].grabKeyboardFocus();break;}
            }
            return true;
        }
        return false;
    }
private:
    RackView& rackView;
    std::array<TextButton,9> items;
    juce::Rectangle<int> panel;
};
RackView::RackView():skin(std::make_unique<Skin>()){
    setLookAndFeel(skin.get());
    auto label=[this](Label& l,const String& text,float size,Colour c=Colour(0xffb4c5d5)){
        l.setText(text,dontSendNotification);l.setFont(Font(size));l.setColour(Label::textColourId,c);addAndMakeVisible(l);
    };
    addAndMakeVisible(heading);
    heading.onClick=[this]{showAbout();};
    label(subheading,"LIVE INSTRUMENT HOST",13,Colour(liveColour::accent));
    label(deviceStatus,"Audio starting",14);
    label(masterLabel,"OUTPUT LEVEL",12);
    label(masterTitle,"Master",18,Colour(liveColour::accent));
    label(masterOutputLabel,"Audio Output",12);
    masterOutputLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(masterOutput);masterOutput.setComponentID("outputRoute");
    masterOutput.setColour(TextButton::buttonColourId,Colour(liveColour::picker));
    masterOutput.onClick=[this]{showMasterOutputMenu();};
    addAndMakeVisible(cpuMeter);
    label(activity,"Ready",12);label(operationStatus,"",14);label(tempoLabel,"Tempo",21,Colours::white);label(presetLabel,"Presets",21,Colours::white);
    tempoLabel.setFont(Font(21.f,Font::bold));tempoLabel.setJustificationType(Justification::centred);
    presetLabel.setFont(Font(21.f,Font::bold));presetLabel.setJustificationType(Justification::centred);
    for(auto* b:{&play,&stop,&sync,&tap,&clickButton,&saveRack,&openRack})addAndMakeVisible(*b);
    play.setComponentID("transportPlay");stop.setComponentID("transportStop");
    play.setButtonText("PLAY");stop.setButtonText("STOP");
    play.setColour(TextButton::buttonColourId,Colour(0xff216b39));
    play.setColour(TextButton::buttonOnColourId,Colour(0xff2b8045));
    stop.setColour(TextButton::buttonColourId,Colour(0xffa82f43));
    addAndMakeVisible(tempo);tempo.setRange(minTempo,maxTempo,1.0);tempo.setValue(120);
    tempo.setSliderStyle(Slider::LinearHorizontal);tempo.setComponentID("tempoFader");
    tempo.setTextBoxStyle(Slider::NoTextBox,false,0,0);
    addAndMakeVisible(tempoValue);tempoValue.setFont(Font(19.f,Font::bold));
    tempoValue.setJustification(Justification::centred);
    tempoValue.setColour(TextEditor::textColourId,Colour(liveColour::tempoThumb));
    tempoValue.setColour(TextEditor::backgroundColourId,Colour(liveColour::faderWell));
    tempoValue.setColour(TextEditor::outlineColourId,Colour(0xff555976));
    tempoValue.setColour(TextEditor::focusedOutlineColourId,Colour(liveColour::tempoFader));
    tempoValue.setInputRestrictions(12,"0123456789.");
    tempoValue.setText("120",false);tempoValue.setSelectAllWhenFocused(true);
    tempoValue.setTooltip("Type a tempo in BPM, including decimal values");
    tempoValue.onTextChange=[this]{tempoEntryDirty=true;};
    tempoValue.onReturnKey=[this]{commitTempoEntry();tempoValue.giveAwayKeyboardFocus();};
    tempoValue.onFocusLost=[this]{commitTempoEntry();};
    tempoValue.onEscapeKey=[this]{tempoEntryDirty=false;updateTempoEntry(engine.bpm.load());tempoValue.giveAwayKeyboardFocus();};
    tempo.onValueChange=[this]{if(tempo.isEnabled()&&!engine.externalClock.load()&&!pendingRack&&pendingSave==File()){engine.bpm=(float)wholeTempo(tempo.getValue());updateTempoEntry(engine.bpm.load());}};
    tempo.onDragStart=[this]{if(tempo.isEnabled()&&!engine.externalClock.load()&&!pendingRack&&pendingSave==File()){engine.bpm=(float)wholeTempo(tempo.getValue());updateTempoEntry(engine.bpm.load());}};
    play.onClick=[this]{engine.playing=true;};
    stop.onClick=[this]{engine.playing=false;engine.resetClock=true;};
    sync.onClick=[this]{engine.externalClock=!engine.externalClock.load();engine.playing=false;engine.resetClock=true;};
    tap.onClick=[this]{
        auto now=Time::getMillisecondCounterHiRes();const double elapsed=lastTap>0?now-lastTap:0;lastTap=now;
        double bpm=0;
        if(tappedTempo(elapsed,roundTapTempo,bpm)){
            engine.bpm=(float)bpm;
            updateTempoEntry(bpm);
        }
    };
    saveRack.onClick=[this]{chooseRackFile(true);};openRack.onClick=[this]{chooseRackFile(false);};
    clickButton.setClickingTogglesState(true);
    clickButton.setColour(TextButton::buttonColourId,Colour(0xff34374e));
    clickButton.setColour(TextButton::buttonOnColourId,Colour(0xff176c68));
    clickButton.setTooltip("Toggle metronome; in internal mode it also runs while transport is stopped.");
    clickButton.onClick=[this]{engine.clickEnabled=clickButton.getToggleState();};
    label(clickVolumeLabel,"Click "+String((int)std::lround(engine.clickGain.load()*100))+"%",12);
    clickVolumeLabel.setJustificationType(Justification::centred);
    addAndMakeVisible(clickVolume);clickVolume.setName("Metronome volume");clickVolume.setComponentID("volumeFader");clickVolume.setSliderStyle(Slider::LinearHorizontal);
    clickVolume.setTextBoxStyle(Slider::NoTextBox,false,0,0);
    clickVolume.setRange(0,1,.01);clickVolume.setValue(engine.clickGain.load());
    clickVolume.setTooltip("Metronome level (independent of master fader)");
    clickVolume.onValueChange=[this]{
        engine.clickGain=(float)clickVolume.getValue();
        clickVolumeLabel.setText("Click "+String((int)std::lround(clickVolume.getValue()*100))+"%",dontSendNotification);
    };
    clickVolume.onDragEnd=[this]{engine.saveClickPreferences();};
    clickLamp.startTimerHz(60);
    for(int i=0;i<(int)presets.size();++i){
        auto& b=presets[(size_t)i];addAndMakeVisible(b);b.setComponentID("rackPreset");
        b.setColour(TextButton::buttonColourId,Colour(liveColour::presetEmpty));
        b.setColour(TextButton::buttonOnColourId,Colour(liveColour::presetActive));
        b.setTooltip("Tap to recall. Right-click or press and hold to save or clear this preset.");
        b.onClick=[this,i]{
            if(presetPromptOpen||pendingRack||pendingSave!=File())return;
            if(presetFile(i).existsAsFile())beginRecall(presetFile(i),i);
            else operationMessage="Preset "+String(i+1)+" is empty. Right-click or hold to save.";
        };
        b.onContext=[this,i]{showRackPresetMenu(i);};
    }
    for(auto* b:{&optionsButton,&panicButton})addAndMakeVisible(*b);
    panicButton.setComponentID("panicAction");
    panicButton.setColour(TextButton::buttonColourId,Colour(0xff963a50));
    panicButton.setTooltip("Clear stuck MIDI notes: sends sustain-off, all-notes-off and all-sound-off on every MIDI channel. Does not stop playback.");
    panicButton.onClick=[this]{engine.panic();};
    optionsButton.setComponentID("laneAction");
    optionsButton.setTooltip("Audio / MIDI, Plug-in Scan Paths, Full Screen (F11), Show Stats, Show CPU Meter, Round Tap Tempo, Reset Stats, MIDI Learn, Metronome Settings");
    optionsButton.onClick=[this]{showOptions();};
    addAndMakeVisible(master);master.setComponentID("volumeFader");master.setSliderStyle(Slider::LinearHorizontal);master.setTextBoxStyle(Slider::TextBoxRight,false,60,34);
    master.setRange(0,maxVolumeGain,0.01);master.setValue(engine.master.load());master.onValueChange=[this]{engine.master=(float)master.getValue();};
    addAndMakeVisible(masterFx);masterFx.setComponentID("fxAction");masterFx.setColour(TextButton::buttonColourId,Colour(liveColour::fxEmpty));
    masterFx.onClick=[this]{fxMenu(slots);};
    addAndMakeVisible(masterMute);
    masterMute.setComponentID("masterMute");
    masterMute.setClickingTogglesState(true);
    masterMute.setColour(TextButton::buttonColourId,Colour(0xff51313b));
    masterMute.setColour(TextButton::buttonOnColourId,Colour(0xffcf3e52));
    masterMute.setTooltip("Mute every hardware output, including direct lane outputs");
    masterMute.onClick=[this]{
        const bool muted=masterMute.getToggleState();
        engine.masterMuted=muted;
        masterMute.setButtonText(muted?"MASTER MUTED":"MASTER MUTE");
        masterMute.setTooltip(muted?"Unmute all hardware outputs":"Mute every hardware output, including direct lane outputs");
        repaint(masterMeter);
    };
    for(int i=0;i<slots;++i){
        auto& r=rows[i];
        label(r.index,String(i+1),26,Colour(liveColour::accent));
        label(r.channelLabel,"MIDI Input",12);label(r.outputLabel,"Audio Output",12);r.channelLabel.setJustificationType(Justification::centred);r.outputLabel.setJustificationType(Justification::centred);label(r.gainLabel,"Level "+String((int)std::lround(defaultVolumeGain*100.0))+"%",12);
        addAndMakeVisible(r.channel);r.channel.setComponentID("midiRoute");
        r.channel.setColour(TextButton::buttonColourId,Colour(liveColour::picker));
        r.channel.onClick=[this,i]{showMidiRouteMenu(i);};
        addAndMakeVisible(r.output);r.output.setComponentID("outputRoute");
        r.output.setColour(TextButton::buttonColourId,Colour(liveColour::picker));
        r.output.onClick=[this,i]{showOutputRouteMenu(i);};
        addAndMakeVisible(r.instrument);r.instrument.setComponentID("pluginSlot");r.instrument.setColour(TextButton::buttonColourId,Colour(liveColour::instrumentEmpty));
        r.instrument.onClick=[this,i]{pluginMenu(i,0);};
        addAndMakeVisible(r.fx);r.fx.setComponentID("fxAction");r.fx.setColour(TextButton::buttonColourId,Colour(liveColour::fxEmpty));
        r.fx.onClick=[this,i]{fxMenu(i);};
        for(auto* b:{&r.patchPrev,&r.patchNext,&r.patchPicker}){
            addAndMakeVisible(*b);b->setComponentID("patchAction");
            b->setColour(TextButton::buttonColourId,Colour(b==&r.patchPicker?liveColour::picker:liveColour::step));b->setEnabled(false);
        }
        r.patchPrev.onClick=[this,i]{if(!engine.queuePatch(i,false))operationMessage="Native patch change unavailable (no host programs, instrument not ready, or queue full).";};
        r.patchNext.onClick=[this,i]{if(!engine.queuePatch(i,true))operationMessage="Native patch change unavailable (no host programs, instrument not ready, or queue full).";};
        r.patchPicker.onClick=[this,i]{showPresetBrowser(i);};
        for(auto* b:{&r.mute,&r.solo}){
            addAndMakeVisible(*b);b->setClickingTogglesState(true);b->setComponentID("laneAction");
        }
        r.mute.setButtonText("MUTE");r.solo.setButtonText("SOLO");
        r.mute.setColour(TextButton::buttonColourId,Colour(0xff51313b));
        r.mute.setColour(TextButton::buttonOnColourId,Colour(0xffcf3e52));
        r.solo.setColour(TextButton::buttonColourId,Colour(0xff504326));
        r.solo.setColour(TextButton::buttonOnColourId,Colour(0xffefbd59));
        r.solo.setColour(TextButton::textColourOnId,Colour(0xff24190a));
        r.mute.onClick=[this,i]{engine.rack[i].mute=rows[i].mute.getToggleState();};
        r.solo.onClick=[this,i]{engine.rack[i].solo=rows[i].solo.getToggleState();};
        addAndMakeVisible(r.gain);r.gain.setComponentID("volumeFader");r.gain.setSliderStyle(Slider::LinearHorizontal);r.gain.setTextBoxStyle(Slider::NoTextBox,false,0,0);r.gain.setRange(0,maxVolumeGain,0.01);r.gain.setValue(engine.rack[(size_t)i].gain.load());
        r.gain.onValueChange=[this,i]{engine.rack[i].gain=(float)rows[i].gain.getValue();};
        label(r.panLabel,"PAN C",11);r.panLabel.setJustificationType(Justification::centred);
        addAndMakeVisible(r.pan);r.pan.setName("Lane "+String(i+1)+" stereo balance");r.pan.setComponentID("panFader");r.pan.setSliderStyle(Slider::LinearVertical);
        r.pan.setTextBoxStyle(Slider::NoTextBox,false,0,0);r.pan.setRange(-1,1,.01);
        r.pan.setDoubleClickReturnValue(true,0);
        r.pan.setValue(engine.rack[(size_t)i].pan.load());
        r.pan.setTooltip("Stereo balance: up = right, down = left. Double-click to centre.");
        r.pan.onValueChange=[this,i]{engine.rack[i].pan=(float)rows[i].pan.getValue();};
    }
    if(auto preferences=XmlDocument::parse(appFolder().getChildFile("ui.xml"))){
        if(preferences->hasTagName("TouchRackUI")){
            showStats=preferences->getBoolAttribute("showStats",true);
            // 1.3.0 controlled both together; migrate its existing visibility.
            showCpuMeter=preferences->getBoolAttribute("showCpuMeter",showStats);
            roundTapTempo=preferences->getBoolAttribute("roundTapTempo",false);
        }
    }
    applyStatVisibility();
    optionsOverlay=std::make_unique<OptionsOverlay>(*this);
    addChildComponent(*optionsOverlay);
    setSize(1280,860);startTimerHz(10);
}
RackView::~RackView(){
    stopTimer();clickLamp.stopTimer();
    if(auto* page=clickSettingsView.getComponent())
        if(auto* window=page->findParentComponentOfClass<DialogWindow>())window->exitModalState(0);
    if(optionsOverlay)optionsOverlay->setVisible(false);
    if(auto* page=aboutPage.getComponent())
        if(auto* window=page->findParentComponentOfClass<DialogWindow>())window->exitModalState(0);
    if(auto* browser=presetBrowser.getComponent())
        if(auto* window=browser->findParentComponentOfClass<DialogWindow>())window->exitModalState(0);
    engine.snapshotPaused=false;setLookAndFeel(nullptr);
}
void RackView::paint(Graphics& g){
    g.fillAll(Colour(liveColour::background));
    auto top=getLocalBounds().removeFromTop(operationStatus.getBottom());g.setColour(Colour(liveColour::headerPanel));g.fillRect(top);
    auto paintPanel=[&g](juce::Rectangle<int> panel,unsigned fill,unsigned border){
        if(panel.isEmpty())return;
        auto r=panel.toFloat().reduced(0.75f);
        g.setColour(Colour(fill));g.fillRoundedRectangle(r,8.f);
        g.setColour(Colour(border));g.drawRoundedRectangle(r,8.f,1.5f);
    };
    paintPanel(tempoPanel,liveColour::tempoPanel,liveColour::tempoBorder);
    paintPanel(presetPanel,liveColour::presetPanel,liveColour::presetBorder);
    for(auto& r:rows){
        auto bounds=r.index.getBounds().withX(20).withWidth(getWidth()-40).expanded(0,3);
        g.setColour(Colour(liveColour::lane));g.fillRoundedRectangle(bounds.toFloat(),12);
        g.setColour(Colour(0xff3e4058));g.fillRoundedRectangle(r.meter.toFloat(),3);
        auto v=engine.rack[&r-&rows[0]].peak.load();
        auto meter=r.meter.withWidth((int)(r.meter.getWidth()*jlimit(0.0f,1.0f,std::sqrt(v))));
        g.setColour(v>1?Colour(0xffffb86b):Colour(liveColour::meter));g.fillRoundedRectangle(meter.toFloat(),3);
    }
    g.setColour(Colour(0xff232d39));g.fillRoundedRectangle(masterPanel.toFloat(),12);
    g.setColour(Colour(0xff437b80));g.drawRoundedRectangle(masterPanel.toFloat(),12,1.5f);
    g.setColour(Colour(0xff3e4058));g.fillRoundedRectangle(masterMeter.toFloat(),3);
    auto peak=engine.masterMuted.load()?0.f:engine.masterPeak.load();
    g.setColour(peak>1?Colour(0xffffb86b):Colour(liveColour::meter));
    g.fillRoundedRectangle(masterMeter.withWidth((int)(masterMeter.getWidth()*jlimit(0.f,1.f,std::sqrt(peak)))).toFloat(),3);
}
void RackView::resized(){
    auto a=getLocalBounds().reduced(20,8);
    auto h=a.removeFromTop(58);
    auto brand=h.removeFromLeft(195);heading.setBounds(brand.removeFromTop(40));subheading.setBounds(brand);
    panicButton.setBounds(h.removeFromRight(headerPanicWidth).reduced(2,1));
    optionsButton.setBounds(h.removeFromRight(headerOptionsWidth).reduced(3,5));
    auto statusArea=h.reduced(5,2);
    if(showStats){
        deviceStatus.setBounds(statusArea.removeFromTop(statusArea.getHeight()/2));
        if(showCpuMeter){
            cpuMeter.setBounds(statusArea.removeFromLeft(cpuMeterWidth));
            statusArea.removeFromLeft(8);
        }
        activity.setBounds(statusArea);
    }else if(showCpuMeter){
        // Keep the fixed-width meter vertically centred when shown alone.
        cpuMeter.setBounds(statusArea.removeFromLeft(cpuMeterWidth).withSizeKeepingCentre(cpuMeterWidth,statusArea.getHeight()/2));
    }
    auto controls=a.removeFromTop(62);
    play.setBounds(controls.removeFromLeft(88).reduced(3));stop.setBounds(controls.removeFromLeft(88).reduced(3));
    sync.setBounds(controls.removeFromLeft(116).reduced(3));tap.setBounds(controls.removeFromLeft(62).reduced(3));
    clickButton.setBounds(controls.removeFromRight(125).reduced(3));
    auto clickArea=controls.removeFromRight(clickVolumeWidth).reduced(4,3);
    clickVolumeLabel.setBounds(clickArea.removeFromTop(19));
    clickVolume.setBounds(clickArea);
    tempoPanel=controls.reduced(2,1);
    auto tempoArea=tempoPanel.reduced(tempoPanelInset,3);
    auto readout=tempoArea.removeFromLeft(tempoReadoutWidth);
    tempoLabel.setBounds(readout.removeFromTop(24));
    tempoValue.setBounds(readout.reduced(4,1));
    tempo.setBounds(tempoArea.reduced(3,2));
    auto bank=a.removeFromTop(62);
    saveRack.setBounds(bank.removeFromLeft(102).reduced(3));openRack.setBounds(bank.removeFromLeft(102).reduced(3));
    presetPanel=bank.reduced(2,1);
    auto presetArea=presetPanel.reduced(presetPanelInset,3);
    presetLabel.setBounds(presetArea.removeFromLeft(presetHeadingWidth));
    for(int i=0;i<(int)presets.size();++i)
        presets[(size_t)i].setBounds(presetArea.removeFromLeft(presetArea.getWidth()/((int)presets.size()-i)).reduced(3,1));
    operationStatus.setBounds(a.removeFromTop(22));
    auto masterArea=a.removeFromBottom(jlimit(78,105,a.getHeight()/6)).reduced(0,3);
    masterPanel=masterArea;
    a.removeFromBottom(4);
    auto rowHeight=a.getHeight()/slots;
    for(auto& r:rows){
        auto area=a.removeFromTop(rowHeight).reduced(5,5);
        r.index.setBounds(area.removeFromLeft(38));
        auto midi=area.removeFromLeft(midiRouteWidth);r.channelLabel.setBounds(midi.removeFromTop(18));
        r.channel.setBounds(midi.removeFromTop(jmin(44,midi.getHeight())).reduced(2,0));
        auto outputRoute=area.removeFromLeft(outputRouteWidth);
        r.outputLabel.setBounds(outputRoute.removeFromTop(18));
        r.output.setBounds(outputRoute.removeFromTop(jmin(44,outputRoute.getHeight())).reduced(2,0));
        // Dedicated full-height action pads, independent of the level slider.
        auto actions=area.removeFromRight(jlimit(158,212,getWidth()/6));
        r.mute.setBounds(actions.removeFromLeft(actions.getWidth()/2).reduced(3,1));
        r.solo.setBounds(actions.reduced(3,1));
        area.reduce(5,0);
        const auto widths=liveLaneWidths(area.getWidth()-lanePanWidth);
        auto mix=area.removeFromRight(widths.fader).reduced(5,2);
        auto levelStrip=mix.removeFromTop(16);
        r.gainLabel.setBounds(levelStrip.removeFromLeft(jmin(86,levelStrip.getWidth())));
        r.meter=levelStrip.reduced(2,4);
        r.gain.setBounds(mix);
        r.instrument.setBounds(area.removeFromLeft(widths.instrument).reduced(3,0));
        r.patchPrev.setBounds(area.removeFromLeft(widths.prev).reduced(3,1));
        r.patchPicker.setBounds(area.removeFromLeft(widths.picker).reduced(3,1));
        r.patchNext.setBounds(area.removeFromLeft(widths.next).reduced(3,1));
        auto panArea=area.removeFromRight(lanePanWidth).reduced(2,0);
        r.panLabel.setBounds(panArea.removeFromTop(16));
        r.pan.setBounds(panArea);
        r.fx.setBounds(area.reduced(3,1));
    }
    masterArea.reduce(10,7);
    masterTitle.setBounds(masterArea.removeFromLeft(masterTitleWidth));
    auto masterOutputArea=masterArea.removeFromLeft(masterOutputWidth);
    masterOutputLabel.setBounds(masterOutputArea.removeFromTop(18));
    masterOutput.setBounds(masterOutputArea.removeFromTop(jmin(44,masterOutputArea.getHeight())).reduced(2,0));
    const int faderWidth=liveMasterFaderWidth(masterArea.getWidth());
    masterMute.setBounds(masterArea.removeFromRight(masterMuteWidth).reduced(3,1));
    auto output=masterArea.removeFromRight(faderWidth).reduced(6,2);
    auto outputStrip=output.removeFromTop(18);
    masterLabel.setBounds(outputStrip.removeFromLeft(jmin(112,outputStrip.getWidth())));
    masterMeter=outputStrip.reduced(2,4);
    master.setBounds(output);
    masterFx.setBounds(masterArea.reduced(3,1));
    if(optionsOverlay){optionsOverlay->setBounds(getLocalBounds());optionsOverlay->resized();}

}
void RackView::ClickLamp::timerCallback(){
    const bool enabled=view.engine.clickEnabled.load();
    const auto delta=(int32_t)(Time::getMillisecondCounter()-view.engine.clickFlash.load());
    const bool flash=enabled&&view.engine.running.load()&&delta>=0&&delta<view.engine.clickFlashDuration.load();
    const auto colour=Colour(flash?0xffe2bd63:0xff176c68);
    if(view.clickButton.findColour(TextButton::buttonOnColourId)!=colour)
        view.clickButton.setColour(TextButton::buttonOnColourId,colour);
    view.clickButton.setToggleState(enabled,dontSendNotification);
}
void RackView::timerCallback(){
    engine.maintenance();
    if(++midiRefreshTicks>=10||!midiInputsInitialised){midiRefreshTicks=0;refreshMidiInputs();}
    if(pendingSave!=File())completeSave();
    if(pendingRack)completeRecall();
    syncControls();
    if(showStats){
        auto* d=engine.devices.getCurrentAudioDevice();
        deviceStatus.setText(d&&engine.running?d->getTypeName()+" - "+String(engine.rate.load()/1000.0,1)+" kHz / "+String(engine.block.load()):"No audio device",dontSendNotification);
    }
    // Rack pointer changes occur solely on this message thread; flags are atomic.
    for(int i=0;i<slots;++i){
        auto& b=rows[(size_t)i].instrument;auto* p=engine.chainFor(i)[0].get();
        if(p){
            const auto singleLine=[](String value){return value.replaceCharacters("\r\n\t","   ").trim();};
            const auto title=singleLine(p->title());
            const auto status=singleLine(p->status());
            String patchName;
            const auto preset=p->programSummary(patchName);
            const auto label=title+"\n"+status+"\n"+preset+"\n"+patchName;
            if(b.getButtonText()!=label)b.setButtonText(label);
            b.setTooltip(label.trimEnd());
        }else{
            b.setButtonText("+ Instrument");
            b.setTooltip(String());
        }
        b.setColour(TextButton::buttonColourId,Colour(p?liveColour::instrument:liveColour::instrumentEmpty));
        b.setColour(TextButton::textColourOffId,p&&!p->usable()?Colour(liveColour::warning):Colours::white);
    }
    for(int i=0;i<=slots;++i){
        auto& b=pluginButton(i,1);
        int loaded=0;bool issue=false;String tip;
        for(int j=1;j<=effects;++j){
            if(auto* p=engine.chainFor(i)[j].get()){
                ++loaded;issue|=!p->usable();
                tip+=String(j)+". "+p->title()+" - "+p->status()+"\n";
            }else tip+=String(j)+". Empty\n";
        }
        const bool allBypassed=i==slots&&engine.masterFxBypass.load();
        b.setButtonText(String(i==slots?"Master FX ":"FX ")+String(loaded)+"/"+String(effects)
            +(allBypassed?"\nBYPASSED":(issue?"\nCHECK":"")));
        b.setTooltip((allBypassed?String("Master chain bypassed\n"):String())+tip.trimEnd());
        b.setColour(TextButton::buttonColourId,Colour(loaded?liveColour::fx:liveColour::fxEmpty));
        b.setColour(TextButton::textColourOffId,allBypassed||issue?Colour(liveColour::warning):Colours::white);
    }

    if(showCpuMeter)cpuMeter.update(engine.cpu.load(),engine.running.load());
    if(showStats){
        auto stats="Drop "+String((int)engine.dropouts.load())+" | DSP "+String((int)engine.workerMisses.load());
        activity.setText(stats,dontSendNotification);
        activity.setColour(Label::textColourId,engine.dropouts.load()?Colour(0xffffb86b):Colour(0xffb4c5d5));
    }
    if(optionsOverlay&&optionsOverlay->isVisible())optionsOverlay->refresh();
    operationStatus.setText(operationMessage,dontSendNotification);
    repaint();
}
void RackView::pluginMenu(int i,int j){
    auto* p=engine.chainFor(i)[j].get();
    if(!p){showBrowser(i,j);return;}
    PopupMenu m;m.addItem(1,"Open plug-in editor",p->usable());m.addItem(2,p->bypass?"Enable":"Bypass");
    m.addItem(3,"Replace / reload");m.addItem(4,"Remove");
    if(j>1)m.addItem(5,"Move effect left");if(j>0&&j<effects)m.addItem(6,"Move effect right");
    auto safe=Component::SafePointer<RackView>(this);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&pluginButton(i,j)).withMinimumWidth(230).withStandardItemHeight(50),[safe,i,j](int result){
        if(!safe)return;
        auto& e=safe->engine;auto* item=e.chainFor(i)[j].get();
        if(result==3){safe->showBrowser(i,j);return;}
        if(result==4){e.remove(i,j);return;}
        if(result==5||result==6){e.move(i,j,j+(result==5?-1:1));return;}
        if(item&&result==1)item->edit();
        if(item&&result==2)e.toggleBypass(i,j);
    });
}
void RackView::fxMenu(int lane){
    if(pendingRack||pendingSave!=File())return;
    PopupMenu menu;
    if(lane==slots){
        menu.addItem(1,engine.masterFxBypass.load()?"Enable master effects":"Bypass all master effects");
        menu.addSeparator();
    }
    std::array<String,effects+1> keys;
    for(int j=1;j<=effects;++j){
        auto* p=engine.chainFor(lane)[j].get();
        const int base=j*10;
        const auto prefix=String(j)+". ";
        if(!p){
            menu.addItem(base+3,prefix+"Add effect...");
            continue;
        }
        keys[(size_t)j]=p->instanceKey;
        PopupMenu actions;
        actions.addItem(base+1,"Open plug-in editor",p->usable());
        actions.addItem(base+2,p->bypass?"Enable":"Bypass");
        actions.addItem(base+3,"Replace / reload");
        actions.addItem(base+4,"Remove");
        if(j>1)actions.addItem(base+5,"Move effect left");
        if(j<effects)actions.addItem(base+6,"Move effect right");
        menu.addSubMenu(prefix+p->title()+" ("+p->status()+")",actions);
    }
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&pluginButton(lane,1)).withMinimumWidth(320).withStandardItemHeight(48),
        [safe,lane,keys](int result){
            if(!safe||result<=0||safe->pendingRack||safe->pendingSave!=File())return;
            auto& e=safe->engine;
            if(lane==slots&&result==1){e.masterFxBypass=!e.masterFxBypass.load();return;}
            const int j=result/10,action=result%10;
            if(j<1||j>effects)return;
            auto* p=e.chainFor(lane)[j].get();
            // Don't act on a replacement instrument/effect while its menu was open.
            if((p?p->instanceKey:String())!=keys[(size_t)j])return;
            if(action==3){safe->showBrowser(lane,j);return;}
            if(!p)return;
            if(action==1)p->edit();
            if(action==2)e.toggleBypass(lane,j);
            if(action==4)e.remove(lane,j);
            if(action==5&&j>1)e.move(lane,j,j-1);
            if(action==6&&j<effects)e.move(lane,j,j+1);
        });
}
// Virtual, continuous preset list. The IPC page size remains an internal
// transport detail: only visible, uncached pages are requested from the worker.
class RackView::PresetBrowser final:public Component,private ListBoxModel,private Timer {
public:
    PresetBrowser(RackView& rack,int laneIndex,const String& workerKey,int total,int initial)
        :owner(&rack),lane(laneIndex),key(workerKey),count(rowCount(total)),current(initial){
        addAndMakeVisible(list);list.setRowHeight(rowHeight);
        list.setMultipleSelectionEnabled(false);
        list.setRowSelectedOnMouseDown(false);
        list.setColour(ListBox::backgroundColourId,Colour(0xff171827));
        if(auto* view=list.getViewport()){
            view->setScrollOnDragMode(Viewport::ScrollOnDragMode::all);
            view->setScrollBarThickness(26);
        }
        addAndMakeVisible(info);info.setColour(Label::textColourId,Colours::white);
        info.setFont(Font(15.f));
        addAndMakeVisible(load);load.setColour(TextButton::buttonColourId,Colour(liveColour::step));
        load.setEnabled(false);load.onClick=[this]{select(list.getSelectedRow());};
        addAndMakeVisible(cancel);cancel.onClick=[this]{close();};
        setSize(560,550);list.updateContent();
        if(count>0)list.selectRow(jlimit(0,count-1,current));
        startTimer(80);
    }
    ~PresetBrowser() override{stopTimer();list.setModel(nullptr);}
    void resized() override{
        auto area=getLocalBounds().reduced(12);
        info.setBounds(area.removeFromTop(28));
        auto buttons=area.removeFromBottom(54);
        cancel.setBounds(buttons.removeFromRight(110).reduced(3));
        load.setBounds(buttons.reduced(3));
        list.setBounds(area.reduced(0,5));
    }
private:
    static constexpr int rowHeight=48;
    static int rowCount(int total){
        // JUCE's scroll coordinates use int pixels. Do not impose a UI page
        // limit; only guard against integer overflow on malformed reports.
        return jlimit(0,std::numeric_limits<int>::max()/rowHeight,total);
    }
    Component::SafePointer<RackView> owner;
    const int lane;
    const String key;
    int count=0,current=-1,requested=-1;
    bool discardPage=false;
    std::map<int,StringArray> cache;
    ListBox list{"Instrument patches",this};
    Label info;
    TextButton load{"LOAD PATCH"},cancel{"CLOSE"};

    int getNumRows() override{return count;}
    Bridge* instrument() const{
        auto* rack=owner.getComponent();
        if(!rack||rack->pendingRack||rack->pendingSave!=File())return nullptr;
        auto* p=rack->engine.rack[(size_t)lane].chain[0].get();
        return p&&p->instanceKey==key&&p->usable()?p:nullptr;
    }
    bool hasName(int index) const{
        if(index<0||index>=count)return false;
        const auto start=programPageStart(count,index);
        const auto it=cache.find(start);
        return it!=cache.end()&&index-start<it->second.size();
    }
    String displayName(int index) const{
        if(!hasName(index))return "Reading name...";
        const auto start=programPageStart(count,index);
        const auto& page=cache.find(start)->second;
        const auto name=page[index-start];
        return name.isNotEmpty()?name:"Program "+String(index+1);
    }
    void paintListBoxItem(int row,Graphics& g,int w,int h,bool selected) override{
        if(row<0||row>=count)return;
        g.fillAll(selected?Colour(0xff6242a5):Colour(row%2?0xff202237:0xff272a40));
        if(row==current){
            g.setColour(Colour(liveColour::accent));g.fillRect(0,0,5,h);
        }
        g.setFont(Font(16.f,Font::bold));g.setColour(Colour(0xffc9c8e2));
        g.drawFittedText(String(row+1),12,0,55,h,Justification::centredLeft,1);
        g.setFont(Font(18.f));g.setColour(hasName(row)?Colours::white:Colour(0xffb4b6ca));
        const int suffix=row==current?76:0;
        g.drawFittedText(displayName(row),70,0,jmax(1,w-82-suffix),h,Justification::centredLeft,1);
        if(row==current){
            g.setFont(Font(12.f,Font::bold));g.setColour(Colour(liveColour::accent));
            g.drawFittedText("CURRENT",w-76,0,70,h,Justification::centred,1);
        }
    }
    void listBoxItemDoubleClicked(int row,const MouseEvent&) override{select(row);}
    void returnKeyPressed(int row) override{select(row);}
    void close(){
        stopTimer();
        if(auto* window=findParentComponentOfClass<DialogWindow>())window->exitModalState(0);
    }
    void select(int index){
        auto* rack=owner.getComponent();
        auto* p=instrument();
        if(!rack||!p||!hasName(index))return;
        {
            const ScopedTryLock lock(rack->engine.mutex);
            if(!lock.isLocked()||!p->queueProgramSelection(index)){
                info.setText("Patch operation busy - try again",dontSendNotification);
                return;
            }
        }
        close();
    }
    void timerCallback() override{
        if(!isShowing())return;
        auto* rack=owner.getComponent();
        auto* p=instrument();
        if(!rack||!p||p->programCount()<=1){close();return;}
        const int total=rowCount(p->programCount());
        if(total!=count){
            count=total;cache.clear();discardPage=requested>=0;list.updateContent();
        }
        const int now=p->programIndex();
        if(current!=now){current=now;list.repaint();}
        if(requested>=0){
            const int state=p->programNamesStatus();
            if(state==0){load.setEnabled(false);return;}
            StringArray names;int start=0;
            if(!discardPage&&state>0&&p->readProgramNames(start,names)&&start==requested&&start<count){
                while(names.size()<programPageLength(count,start))names.add(String());
                cache[start]=std::move(names);
            }else if(!discardPage&&requested<count){
                // The native list still exists; show a numbered fallback if
                // this particular name request fails.
                StringArray fallback;
                for(int i=0;i<programPageLength(count,requested);++i)fallback.add(String());
                cache[requested]=std::move(fallback);
            }
            requested=-1;discardPage=false;list.repaint();
        }
        const int selected=list.getSelectedRow();
        load.setEnabled(hasName(selected)&&!p->programsPending());
        info.setText(String(count)+" patches  |  Drag or scroll to browse",dontSendNotification);
        if(p->programsPending())return;
        auto* view=list.getViewport();
        if(!view||count<=0)return;
        const int first=jlimit(0,count-1,view->getViewPositionY()/rowHeight);
        const int last=jmin(count-1,first+view->getHeight()/rowHeight+1);
        int missing=missingVisibleProgramPage(count,first,last,[this](int page){return cache.find(page)!=cache.end();});
        if(missing<0&&selected>=0&&!hasName(selected))
            missing=programPageStart(count,selected);
        if(missing<0)return;
        const ScopedTryLock lock(rack->engine.mutex);
        if(lock.isLocked()&&p->requestProgramNames(missing)){
            requested=missing;
            load.setEnabled(false);
            info.setText("Reading patch names...",dontSendNotification);
        }
    }
};
void RackView::showPresetBrowser(int lane){
    if(presetBrowser.getComponent()!=nullptr||pendingRack||pendingSave!=File()||lane<0||lane>=slots)return;
    auto* p=engine.rack[(size_t)lane].chain[0].get();
    if(!p||!p->usable()||p->programCount()<=1){
        operationMessage="This instrument does not expose a selectable native patch list.";return;
    }
    auto* browser=new PresetBrowser(*this,lane,p->instanceKey,p->programCount(),p->programIndex());
    presetBrowser=browser;
    DialogWindow::LaunchOptions options;
    options.content.setOwned(browser);
    options.dialogTitle=p->title()+" - Patches";
    options.dialogBackgroundColour=Colour(liveColour::header);
    options.escapeKeyTriggersCloseButton=true;options.useNativeTitleBar=true;
    options.resizable=true;options.componentToCentreAround=this;
    options.launchAsync();
}
void RackView::browse(int i,int j){
    if(chooser)return;
    auto common=SystemStats::getEnvironmentVariable("CommonProgramFiles",{});
    auto folder=common.isNotEmpty()?File(common).getChildFile("VST3"):File::getSpecialLocation(File::userHomeDirectory);
    chooser=std::make_unique<FileChooser>(j?"Select an effect plug-in":"Select an instrument plug-in",folder,"*.vst3;*.dll",false);
    auto safe=Component::SafePointer<RackView>(this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectDirectories,[safe,i,j](const FileChooser& c){
        if(!safe)return;
        auto f=c.getResult();
        MessageManager::callAsync([safe,i,j,f]{
            if(!safe)return;
            safe->chooser.reset();
            if(f.exists())safe->chooseArchitecture(i,j,f);
        });
    });
}
void RackView::chooseArchitecture(int i,int j,File f){
    if(!f.hasFileExtension("vst3;dll")){
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Select a plug-in","Select a .vst3 file or bundle, or a VST2 .dll.");return;
    }
#if !JUCE_PLUGINHOST_VST
    if(f.hasFileExtension("dll")){AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"VST2 unavailable","VST2 hosting is disabled in this build. Rebuild with ENABLE_VST2=ON (the clean-room SDK is bundled) to load .dll plug-ins.");return;}
#endif
    const auto architectures=pluginArchitectures(f);
    auto matches=[&](Bits b){return canHostPlugin(hostBits(),b)
        &&(architectures.empty()||std::find(architectures.begin(),architectures.end(),b)!=architectures.end());};
    if(!matches(Bits::x86)&&!matches(Bits::x64)){
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Unsupported plug-in architecture",
            "The 32-bit TouchRack host supports 32-bit plug-ins only. Use TouchRack x64 for 64-bit plug-ins.");
        return;
    }
    auto safe=Component::SafePointer<RackView>(this);
    PopupMenu m;
    if(canHostPlugin(hostBits(),Bits::x64))m.addItem(1,"64-bit",matches(Bits::x64));
    m.addItem(2,"32-bit",matches(Bits::x86));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&pluginButton(i,j)).withMinimumWidth(240).withStandardItemHeight(50),[safe,i,j,f](int result){
        if(safe&&result)safe->engine.load(i,j,f,result==1?Bits::x64:Bits::x86);
    });
}
void RackView::applyStatVisibility(){
    deviceStatus.setVisible(showStats);activity.setVisible(showStats);
    cpuMeter.setVisible(showCpuMeter);
    if(getWidth()>0)resized();
    repaint();
}
void RackView::saveUiPreferences(){
    XmlElement xml("TouchRackUI");xml.setAttribute("showStats",showStats);
    xml.setAttribute("showCpuMeter",showCpuMeter);
    xml.setAttribute("roundTapTempo",roundTapTempo);
    TemporaryFile tmp(appFolder().getChildFile("ui.xml"));
    if(!xml.writeTo(tmp.getFile())||!tmp.overwriteTargetFileWithTemporary())
        operationMessage="Could not save UI preferences.";
}
void RackView::showOptions(){
    if(!optionsOverlay)return;
    if(optionsOverlay->isVisible()){closeOptions();return;}
    optionsOverlay->refresh();
    optionsOverlay->setBounds(getLocalBounds());optionsOverlay->resized();
    optionsOverlay->setVisible(true);optionsOverlay->toFront(false);
    // Let the anchor receive a second tap instead of consuming it as
    // a modal dismissal; the exact same onClick closes the dropdown.
    optionsButton.toFront(false);
    optionsOverlay->grabKeyboardFocus();
}
void RackView::closeOptions(){
    if(optionsOverlay&&optionsOverlay->isVisible()){
        optionsOverlay->setVisible(false);
        if(optionsButton.isShowing())optionsButton.grabKeyboardFocus();
    }
}
void RackView::handleOptionsChoice(int result){
    if(result==1){
        if(!pendingRack&&pendingSave==File())showSettings();
    }else if(result==2){
        if(onToggleFullScreen)onToggleFullScreen();
    }else if(result==3){
        showStats=!showStats;applyStatVisibility();saveUiPreferences();
    }else if(result==4){
        showCpuMeter=!showCpuMeter;applyStatVisibility();saveUiPreferences();
    }else if(result==5){
        engine.dropouts=0;engine.workerMisses=0;
    }else if(result==6){
        roundTapTempo=!roundTapTempo;lastTap=0;saveUiPreferences();
    }else if(result==7){
        showScanPaths();
    }else if(result==8){
        if(!pendingRack&&pendingSave==File())learnMenu();
    }else if(result==9){
        showClickSettings();
    }
}
class RackView::ClickSettingsView final:public Component {
public:
    explicit ClickSettingsView(RackView& view):owner(&view){
        const auto settings=view.engine.getClickSettings();
        auto setupLabel=[this](Label& l,const String& text){
            l.setText(text,dontSendNotification);l.setFont(Font(15.f));addAndMakeVisible(l);
        };
        setupLabel(meterLabel,"Time signature");setupLabel(divisionLabel,"Beat division");
        setupLabel(panLabel,"Stereo balance");setupLabel(outputLabel,"Audio output");
        setupLabel(info,"Click level is on the main header. Output is independent of the master fader.");
        info.setFont(Font(13.f));info.setColour(Label::textColourId,Colour(0xffb4c5d5));
        auto setupBox=[this](ComboBox& box){addAndMakeVisible(box);};
        setupBox(numerator);setupBox(denominator);setupBox(division);setupBox(output);
        for(int i=1;i<=32;++i)numerator.addItem(String(i),i);
        for(int d:clickDivisions){
            denominator.addItem(String(d),d);
            division.addItem(noteName(d),d);
        }
        numerator.setSelectedId(settings.meter.numerator,dontSendNotification);
        denominator.setSelectedId(settings.meter.denominator,dontSendNotification);
        division.setSelectedId(settings.meter.division,dontSendNotification);
        auto updateMeter=[this]{
            if(owner){owner->engine.setClickMeter({numerator.getSelectedId(),denominator.getSelectedId(),division.getSelectedId()});owner->engine.saveClickPreferences();}
        };
        numerator.onChange=updateMeter;denominator.onChange=updateMeter;division.onChange=updateMeter;
        addAndMakeVisible(pan);pan.setSliderStyle(Slider::LinearHorizontal);
        pan.setTextBoxStyle(Slider::TextBoxRight,false,82,30);pan.setRange(-100,100,1);
        pan.textFromValueFunction=[](double value){return value==0?String("Centre"):String(value<0?"L ":"R ")+String((int)std::abs(value));};
        pan.valueFromTextFunction=[](const String& text){
            auto value=text.retainCharacters("0123456789-").getDoubleValue();
            return text.startsWithIgnoreCase("L")?-std::abs(value):value;
        };
        pan.setDoubleClickReturnValue(true,0);pan.setValue(view.engine.clickPan.load()*100.);
        pan.onValueChange=[this]{if(owner)owner->engine.clickPan=(float)(pan.getValue()/100.);};
        pan.onDragEnd=[this]{if(owner)owner->engine.saveClickPreferences();};
        rebuildOutputs();
        output.onChange=[this]{
            const int i=output.getSelectedId()-1;
            if(owner&&i>=0&&i<(int)routes.size()){
                owner->engine.setClickOutput(routes[(size_t)i]);owner->engine.saveClickPreferences();
            }
        };
        setupLabel(soundHeading,"Click sounds (WAV, mono or stereo, up to 5 seconds)");
        soundHeading.setFont(Font(16.f,Font::bold));
        for(int i=0;i<clickSounds;++i){
            auto& row=sounds[(size_t)i];
            setupLabel(row.name,i==0?String("Downbeat"):noteName(clickDivisions[(size_t)(i-1)]));
            setupLabel(row.path,"Default click");row.path.setFont(Font(13.f));
            addAndMakeVisible(row.browse);addAndMakeVisible(row.clear);
            row.browse.onClick=[this,i]{chooseSound(i);};
            row.clear.onClick=[this,i]{
                if(owner&&owner->engine.setClickSound(i,File())){
                    owner->engine.saveClickPreferences();refreshSounds();
                }
            };
        }
        refreshSounds();setSize(650,510);
    }
    ~ClickSettingsView() override{if(owner)owner->engine.saveClickPreferences();}
    void resized() override{
        auto a=getLocalBounds().reduced(14);
        auto row=[&](Label& l,Component& c){auto r=a.removeFromTop(35);l.setBounds(r.removeFromLeft(150));c.setBounds(r.reduced(2,2));};
        auto meter=a.removeFromTop(35);meterLabel.setBounds(meter.removeFromLeft(150));
        numerator.setBounds(meter.removeFromLeft(110).reduced(2));denominator.setBounds(meter.removeFromLeft(110).reduced(2));
        row(divisionLabel,division);row(panLabel,pan);row(outputLabel,output);
        info.setBounds(a.removeFromTop(32));
        soundHeading.setBounds(a.removeFromTop(31));
        for(auto& sound:sounds){
            auto r=a.removeFromTop(38);sound.name.setBounds(r.removeFromLeft(115));
            sound.clear.setBounds(r.removeFromRight(77).reduced(2));
            sound.browse.setBounds(r.removeFromRight(83).reduced(2));
            sound.path.setBounds(r.reduced(4,0));
        }
    }
    void paint(Graphics& g) override{g.fillAll(Colour(liveColour::header));}
private:
    Component::SafePointer<RackView> owner;
    Label meterLabel,divisionLabel,panLabel,outputLabel,info,soundHeading;
    ComboBox numerator,denominator,division,output;
    Slider pan;
    struct SoundRow {Label name,path;TextButton browse{"Browse..."},clear{"Default"};};
    std::array<SoundRow,clickSounds> sounds;
    std::vector<OutputRoute> routes;
    std::unique_ptr<FileChooser> fileChooser;
    static String noteName(int d){
        switch(d){case 1:return "Whole note";case 2:return "Half note";case 4:return "Quarter note";case 8:return "Eighth note";case 16:return "Sixteenth note";default:return "32nd note";}
    }
    void rebuildOutputs(){
        if(!owner)return;
        const auto layout=owner->engine.getOutputLayout();
        const auto saved=owner->engine.getClickSettings().output;
        routes.clear();output.clear(dontSendNotification);
        routes.push_back({});output.addItem("Follow master output",1);
        int selected=saved.first==masterOutputRoute?1:0;
        for(int c:layout.active){
            if(stereoPairIndex(layout.active,c)<0)continue;
            routes.push_back({c,layout.deviceType,layout.deviceName});
            const int id=(int)routes.size();
            String name="Out "+String(c+1)+" / "+String(c+2);
            if(c+1<layout.names.size())name+=" - "+layout.names[c]+" / "+layout.names[c+1];
            if(c==layout.masterFirst)name+=" (master pair)";
            output.addItem(name,id);
            if(saved.first==c&&layout.sameDevice(saved))selected=id;
        }
        if(!selected){
            routes.push_back(saved);selected=(int)routes.size();
            output.addItem("Unavailable: "+saved.deviceName+" / "+String(saved.first+1)+"-"+String(saved.first+2),selected);
        }
        output.setSelectedId(selected,dontSendNotification);
    }
    void refreshSounds(){
        if(!owner)return;
        const auto config=owner->engine.getClickSettings();
        for(int i=0;i<clickSounds;++i){
            const auto path=config.paths[(size_t)i];
            auto& row=sounds[(size_t)i];
            row.path.setText(path.isEmpty()?"Default click":File(path).getFileName()+(config.loaded[(size_t)i]?"":" (unavailable; using default)"),dontSendNotification);
            row.path.setTooltip(path);row.clear.setEnabled(path.isNotEmpty());
        }
    }
    void chooseSound(int index){
        if(!owner||fileChooser)return;
        fileChooser=std::make_unique<FileChooser>("Choose metronome WAV",File(),"*.wav");
        auto safe=Component::SafePointer<ClickSettingsView>(this);
        fileChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe,index](const FileChooser& chooser){
            if(!safe)return;
            auto file=chooser.getResult();safe->fileChooser.reset();
            if(file==File()||!safe->owner)return;
            if(!safe->owner->engine.setClickSound(index,file)){
                AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"WAV not loaded","Choose a readable mono or stereo WAV, 8–192 kHz, no longer than 5 seconds. The previous sound was retained.");
                return;
            }
            safe->owner->engine.saveClickPreferences();safe->refreshSounds();
        });
    }
};
void RackView::showClickSettings(){
    if(auto* page=clickSettingsView.getComponent()){
        if(auto* window=page->findParentComponentOfClass<DialogWindow>())window->toFront(true);
        return;
    }
    DialogWindow::LaunchOptions options;
    auto* page=new ClickSettingsView(*this);clickSettingsView=page;
    options.content.setOwned(page);options.dialogTitle="Metronome Settings";
    options.dialogBackgroundColour=Colour(liveColour::header);options.escapeKeyTriggersCloseButton=true;
    options.useNativeTitleBar=true;options.resizable=false;options.componentToCentreAround=this;options.launchAsync();
}
void RackView::showSettings(){
    DialogWindow::LaunchOptions options;
    auto* selector=new AudioDeviceSelectorComponent(engine.devices,0,0,2,512,true,false,true,false);
    selector->setSize(650,520);options.content.setOwned(selector);options.dialogTitle="Audio and MIDI";
    options.dialogBackgroundColour=Colour(liveColour::header);options.escapeKeyTriggersCloseButton=true;options.useNativeTitleBar=true;
    options.resizable=true;options.componentToCentreAround=this;options.launchAsync();
}

void RackView::showScanPaths(){
    DialogWindow::LaunchOptions options;
    options.content.setOwned(new ScanPathsEditor(catalog));
    options.dialogTitle="Plug-in Scan Paths";
    options.dialogBackgroundColour=Colour(liveColour::header);
    options.escapeKeyTriggersCloseButton=true;options.useNativeTitleBar=true;
    options.resizable=true;options.componentToCentreAround=this;options.launchAsync();
}
void RackView::showBrowser(int i,int j){
    auto safe=Component::SafePointer<RackView>(this);
    auto* browser=new Browser(catalog,j==0,
        [safe,i,j](CatalogEntry e){if(safe)safe->engine.load(i,j,e.file,e.bits,e.description.createIdentifierString());},
        [safe,i,j]{if(safe)safe->browse(i,j);});
    DialogWindow::LaunchOptions options;options.content.setOwned(browser);options.dialogTitle=i==slots?"Choose master effect":(j?"Choose effect":"Choose instrument");
    options.dialogBackgroundColour=Colour(liveColour::header);options.escapeKeyTriggersCloseButton=true;options.useNativeTitleBar=true;
    options.resizable=true;options.componentToCentreAround=this;options.launchAsync();
}
File RackView::presetFile(int i){return appFolder().getChildFile("preset-"+String(i+1)+".trrack");}
void RackView::updateTempoEntry(double value){
    const auto text=String(value,3).trimCharactersAtEnd("0").trimCharactersAtEnd(".");
    if(tempoValue.getText()!=text)tempoValue.setText(text,false);
}
void RackView::commitTempoEntry(){
    if(tempoEntryDirty&&!engine.externalClock.load()&&!pendingRack&&pendingSave==File()){
        double value=0;
        if(parseTempo(tempoValue.getText().toStdString(),value)){
            engine.bpm=(float)value;
            tempo.setValue(value,dontSendNotification);
        }
    }
    tempoEntryDirty=false;
    updateTempoEntry(engine.externalClock.load()?engine.actualBpm.load():engine.bpm.load());
}
void RackView::refreshMidiInputs(){
    auto available=MidiInput::getAvailableDevices();
    StringArray enabled;
    for(const auto& device:available)
        if(engine.devices.isMidiInputDeviceEnabled(device.identifier))enabled.add(device.identifier);
    // A disappearing or disabled port may never deliver its held-note releases.
    // Clear only affected lanes (and the master MIDI stream), retaining routes.
    if(midiInputsInitialised)for(const auto& id:enabledMidiInputs)
        if(!enabled.contains(id))engine.releaseMidiDevice(id);
    midiInputs=std::move(available);
    enabledMidiInputs=std::move(enabled);
    midiInputsInitialised=true;
}
void RackView::updateMidiRouteButton(int i){
    auto& button=rows[(size_t)i].channel;
    const auto& route=engine.rack[(size_t)i].route;
    const bool all=route.identifier.isEmpty();
    const bool offline=!all&&!enabledMidiInputs.contains(route.identifier);
    String deviceName=all?String("All inputs"):route.name;
    if(!all)for(const auto& d:midiInputs)if(d.identifier==route.identifier){deviceName=d.name;break;}
    deviceName=deviceName.replaceCharacters("\r\n\t","   ").trim();
    if(deviceName.isEmpty())deviceName="MIDI input";
    const String channel=route.channel==0?String("Omni"):"Ch "+String(route.channel);
    const String line2=(offline?String("! "):String())+channel;
    const auto label=deviceName+"\n"+line2;
    if(button.getButtonText()!=label)button.setButtonText(label);
    button.setColour(TextButton::textColourOffId,offline?Colour(liveColour::warning):Colours::white);
    auto tip=(all?String("All enabled MIDI inputs"):deviceName+" ["+route.identifier+"]")
        +" - "+(route.channel==0?String("all channels"):"Channel "+String(route.channel));
    if(offline)tip+=" (disconnected or disabled; no MIDI until this input is available)";
    button.setTooltip(tip);
}
void RackView::showMidiRouteMenu(int i){
    if(i<0||i>=slots||pendingRack||pendingSave!=File())return;
    refreshMidiInputs();updateMidiRouteButton(i);
    const auto current=engine.rack[(size_t)i].route;
    struct Choice {String id,name;int channel;};
    std::vector<Choice> choices;
    PopupMenu menu;
    auto addChoice=[&](PopupMenu& target,const String& title,const String& id,const String& name,int channel,bool enabled=true){
        choices.push_back({id,name,channel});
        target.addItem((int)choices.size(),title,enabled,current.identifier==id&&current.channel==channel);
    };
    addChoice(menu,"Omni - all inputs, all channels",{}, {},0);
    PopupMenu allInputs;
    for(int ch=1;ch<=16;++ch)addChoice(allInputs,"Channel "+String(ch),{}, {},ch);
    menu.addSubMenu("All controllers",allInputs,true,Image(),current.identifier.isEmpty()&&current.channel!=0);
    menu.addSeparator();
    if(midiInputs.isEmpty())menu.addSectionHeader("No MIDI input ports connected");
    for(int index=0;index<midiInputs.size();++index){
        const auto& d=midiInputs.getReference(index);
        auto name=d.name.replaceCharacters("\r\n\t","   ").trim();
        if(name.isEmpty())name="MIDI input";
        int sameName=0;
        for(const auto& other:midiInputs)if(other.name==d.name)++sameName;
        if(sameName>1)name+=" (port "+String(index+1)+")";
        if(!enabledMidiInputs.contains(d.identifier)){
            addChoice(menu,name+" (disabled)",d.identifier,name,0,false);
            continue;
        }
        PopupMenu channels;
        addChoice(channels,"Omni - all channels",d.identifier,name,0);
        for(int ch=1;ch<=16;++ch)addChoice(channels,"Channel "+String(ch),d.identifier,name,ch);
        menu.addSubMenu(name,channels,true,Image(),current.identifier==d.identifier);
    }
    if(current.identifier.isNotEmpty()&&!enabledMidiInputs.contains(current.identifier)){
        menu.addSeparator();
        menu.addSectionHeader("Saved input unavailable - assignment retained");
    }
    if(enabledMidiInputs.size()<midiInputs.size()){
        menu.addSeparator();
        menu.addSectionHeader("Enable inputs in Options > Audio / MIDI");
    }
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&rows[(size_t)i].channel)
        .withMinimumWidth(290).withStandardItemHeight(42),
        [safe,i,choices=std::move(choices)](int result){
            if(!safe||result<1||result>(int)choices.size()||safe->pendingRack||safe->pendingSave!=File())return;
            const auto& choice=choices[(size_t)result-1];
            safe->engine.setMidiRoute(i,safe->engine.makeMidiRoute(choice.id,choice.name,choice.channel));
            safe->updateMidiRouteButton(i);
        });
}
static String stereoPairLabel(int first){
    return String(first+1)+"-"+String(first+2);
}
void RackView::updateOutputRouteButton(int i,const OutputLayout& layout){
    auto& button=rows[(size_t)i].output;
    const auto& route=engine.rack[(size_t)i].output;
    const bool routesToMaster=route.first==masterOutputRoute;
    const bool available=layout.indexFor(route)>=0;
    const auto title=routesToMaster?String("Master"):stereoPairLabel(route.first);
    const bool reserved=layout.reserved(route);
    const auto label=available?title:title+(reserved?"\nReserved":"\nOffline");
    const auto color=Colour(available?(routesToMaster?liveColour::picker:0xff34638b):0xff71444c);
    if(button.getButtonText()!=label)button.setButtonText(label);
    if(button.findColour(TextButton::buttonColourId)!=color)button.setColour(TextButton::buttonColourId,color);
    String tip=routesToMaster?String("Route through Master FX and master volume"):
        "Direct stereo "+title+" ("+route.deviceName+") - bypass Master FX and master volume";
    if(reserved)tip+=" - reserved for Master; this lane is silent until rerouted";
    else if(!available)tip+=" - stereo pair unavailable; lane will not be redirected";
    button.setTooltip(tip);
}
void RackView::updateMasterOutputButton(const OutputLayout& layout){
    const auto& selection=layout.masterSelection;
    const bool automatic=selection.first==masterOutputRoute;
    const bool available=layout.masterFirst>=0;
    String label,tip;
    if(automatic){
        label=String("Auto\n")+(available?stereoPairLabel(layout.masterFirst):String("Offline"));
        tip=available?"Automatic master stereo output "+stereoPairLabel(layout.masterFirst):
            String("Automatic master output - no complete stereo pair enabled");
    }else{
        label=stereoPairLabel(selection.first)+(available?String():String("\nOffline"));
        tip="Master stereo "+stereoPairLabel(selection.first)+" ("+selection.deviceName+")";
        if(!available)tip+=" - saved output unavailable; no fallback";
    }
    if(masterOutput.getButtonText()!=label)masterOutput.setButtonText(label);
    const auto color=Colour(available?liveColour::picker:0xff71444c);
    if(masterOutput.findColour(TextButton::buttonColourId)!=color)
        masterOutput.setColour(TextButton::buttonColourId,color);
    masterOutput.setTooltip(tip);
}
void RackView::showMasterOutputMenu(){
    if(pendingRack||pendingSave!=File())return;
    const auto layout=engine.getOutputLayout();
    const auto current=layout.masterSelection;
    auto occupied=[this,&layout](int first){
        for(const auto& lane:engine.rack)if(layout.directUsesPair(lane.output,first))return true;
        return false;
    };
    PopupMenu menu;
    std::vector<OutputRoute> choices;
    choices.push_back({});
    const int automatic=firstStereoPair(layout.active);
    const bool autoUsed=occupied(automatic);
    String autoLabel="Automatic (first enabled stereo pair";
    if(automatic>=0)autoLabel+=": "+stereoPairLabel(automatic);
    autoLabel+=")";
    if(autoUsed)autoLabel+=" - used by instrument lane";
    menu.addItem(1,autoLabel,!autoUsed,current.first==masterOutputRoute);
    menu.addSeparator();
    menu.addSectionHeader("Master stereo output");
    for(int first:layout.active){
        if(stereoPairIndex(layout.active,first)<0)continue;
        String title="Output "+stereoPairLabel(first);
        const auto left=layout.names[first],right=layout.names[first+1];
        if(left.isNotEmpty()&&right.isNotEmpty())title+=" - "+left+" / "+right;
        const bool used=occupied(first);
        if(used)title+=" (used by instrument lane)";
        choices.push_back({first,layout.deviceType,layout.deviceName});
        menu.addItem((int)choices.size(),title,!used,current.first==first&&layout.sameDevice(current));
    }
    if(choices.size()==1)menu.addSectionHeader("No complete stereo output pairs enabled");
    if(current.first!=masterOutputRoute&&layout.masterFirst<0)
        menu.addSectionHeader("Saved master output unavailable - assignment retained");
    menu.addSeparator();
    menu.addSectionHeader("Reroute direct lanes to free a pair for Master");
    menu.addSectionHeader("Enable output pairs in Options > Audio / MIDI");
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&masterOutput)
        .withMinimumWidth(340).withStandardItemHeight(48),
        [safe,choices=std::move(choices)](int result){
            if(!safe||result<1||result>(int)choices.size()||safe->pendingRack||safe->pendingSave!=File())return;
            if(!safe->engine.setMasterOutputRoute(choices[(size_t)result-1]))
                safe->operationMessage="Master output unavailable or assigned to an instrument lane.";
            safe->syncControls();
        });
}
void RackView::showOutputRouteMenu(int i){
    if(i<0||i>=slots||pendingRack||pendingSave!=File())return;
    const auto layout=engine.getOutputLayout();
    const auto current=engine.rack[(size_t)i].output;
    std::vector<OutputRoute> choices;
    choices.push_back({});
    PopupMenu menu;
    menu.addItem(1,layout.masterFirst>=0?"Master (out "+stereoPairLabel(layout.masterFirst)+")":String("Master (no stereo pair enabled)"),
        true,current.first==masterOutputRoute);
    menu.addSeparator();
    menu.addSectionHeader("Direct stereo outputs");
    for(int first:layout.active){
        if(stereoPairIndex(layout.active,first)<0)continue;
        auto title="Output "+stereoPairLabel(first);
        const auto left=layout.names[first],right=layout.names[first+1];
        if(left.isNotEmpty()&&right.isNotEmpty())title+=" - "+left+" / "+right;
        if(first==layout.masterFirst){
            menu.addItem(1000000,title+" (reserved for Master)",false);
            continue;
        }
        choices.push_back({first,layout.deviceType,layout.deviceName});
        menu.addItem((int)choices.size(),title,true,current.first==first&&
            current.deviceType==layout.deviceType&&current.deviceName==layout.deviceName);
    }
    if(choices.size()==1)menu.addSectionHeader("No other stereo output pairs enabled");
    if(layout.reserved(current))
        menu.addSectionHeader("Saved output reserved for Master - choose a new route");
    else if(current.first!=masterOutputRoute&&layout.indexFor(current)<0)
        menu.addSectionHeader("Saved output unavailable - assignment retained");
    menu.addSeparator();
    menu.addSectionHeader("Enable output pairs in Options > Audio / MIDI");
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&rows[(size_t)i].output)
        .withMinimumWidth(310).withStandardItemHeight(48),
        [safe,i,choices=std::move(choices)](int result){
            if(!safe||result<1||result>(int)choices.size()||safe->pendingRack||safe->pendingSave!=File())return;
            if(!safe->engine.setOutputRoute(i,choices[(size_t)result-1]))
                safe->operationMessage="Selected stereo output is unavailable or reserved for Master.";
            safe->updateOutputRouteButton(i,safe->engine.getOutputLayout());
        });
}
void RackView::syncControls(){
    auto external=engine.externalClock.load();
    if(!master.isMouseButtonDown())master.setValue(engine.master.load(),dontSendNotification);
    if(tempo.getMinimum()!=(external?20.:minTempo))tempo.setRange(external?20.:minTempo,external?400.:maxTempo,1.0);
    const float displayedTempo=external?engine.actualBpm.load():engine.bpm.load();
    if(!tempo.isMouseButtonDown())tempo.setValue(displayedTempo,dontSendNotification);
    if(!tempoValue.hasKeyboardFocus(true))updateTempoEntry(displayedTempo);
    const bool busy=pendingRack||pendingSave!=File();
    play.setEnabled(!external&&!busy);stop.setEnabled(!external&&!busy);tap.setEnabled(!external&&!busy);tempo.setEnabled(!external&&!busy);tempoValue.setEnabled(!external&&!busy);
    sync.setButtonText(external?(engine.clockLocked.load()?"MIDI: locked":"MIDI: waiting"):"Sync: internal");
    play.setToggleState(engine.actualPlaying.load(),dontSendNotification);
    const auto outputLayout=engine.getOutputLayout();
    updateMasterOutputButton(outputLayout);
    for(int i=0;i<slots;++i){
        auto& row=rows[i];auto& lane=engine.rack[i];
        if(!row.gain.isMouseButtonDown())row.gain.setValue(lane.gain.load(),dontSendNotification);
        if(!row.pan.isMouseButtonDown())row.pan.setValue(lane.pan.load(),dontSendNotification);
        const int pan=(int)std::lround(row.pan.getValue()*100.);
        row.panLabel.setText(pan==0?"PAN C":String(pan<0?"L ":"R ")+String(std::abs(pan)),dontSendNotification);
        row.gainLabel.setText("Level "+String((int)std::lround(row.gain.getValue()*100.0))+"%",dontSendNotification);
        row.mute.setToggleState(lane.mute.load(),dontSendNotification);row.solo.setToggleState(lane.solo.load(),dontSendNotification);
        row.mute.setButtonText(lane.mute.load()?"MUTED":"MUTE");
        updateMidiRouteButton(i);
        updateOutputRouteButton(i,outputLayout);
        auto* instrument=lane.chain[0].get();
        const bool patchReady=!busy&&instrument&&instrument->usable()&&instrument->programCount()>1;
        const bool browserOpen=presetBrowser.getComponent()!=nullptr;
        const bool querying=patchReady&&instrument->programsPending()&&browserOpen;
        row.patchPrev.setEnabled(patchReady&&!querying);row.patchNext.setEnabled(patchReady&&!querying);
        row.patchPicker.setEnabled(patchReady&&!instrument->programsPending()&&!browserOpen);
        row.patchPicker.setButtonText("Patches");
        row.patchPicker.setTooltip(patchReady?"Choose native patch by name":"No host-accessible patch list");
        String tip=patchReady?" - "+String(instrument->programCount())+" host programs":" - No host-accessible patch list";
        row.patchPrev.setTooltip("Previous native patch"+tip);
        row.patchNext.setTooltip("Next native patch"+tip);
    }
    int learned=engine.lastLearned.exchange(-1);
    if(learned>=0)operationMessage="Mapped "+targetName(learned);

    for(int i=0;i<(int)presets.size();++i){
        auto& b=presets[(size_t)i];
        const bool saved=presetFile(i).existsAsFile();
        b.setButtonText(String(i+1)+(saved?" *":""));
        b.setColour(TextButton::buttonColourId,Colour(saved?liveColour::preset:liveColour::presetEmpty));
        b.setToggleState(i==activePreset,dontSendNotification);
    }
}
void RackView::setBusy(bool busy){
    for(auto* b:{&saveRack,&openRack,&sync})b->setEnabled(!busy);
    for(auto& b:presets)b.setEnabled(!busy);
    for(auto& row:rows){
        row.instrument.setEnabled(!busy);row.fx.setEnabled(!busy);row.channel.setEnabled(!busy);row.output.setEnabled(!busy);
        if(busy){row.patchPrev.setEnabled(false);row.patchNext.setEnabled(false);row.patchPicker.setEnabled(false);}
    }
    masterFx.setEnabled(!busy);masterOutput.setEnabled(!busy);
}
void RackView::chooseRackFile(bool save){
    if(chooser||presetPromptOpen||pendingRack||pendingSave!=File())return;
    chooser=std::make_unique<FileChooser>(save?"Save complete rack":"Load complete rack",appFolder().getChildFile("My rack.trrack"),"*.trrack");
    auto safe=Component::SafePointer<RackView>(this);
    auto chooserFlags=save?FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles;
    chooser->launchAsync(chooserFlags,[safe,save](const FileChooser& c){
        auto f=c.getResult();
        MessageManager::callAsync([safe,save,f]{if(safe){safe->chooser.reset();if(f!=File()){if(save)safe->beginSave(f.withFileExtension("trrack"));else safe->beginRecall(f);}}});
    });
}
void RackView::showRackPresetMenu(int i){
    if(i<0||i>=(int)presets.size()||presetPromptOpen||pendingRack||pendingSave!=File())return;
    presetPromptOpen=true;
    PopupMenu menu;
    menu.addItem(1,"Save current rack as preset "+String(i+1));
    menu.addItem(2,"Clear preset "+String(i+1),presetFile(i).existsAsFile());
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&presets[(size_t)i]).withMinimumWidth(310).withStandardItemHeight(54),
        [safe,i](int result){
            if(!safe)return;
            safe->presetPromptOpen=false;
            if(result==1)safe->requestPresetSave(i);
            else if(result==2)safe->requestPresetClear(i);
        });
}
void RackView::requestPresetSave(int i){
    if(i<0||i>=(int)presets.size()||presetPromptOpen||pendingRack||pendingSave!=File())return;
    auto path=presetFile(i);
    if(!path.existsAsFile()){beginSave(path,i);return;}
    presetPromptOpen=true;
    auto safe=Component::SafePointer<RackView>(this);
    // Explicit modal result IDs: do not route an overwrite through a
    // platform-dependent OK/Cancel result conversion. Enter/Escape cancel.
    auto* confirm=new AlertWindow("Overwrite preset "+String(i+1)+"?",
        "This preset already contains a saved rack. Replace it with the current rack?",
        AlertWindow::WarningIcon,this);
    confirm->addButton("Cancel",0,KeyPress(KeyPress::escapeKey),KeyPress(KeyPress::returnKey));
    confirm->addButton("Overwrite",71);
    confirm->enterModalState(true,ModalCallbackFunction::create([safe,i](int result){
        if(!safe)return;
        safe->presetPromptOpen=false;
        if(result==71)safe->beginSave(presetFile(i),i);
    }),true);
}
void RackView::requestPresetClear(int i){
    if(i<0||i>=(int)presets.size()||presetPromptOpen||pendingRack||pendingSave!=File()||!presetFile(i).existsAsFile())return;
    presetPromptOpen=true;
    auto safe=Component::SafePointer<RackView>(this);
    auto* confirm=new AlertWindow("Clear preset "+String(i+1)+"?",
        "Delete this saved rack preset? The currently loaded rack will not change.",
        AlertWindow::WarningIcon,this);
    confirm->addButton("Cancel",0,KeyPress(KeyPress::escapeKey),KeyPress(KeyPress::returnKey));
    confirm->addButton("Clear",72);
    confirm->enterModalState(true,ModalCallbackFunction::create([safe,i](int result){
        if(!safe)return;
        safe->presetPromptOpen=false;
        if(result!=72||safe->pendingRack||safe->pendingSave!=File())return;
        auto path=presetFile(i);
        if(path.existsAsFile()&&!path.deleteFile()){
            safe->operationMessage="Could not clear preset "+String(i+1);
            AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Preset not cleared","The saved rack could not be deleted.");
            return;
        }
        if(safe->activePreset==i)safe->activePreset=-1;
        safe->operationMessage="Cleared preset "+String(i+1);
        safe->syncControls();
    }),true);
}
void RackView::beginSave(File file,int preset){
    if(pendingSave!=File()||pendingRack)return;
    engine.learnTarget=-1;
    engine.snapshotPaused=true;
    bool okay=true;
    {
        const ScopedLock guard(engine.mutex);
        for(auto& lane:engine.rack)if(lane.chain[0]&&lane.chain[0]->programsPending())okay=false;
        for(int i=0;i<=slots;++i)for(auto& p:engine.chainFor(i))if(p&&!p->usable())okay=false;
        if(okay)for(int i=0;i<=slots;++i)for(auto& p:engine.chainFor(i))if(p&&!p->requestSnapshot())okay=false;
    }
    if(!okay){engine.snapshotPaused=false;operationMessage="Save failed: allow patch commands to finish and resolve loading or failed plug-ins first.";return;}
    pendingSave=file;pendingPreset=preset;operationStart=Time::getMillisecondCounterHiRes();setBusy(true);
    operationMessage="Saving plug-in states... audio paused";
}
void RackView::completeSave(){
    bool failed=Time::getMillisecondCounterHiRes()-operationStart>15000, waiting=false;
    for(int i=0;i<=slots;++i)for(auto& p:engine.chainFor(i))if(p){
        auto state=p->snapshotStatus();if(state<0)failed=true;else if(state==0)waiting=true;
    }
    if(!failed&&waiting)return;
    if(!failed){
        XmlElement root("TouchRack");root.setAttribute("version",rackFormatVersion);root.setAttribute("master",(double)engine.master.load());
        root.setAttribute("bpm",(double)engine.bpm.load());root.setAttribute("external",engine.externalClock.load()?1:0);
        for(int i=0;i<learnTargets;++i)root.setAttribute("cc"+String(i),engine.mappings[(size_t)i].load());
        size_t totalState=0;
        auto saveChain=[&](XmlElement& e,Engine::Chain& chain,int first){
            for(int j=first;j<=effects;++j)if(auto* p=chain[j].get()){
                MemoryBlock state;
                if(!p->readSnapshot(state)){failed=true;return;}
                totalState+=state.getSize();if(totalState>300u*1024u*1024u){failed=true;return;}
                auto* x=e.createNewChildElement("Plugin");x->setAttribute("position",j);x->setAttribute("path",p->path.getFullPathName());
                x->setAttribute("bits",p->architecture==Bits::x86?32:64);x->setAttribute("id",p->pluginIdentifier());x->setAttribute("bypass",p->bypass.load()?1:0);
                x->setAttribute("stateSize",(int)state.getSize());x->setAttribute("state",state.toBase64Encoding());
            }
        };
        for(int i=0;i<slots&&!failed;++i){
            auto& lane=engine.rack[i];auto* e=root.createNewChildElement("Slot");e->setAttribute("index",i);
            e->setAttribute("gain",(double)lane.gain.load());e->setAttribute("pan",(double)lane.pan.load());e->setAttribute("channel",lane.route.channel);e->setAttribute("midiDevice",lane.route.identifier);e->setAttribute("midiDeviceName",lane.route.name);e->setAttribute("mute",lane.mute.load()?1:0);e->setAttribute("solo",lane.solo.load()?1:0);
            e->setAttribute("outputPair",lane.output.first);
            e->setAttribute("outputDeviceType",lane.output.deviceType);
            e->setAttribute("outputDeviceName",lane.output.deviceName);
            saveChain(*e,lane.chain,0);
        }
        if(!failed){
            auto* e=root.createNewChildElement("MasterFX");
            e->setAttribute("bypass",engine.masterFxBypass.load()?1:0);
            const auto selection=engine.getOutputLayout().masterSelection;
            e->setAttribute("outputPair",selection.first);
            e->setAttribute("outputDeviceType",selection.deviceType);
            e->setAttribute("outputDeviceName",selection.deviceName);
            saveChain(*e,engine.masterChain,1);
        }
        if(!failed){
            TemporaryFile tmp(pendingSave);
            failed=!root.writeTo(tmp.getFile())||!tmp.overwriteTargetFileWithTemporary();
        }
    }
    engine.snapshotPaused=false;engine.panic();
    operationMessage=failed?"Save failed; previous file kept":"Saved "+pendingSave.getFileNameWithoutExtension();
    if(!failed&&pendingPreset>=0)activePreset=pendingPreset;
    pendingSave=File();pendingPreset=-1;setBusy(false);
    if(failed)AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Rack save failed","A plug-in did not return its state or the file could not be written. No partial rack was saved.");
}
void RackView::beginRecall(File file,int preset){
    if(pendingRack||pendingSave!=File())return;
    auto reject=[this](String why){operationMessage=why;AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Rack not loaded",why);};
    if(!file.existsAsFile()||file.getSize()>512ll*1024*1024){reject("Rack file missing or too large.");return;}
    auto xml=XmlDocument::parse(file);
    if(!xml||!xml->hasTagName("TouchRack")){reject("Unrecognized rack format.");return;}
    const int version=xml->getIntAttribute("version");
    if(!supportedRackFormat(version)){reject("Unrecognized rack format.");return;}
    auto next=std::make_unique<PendingRack>();next->name=file.getFileNameWithoutExtension();
    auto finite=[](double v,double fallback){return std::isfinite(v)?v:fallback;};
    next->master=(float)jlimit(0.,maxVolumeGain,finite(xml->getDoubleAttribute("master",defaultVolumeGain),defaultVolumeGain));
    next->bpm=(float)jlimit(40.,240.,finite(xml->getDoubleAttribute("bpm",120),120));next->external=xml->getBoolAttribute("external");
    for(int i=0;i<learnTargets;++i)next->maps[(size_t)i]=jlimit(-1,2047,xml->getIntAttribute("cc"+String(i),-1));
    std::array<bool,slots+1> seen{};
    size_t totalState=0;
    // Validate each element before launching workers; malformed or unavailable state leaves current rack untouched.
    struct Spec {int i,j;File file;Bits bits;String id;bool bypass;MemoryBlock data;};
    std::vector<Spec> specs;
    for(auto* e:xml->getChildIterator()){
        const bool isMaster=e->hasTagName("MasterFX");
        if(!isMaster&&!e->hasTagName("Slot"))continue;
        if(isMaster&&version<3){reject("Unexpected master effects element.");return;}
        int i=isMaster?slots:e->getIntAttribute("index",-1);
        if(i<0||i>slots||(!isMaster&&i==slots)||seen[(size_t)i]){reject("Invalid or duplicate slot/master bus.");return;}
        seen[(size_t)i]=true;
        if(isMaster){
            next->masterFxBypass=e->getBoolAttribute("bypass");
            if(version>=6){
                const int first=e->getIntAttribute("outputPair",-2);
                const auto type=e->getStringAttribute("outputDeviceType"),name=e->getStringAttribute("outputDeviceName");
                if(!validOutputRoute(first)||e->getStringAttribute("outputPair")!=String(first)
                    ||(first!=masterOutputRoute&&(type.isEmpty()||name.isEmpty()))){
                    reject("Invalid or missing master output routing in rack.");return;
                }
                next->masterOutput={first,type,name};
            }
        }else{
            auto& lane=next->lanes[(size_t)i];
            if(version>=4&&(!e->hasAttribute("midiDevice")||!e->hasAttribute("channel")
                ||e->getIntAttribute("channel")<0||e->getIntAttribute("channel")>16)){
                reject("Invalid or missing MIDI routing in rack.");return;
            }
            if(version>=5){
                const int first=e->getIntAttribute("outputPair",-2);
                const auto type=e->getStringAttribute("outputDeviceType"),name=e->getStringAttribute("outputDeviceName");
                if(!validOutputRoute(first)||e->getStringAttribute("outputPair")!=String(first)
                    ||(first!=masterOutputRoute&&(type.isEmpty()||name.isEmpty()))){
                    reject("Invalid or missing audio output routing in rack.");return;
                }
                lane.output={first,type,name};
            }
            lane.pan=(float)jlimit(-1.,1.,finite(e->getDoubleAttribute("pan",0),0));
            lane.gain=(float)jlimit(0.,maxVolumeGain,finite(e->getDoubleAttribute("gain",defaultVolumeGain),defaultVolumeGain));lane.route=engine.makeMidiRoute(version>=4?e->getStringAttribute("midiDevice"):String(),
                version>=4?e->getStringAttribute("midiDeviceName"):String(),e->getIntAttribute("channel"));lane.mute=e->getBoolAttribute("mute");lane.solo=e->getBoolAttribute("solo");
        }
        std::array<bool,effects+1> occupied{};
        for(auto* x:e->getChildIterator()){
            if(!x->hasTagName("Plugin"))continue;
            int j=x->getIntAttribute("position",-1),bit=x->getIntAttribute("bits");
            if(j<(isMaster?1:0)||j>effects||occupied[(size_t)j]||(bit!=32&&bit!=64)){reject("Invalid insert position or architecture.");return;}
            if(!canHostPlugin(hostBits(),bit==32?Bits::x86:Bits::x64)){reject("This rack contains 64-bit plug-ins. Open it with TouchRack x64.");return;}
            occupied[(size_t)j]=true;
            File f(x->getStringAttribute("path"));
            if(!f.exists()||!f.hasFileExtension("dll;vst3")){reject("Missing plug-in: "+f.getFileName());return;}
            Spec spec{i,j,f,bit==32?Bits::x86:Bits::x64,x->getStringAttribute("id"),x->getBoolAttribute("bypass"),{}};
            if(x->getIntAttribute("stateSize",-1)<0||x->getIntAttribute("stateSize")>64*1024*1024|| (x->getIntAttribute("stateSize")>0&&!spec.data.fromBase64Encoding(x->getStringAttribute("state")))||spec.data.getSize()!=(size_t)x->getIntAttribute("stateSize")){reject("Invalid saved plug-in state.");return;}
            totalState+=spec.data.getSize();if(totalState>300u*1024u*1024u){reject("Rack plug-in states exceed size limit.");return;}
            specs.push_back(std::move(spec));
        }
    }
    if(version>=3&&!seen[(size_t)slots]){reject("Master effects bus missing.");return;}
    for(auto& s:specs){
        auto p=std::make_unique<Bridge>(s.file,s.bits,s.j==0,engine.rate.load(),engine.block.load(),s.id,&s.data);
        p->bypass=s.bypass;
        auto& chain=s.i==slots?next->masterChain:next->lanes[(size_t)s.i].chain;
        chain[(size_t)s.j]=std::move(p);
    }
    pendingRack=std::move(next);pendingPreset=preset;operationStart=Time::getMillisecondCounterHiRes();
    engine.learnTarget=-1;setBusy(true);operationMessage="Preparing "+pendingRack->name+"...";
}
void RackView::completeRecall(){
    bool failed=Time::getMillisecondCounterHiRes()-operationStart>60000,waiting=false;
    String why;
    for(int i=0;i<=slots;++i)for(auto& p:(i==slots?pendingRack->masterChain:pendingRack->lanes[(size_t)i].chain))if(p){
        if(p->loadFailed()){failed=true;why=p->title()+": "+p->status();}
        else if(!p->usable())waiting=true;
    }
    if(!failed&&waiting)return;
    if(failed){
        operationMessage="Recall failed; previous rack retained";pendingRack.reset();pendingPreset=-1;setBusy(false);
        AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Preset not loaded",why.isNotEmpty()?why:"Plug-in loading timed out.");return;
    }
    {
        const ScopedLock guard(engine.mutex);
        for(int i=0;i<slots;++i){
            auto& a=engine.rack[i];auto& b=pendingRack->lanes[(size_t)i];a.chain.swap(b.chain);
            a.route=std::move(b.route);a.output=std::move(b.output);a.routePanic=true;a.gain=b.gain;a.pan=b.pan;a.mute=b.mute;a.solo=b.solo;a.peak=0;
        }
        engine.restoreMasterOutputRoute(pendingRack->masterOutput);
        engine.masterChain.swap(pendingRack->masterChain);engine.masterFxBypass=pendingRack->masterFxBypass;engine.masterPeak=0;
        engine.master=pendingRack->master;engine.bpm=pendingRack->bpm;engine.externalClock=pendingRack->external;
        for(int i=0;i<learnTargets;++i)engine.mappings[(size_t)i]=pendingRack->maps[(size_t)i];
        engine.resetClock=true;engine.playing=false;engine.panic();
    }
    activePreset=pendingPreset;operationMessage="Loaded "+pendingRack->name;
    pendingRack.reset();pendingPreset=-1;setBusy(false);
}
void RackView::learnMenu(){
    PopupMenu menu;
    for(int i=0;i<learnTargets;++i){
        int key=engine.mappings[(size_t)i].load();
        auto label=targetName(i)+(key>=0?" | Ch "+String(key/128+1)+" CC "+String(key%128):"");
        menu.addItem(i+1,label);
    }
    menu.addSeparator();menu.addItem(100,"Cancel learning");menu.addItem(101,"Clear all mappings");
    auto safe=Component::SafePointer<RackView>(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&optionsButton).withStandardItemHeight(42).withMaximumNumColumns(2),[safe](int result){
        if(!safe)return;
        if(result==100)safe->engine.learnTarget=-1;
        else if(result==101){safe->engine.learnTarget=-1;for(auto& m:safe->engine.mappings)m=-1;safe->operationMessage="MIDI mappings cleared";}
        else if(result>0&&result<=learnTargets){safe->engine.learnTarget=result-1;safe->operationMessage="Move a MIDI knob for "+targetName(result-1);}
    });
}
}
