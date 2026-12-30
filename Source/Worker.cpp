#include "Worker.h"
#include <cstring>
namespace tr {
class Worker::EditorWindow : public DocumentWindow {
public:
    EditorWindow(AudioProcessorEditor* e,const String& name):DocumentWindow(name,Colour(0xff18212e),closeButton){
        setUsingNativeTitleBar(true);setContentOwned(e,true);setResizable(e->isResizable(),false);
        centreWithSize(getWidth(),getHeight());
    }
    void showInForeground(){
        setVisible(true);
        if(auto hwnd=static_cast<HWND>(getWindowHandle())){
            if(IsIconic(hwnd))ShowWindow(hwnd,SW_RESTORE);
            // Raise the ordinary window without marking it globally topmost.
            SetWindowPos(hwnd,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            SetForegroundWindow(hwnd);
        }
        toFront(true);
    }
    void closeButtonPressed() override {setVisible(false);}
};
void Worker::fail(const String& error){
    if(channel.s){error.copyToUTF8(channel.s->error,sizeof(channel.s->error));writeFlag(channel.s->state,failed);}
}
Worker::Worker(const String& key,const File& path):Thread("TouchRack DSP"){
    if(!channel.open(key)){JUCEApplicationBase::quit();return;}
    stateFile=bridgeStateFile(key);
    parent.reset(OpenProcess(SYNCHRONIZE,FALSE,channel.s->parentPid));
    startTimer(50);
    if(!parent){fail("Cannot monitor host");return;}
    formats.addDefaultFormats();
    OwnedArray<PluginDescription> descriptions;
    for(int i=0;i<formats.getNumFormats();++i){
        auto* format=formats.getFormat(i);
        if(format->fileMightContainThisPluginType(path.getFullPathName()))
            format->findAllTypesForFile(descriptions,path.getFullPathName());
    }
    PluginDescription* choice=nullptr;
    for(auto* d:descriptions)if(d->isInstrument==(channel.s->instrument!=0) && (channel.s->identifier[0]==0||d->createIdentifierString()==String::fromUTF8(channel.s->identifier))){choice=d;break;}
    if(!choice){fail("No matching plug-in type (or unsupported format)");return;}
    String error;
    plugin=formats.createPluginInstance(*choice,channel.s->rate,channel.s->block,error);
    if(!plugin){fail(error.isNotEmpty()?error:"Plug-in could not load");return;}
    plugin->setPlayHead(&playhead);
    if(!prepare(channel.s->rate,channel.s->block)){fail("Unsupported audio bus layout");return;}
    if(readFlag(channel.s->stateRequest)==2){
        MemoryBlock data;
        if(!readBridgeState(stateFile,data)){fail("Cannot restore saved state");return;}
        if(data.getSize()>0)plugin->setStateInformation(data.getData(),(int)data.getSize());
        writeFlag(channel.s->stateRequest,0);
    }
    choice->createIdentifierString().copyToUTF8(channel.s->identifier,sizeof(channel.s->identifier));
    plugin->getName().copyToUTF8(channel.s->name,sizeof(channel.s->name));
    refreshPrograms();
    writeFlag(channel.s->state,ready);
    startThread(Thread::Priority::high);
}
bool Worker::prepare(int rate,int block){
    if(rate<8000||block<1||block>maxFrames)return false;
    plugin->disableNonMainBuses();
    auto layout=plugin->getBusesLayout();
    if(!layout.inputBuses.isEmpty())layout.inputBuses.set(0,channel.s->instrument?AudioChannelSet::disabled():AudioChannelSet::stereo());
    if(!layout.outputBuses.isEmpty())layout.outputBuses.set(0,AudioChannelSet::stereo());
    plugin->setBusesLayout(layout);
    inputs=plugin->getTotalNumInputChannels();outputs=plugin->getTotalNumOutputChannels();
    channels=jmax(2,jmax(inputs,outputs));
    if(outputs<1||outputs>2||inputs>2)return false;
    scratch.setSize(channels,maxFrames);midi.ensureSize(65536);
    plugin->setRateAndBufferSizeDetails(rate,block);
    plugin->prepareToPlay(rate,block);
    writeFlag(channel.s->configuredRate,rate);writeFlag(channel.s->configuredBlock,block);
    return true;
}
Worker::~Worker(){
    stopTimer();signalThreadShouldExit();if(channel.request)SetEvent(channel.request);
    if(!stopThread(1500)){ExitProcess(2);}
    editor.reset();if(plugin)plugin->releaseResources();
}
void Worker::refreshPrograms(){
    if(!plugin||!channel.s||!channel.s->instrument)return;
    CurrentProgram info;
    info.count=jmax(0,plugin->getNumPrograms());
    const int current=info.count>0?plugin->getCurrentProgram():-1;
    if(current>=0&&current<info.count){
        info.index=current;
        plugin->getProgramName(current).copyToUTF8(info.name.data(),info.name.size());
        info.name.back()=0;
    }
    auto& s=*channel.s;
    publishCurrentProgram(s.programCount,s.programIndex,s.currentProgramName,info,readFlag,writeFlag);
    lastProgramRefresh=Time::getMillisecondCounterHiRes();
}
void Worker::timerCallback(){
    if(!channel.s)return;
    auto& s=*channel.s;
    if(readFlag(s.quit)|| (parent&&WaitForSingleObject(parent,0)==WAIT_OBJECT_0)){JUCEApplicationBase::quit();return;}
    if(plugin&&readFlag(s.state)==ready&&readFlag(s.configRequest)){
        const ScopedLock lock(processorLock);
        plugin->releaseResources();
        if(!prepare(readFlag(s.rate),readFlag(s.block)))fail("Device configuration unsupported");
        writeFlag(s.configRequest,0);
    }
    if(plugin&&readFlag(s.state)==ready&&readFlag(s.stateRequest)==1){
        const ScopedLock lock(processorLock);
        MemoryBlock data;plugin->getStateInformation(data);
        const bool ok=writeBridgeState(stateFile,data);
        writeFlag(s.stateRequest,0);writeFlag(s.stateResult,ok?1:-1);
    }
    if(plugin&&readFlag(s.state)==ready&&s.instrument&&readFlag(s.programRequest)){
        const ScopedLock lock(processorLock);
        const int command=readFlag(s.programRequest);
        if(command==programNamesRequest){
            // Only query the requested page, on the worker's message thread.
            // No host-directed program stepping is used to obtain names.
            const int start=readFlag(s.namePageStart);
            const int count=programPageLength(jmax(0,plugin->getNumPrograms()),start);
            for(int i=0;i<count;++i){
                std::memset(s.programNames[i],0,programNameBytes);
                plugin->getProgramName(start+i).copyToUTF8(s.programNames[i],programNameBytes);
                s.programNames[i][programNameBytes-1]=0;
            }
            refreshPrograms();
            writeFlag(s.namePageCount,count);
            writeFlag(s.namePageResult,count>0?1:-1);
        }else{
            const int target=applyProgramCommand(*plugin,command);
            refreshPrograms();
            writeFlag(s.programResult,target>=0&&readFlag(s.programIndex)==target?1:-1);
        }
        // Release the request only after the program and status are published.
        writeFlag(s.programRequest,0);
    }
    // Also catch externally selected programs when a plug-in reports them.
    // Poll less frequently with the editor closed; never wait for the DSP lock.
    if(plugin&&readFlag(s.state)==ready&&s.instrument
       &&Time::getMillisecondCounterHiRes()-lastProgramRefresh>(editor&&editor->isVisible()?500:1500)){
        const ScopedTryLock lock(processorLock);
        if(lock.isLocked())refreshPrograms();
    }
    if(plugin&&readFlag(s.state)==ready&&readFlag(s.editorRequest)){
        writeFlag(s.editorRequest,0);
        if(!editor){
            auto* e=plugin->createEditorIfNeeded();
            if(!e)e=new GenericAudioProcessorEditor(*plugin);
            editor=std::make_unique<EditorWindow>(e,plugin->getName());
        }
        editor->showInForeground();
    }
}
void Worker::run(){
    HANDLE handles[]={channel.request,parent};
    while(!threadShouldExit()){
        auto result=WaitForMultipleObjects(2,handles,FALSE,200);
        if(result==WAIT_OBJECT_0+1)break;
        if(result!=WAIT_OBJECT_0)continue;
        auto& s=*channel.s;
        if(readFlag(s.quit)||threadShouldExit())break;
        const ScopedLock lock(processorLock);
        auto n=s.frames;
        if(n<1||n>maxFrames||readFlag(s.state)!=ready){SetEvent(channel.done);continue;}
        scratch.setSize(channels,n,false,false,true);scratch.clear();
        if(inputs==1){
            auto* dst=scratch.getWritePointer(0);
            for(int i=0;i<n;++i)dst[i]=(s.audio[0][i]+s.audio[1][i])*0.5f;
        }else if(inputs>=2){
            scratch.copyFrom(0,0,s.audio[0],n);scratch.copyFrom(1,0,s.audio[1],n);
        }
        midi.clear();
        for(int i=0;i<jlimit(0,maxMidi,s.midiCount);++i){
            const auto& m=s.midi[i];
            if(m.size>=1&&m.size<=3)midi.addEvent(m.data,m.size,jlimit(0,n-1,m.frame));
        }
        ScopedNoDenormals noDenormals;
        playhead.transport=s.transport;playhead.rate=readFlag(s.configuredRate);
        plugin->processBlock(scratch,midi);
        std::memcpy(s.audio[0],scratch.getReadPointer(0),n*sizeof(float));
        std::memcpy(s.audio[1],scratch.getReadPointer(outputs==1?0:1),n*sizeof(float));
        SetEvent(channel.done);
    }
}
}
