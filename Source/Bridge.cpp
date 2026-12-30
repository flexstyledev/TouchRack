#include "Bridge.h"
#include <cstring>
#include <new>
namespace tr {
static std::wstring wide(const String& x){return x.toWideCharPointer();}
bool Channel::create(const String& k){
    map.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Shared),wide(k).c_str()));
    if(!map || GetLastError()==ERROR_ALREADY_EXISTS)return false;
    s=static_cast<Shared*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared)));
    if(!s)return false;
    new (s) Shared{}; s->signature=magic; s->parentPid=GetCurrentProcessId();
    request.reset(CreateEventW(nullptr,FALSE,FALSE,wide(k+"-request").c_str()));
    done.reset(CreateEventW(nullptr,FALSE,FALSE,wide(k+"-done").c_str()));
    return request && done;
}
bool Channel::open(const String& k){
    map.reset(OpenFileMappingW(FILE_MAP_ALL_ACCESS,FALSE,wide(k).c_str()));
    if(!map)return false;
    s=static_cast<Shared*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Shared)));
    request.reset(OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,wide(k+"-request").c_str()));
    done.reset(OpenEventW(EVENT_MODIFY_STATE|SYNCHRONIZE,FALSE,wide(k+"-done").c_str()));
    return s && s->signature==magic && request && done;
}
static Bits peBits(const File& f){
    FileInputStream in(f); if(!in.openedOk()||in.getTotalLength()<64)return Bits::unknown;
    if(in.readShort()!=0x5a4d)return Bits::unknown;
    in.setPosition(0x3c); auto offset=static_cast<uint32_t>(in.readInt());
    if(offset>in.getTotalLength()-6 || !in.setPosition(offset)||in.readInt()!=0x4550)return Bits::unknown;
    switch(static_cast<uint16_t>(in.readShort())){case 0x14c:return Bits::x86; case 0x8664:return Bits::x64; default:return Bits::unknown;}
}
std::vector<Bits> pluginArchitectures(const File& f){
    if(!f.isDirectory()){auto b=peBits(f);return b==Bits::unknown?std::vector<Bits>{}:std::vector<Bits>{b};}
    std::vector<Bits> result;
    auto contents=f.getChildFile("Contents");
    for(auto name:{"x86_64-win","x86-win"}){
        auto dir=contents.getChildFile(name);
        for(auto child:dir.findChildFiles(File::findFiles,false,"*.vst3;*.dll")){
            auto b=peBits(child);
            if(b!=Bits::unknown && std::find(result.begin(),result.end(),b)==result.end())result.push_back(b);
        }
    }
    return result;
}
Bits pluginBits(const File& f){auto bits=pluginArchitectures(f);return bits.empty()?Bits::unknown:bits.front();}
File workerExecutable(Bits bits){
    if(!canHostPlugin(hostBits(),bits))return {};
    auto current=File::getSpecialLocation(File::currentExecutableFile);
    return useCurrentWorker(hostBits(),bits)?current:current.getSiblingFile("TouchRack-x86.exe");
}
File bridgeStateFile(const String& key){return File::getSpecialLocation(File::tempDirectory).getChildFile(key.fromLastOccurrenceOf("\\",false,false)+".state");}
bool writeBridgeState(const File& file,const MemoryBlock& data){
    if(data.getSize()>64u*1024u*1024u)return false;
    TemporaryFile temp(file);{
        FileOutputStream out(temp.getFile());
        if(!out.openedOk()||!out.writeInt((int)data.getSize())||(data.getSize()>0&&!out.write(data.getData(),data.getSize())))return false;
        out.flush();if(out.getStatus().failed())return false;
    }
    return temp.overwriteTargetFileWithTemporary();
}
bool readBridgeState(const File& file,MemoryBlock& data){
    FileInputStream in(file);
    if(!in.openedOk()||in.getTotalLength()<4)return false;
    int size=in.readInt();if(size<0||size>64*1024*1024||in.getTotalLength()!=4ll+size)return false;
    data.setSize((size_t)size);
    return size==0||in.read(data.getData(),size)==size;
}
Bridge::Bridge(const File& f,Bits b,bool inst,int rate,int block,const String& id,const MemoryBlock* initialState):identifier(id),isInstrument(inst),path(f),architecture(b){
    started=Time::getMillisecondCounterHiRes();
    if(!canHostPlugin(hostBits(),b)){launchError="Plug-in architecture is not supported by this host";return;}
    auto key="Local\\TouchRack-"+Uuid().toString();
    instanceKey=key;
    if(!channel.create(key)){launchError="Cannot create bridge";return;}
    auto& s=*channel.s;
    s.instrument=inst?1:0; s.rate=rate; s.block=block;
    id.copyToUTF8(s.identifier,sizeof(s.identifier));
    stateFile=bridgeStateFile(key);
    if(initialState){
        if(!writeBridgeState(stateFile,*initialState)){launchError="Cannot write restore state";return;}
        writeFlag(s.stateRequest,2);
    }
    auto executable=workerExecutable(b);
    if(!executable.existsAsFile()){launchError="Worker executable missing";return;}
    auto command=executable.getFullPathName().quoted()+" --worker "+key.quoted()+" "+f.getFullPathName().quoted();
    auto cmd=wide(command);
    STARTUPINFOW si{};si.cb=sizeof(si); PROCESS_INFORMATION pi{};
    if(!CreateProcessW(wide(executable.getFullPathName()).c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
        launchError="Worker launch failed ("+String((int)GetLastError())+")";return;
    }
    CloseHandle(pi.hThread);process.reset(pi.hProcess);
}
void Bridge::requestQuit(){if(channel.s){writeFlag(channel.s->quit,1);if(channel.request)SetEvent(channel.request);}}
Bridge::~Bridge(){
    requestQuit();
    if(process && WaitForSingleObject(process,600)==WAIT_TIMEOUT){TerminateProcess(process,1);WaitForSingleObject(process,500);}
    if(stateFile.existsAsFile())stateFile.deleteFile();
}
bool Bridge::usable() const {
    return channel.s && process && !timedOut && WaitForSingleObject(process,0)==WAIT_TIMEOUT && readFlag(channel.s->state)==ready;
}
bool Bridge::begin(const float* l,const float* r,int n,const MidiPacket* m,int count,int rate,int block,const Transport& transport){
    if(!usable()||bypass.load()||pending||n>maxFrames)return false;
    if(!reapLate())return false;
    auto& s=*channel.s;
    if(readFlag(s.programRequest)||readFlag(s.stateRequest)||readFlag(s.configuredRate)!=rate || readFlag(s.configuredBlock)!=block || readFlag(s.configRequest))return false;
    s.frames=n; s.midiCount=count; s.transport=transport;
    if(l)std::memcpy(s.audio[0],l,n*sizeof(float));else std::memset(s.audio[0],0,n*sizeof(float));
    if(r)std::memcpy(s.audio[1],r,n*sizeof(float));else std::memset(s.audio[1],0,n*sizeof(float));
    if(count)std::memcpy(s.midi,m,count*sizeof(MidiPacket));
    pending=true; SetEvent(channel.request);return true;
}
bool Bridge::finish(float* l,float* r,int n,double deadline){
    if(!pending)return false;
    // Windows millisecond waits may overshoot small ASIO buffers. Poll with a scheduler yield.
    auto result=WaitForSingleObject(channel.done,0);
    while(result==WAIT_TIMEOUT && Time::getMillisecondCounterHiRes()<deadline){
        SwitchToThread();
        result=WaitForSingleObject(channel.done,0);
    }
    pending=false;
    if(result!=WAIT_OBJECT_0){late=true;lateSince=Time::getMillisecondCounterHiRes();return false;}
    if(readFlag(channel.s->state)!=ready)return false;
    std::memcpy(l,channel.s->audio[0],n*sizeof(float));std::memcpy(r,channel.s->audio[1],n*sizeof(float));return true;
}
bool Bridge::reapLate(){
    if(!late.load())return true;
    if(WaitForSingleObject(channel.done,0)==WAIT_OBJECT_0){late=false;return true;}
    if(Time::getMillisecondCounterHiRes()-lateSince>1000)timedOut=true;
    return false;
}
void Bridge::configure(int rate,int block){
    if(!usable()||pending||!reapLate())return;
    if(readFlag(channel.s->programRequest)){servicePrograms();return;}
    auto& s=*channel.s;
    if(!readFlag(s.configRequest) && (readFlag(s.configuredRate)!=rate||readFlag(s.configuredBlock)!=block)){
        writeFlag(s.rate,rate);writeFlag(s.block,block);writeFlag(s.configRequest,1);
    }
    servicePrograms();
}
int Bridge::programCount() const{
    return channel.s&&isInstrument&&readFlag(channel.s->state)==ready?readFlag(channel.s->programCount):0;
}
int Bridge::programIndex() const{
    return channel.s&&isInstrument&&readFlag(channel.s->state)==ready?readFlag(channel.s->programIndex):-1;
}
bool Bridge::programsPending() const{
    return !programQueue.empty()||(channel.s&&readFlag(channel.s->programRequest)!=0);
}
bool Bridge::queueProgramStep(int direction){
    return (direction==1||direction==-1)&&queueProgramCommand(direction);
}
bool Bridge::queueProgramSelection(int index){
    return index>=0&&index<programCount()&&queueProgramCommand(directProgramCommand(index));
}
bool Bridge::queueProgramCommand(int command){
    if(!isInstrument||!usable()||programCount()<=1||readFlag(channel.s->stateRequest)||readFlag(channel.s->programRequest)==programNamesRequest)return false;
    if(!readFlag(channel.s->programRequest)&&readFlag(channel.s->programResult)<0){
        programQueue.clear();writeFlag(channel.s->programResult,0);
    }
    if(!programQueue.push(command))return false;
    servicePrograms();return true;
}
bool Bridge::requestProgramNames(int start){
    if(!isInstrument||!usable()||programCount()<=1||programPageLength(programCount(),start)==0
       ||programsPending()||pending||!reapLate()||readFlag(channel.s->stateRequest)||readFlag(channel.s->configRequest))return false;
    auto& s=*channel.s;
    writeFlag(s.namePageStart,start);
    writeFlag(s.namePageCount,0);
    writeFlag(s.namePageResult,0);
    programStarted=Time::getMillisecondCounterHiRes();
    writeFlag(s.programRequest,programNamesRequest);
    return true;
}
int Bridge::programNamesStatus() const{
    if(!usable())return -1;
    if(readFlag(channel.s->programRequest)==programNamesRequest)return 0;
    return readFlag(channel.s->namePageResult);
}
bool Bridge::readProgramNames(int& start,StringArray& names) const{
    if(programNamesStatus()!=1)return false;
    auto& s=*channel.s;
    start=readFlag(s.namePageStart);
    const int count=readFlag(s.namePageCount);
    if(count<=0||count>programNamePageSize||start<0)return false;
    names.clear();
    for(int i=0;i<count;++i)
        names.add(String::fromUTF8(s.programNames[i]).replaceCharacters("\r\n\t","   ").trim());
    return true;
}
void Bridge::servicePrograms(){
    if(!isInstrument||!usable())return;
    auto& s=*channel.s;
    if(readFlag(s.programRequest)){
        // While the worker is changing programs, audio submissions skip it.
        // Quarantine a stalled program callback rather than waiting forever.
        if(Time::getMillisecondCounterHiRes()-programStarted>15000){timedOut=true;programQueue.clear();}
        return;
    }
    if(readFlag(s.programResult)<0){programQueue.clear();return;}
    if(programCount()<=1){programQueue.clear();return;}
    if(programQueue.empty()||pending||!reapLate()||readFlag(s.stateRequest)||readFlag(s.configRequest))return;
    const int command=programQueue.front();
    programQueue.pop();
    programStarted=Time::getMillisecondCounterHiRes();
    writeFlag(s.programResult,0);
    writeFlag(s.programRequest,command);
}
bool Bridge::requestSnapshot(){
    if(programsPending()||!usable()||!reapLate()||readFlag(channel.s->stateRequest))return false;
    writeFlag(channel.s->stateResult,0);
    writeFlag(channel.s->stateRequest,1);
    return true;
}
int Bridge::snapshotStatus() const {
    if(!usable())return -1;
    return readFlag(channel.s->stateResult);
}
bool Bridge::readSnapshot(MemoryBlock& out) const {
    return snapshotStatus()==1 && readBridgeState(stateFile,out);
}
void Bridge::edit(){
    if(!usable())return;
    // The host is foreground when the user requests an editor. Windows lets it
    // delegate foreground activation to the worker, across process/bitness.
    if(auto pid=GetProcessId(process.h))AllowSetForegroundWindow(pid);
    writeFlag(channel.s->editorRequest,1);
}
String Bridge::pluginIdentifier() const {
    return channel.s&&readFlag(channel.s->state)==ready?String::fromUTF8(channel.s->identifier):identifier;
}
bool Bridge::loadFailed() const {
    return launchError.isNotEmpty()||!process||WaitForSingleObject(process,0)==WAIT_OBJECT_0||timedOut||(channel.s&&readFlag(channel.s->state)==failed);
}
String Bridge::title(){return channel.s && readFlag(channel.s->state)==ready ? String::fromUTF8(channel.s->name):path.getFileNameWithoutExtension();}
String Bridge::status(){
    if(launchError.isNotEmpty())return launchError;
    if(timedOut)return "Hung - reload";
    if(late.load())return "Late DSP block";
    if(!process||WaitForSingleObject(process,0)==WAIT_OBJECT_0)return "Worker exited";
    auto& s=*channel.s;
    if(readFlag(s.state)==failed)return String::fromUTF8(s.error);
    if(readFlag(s.state)==ready)
        return String(architecture==Bits::x86?"32-bit":"64-bit")+(bypass?" | Bypassed":" | Ready");
    if(Time::getMillisecondCounterHiRes()-started>20000)return "Still loading - check plug-in";
    return "Loading...";
}
String Bridge::programSummary(String& patchName) const{
    patchName=String();
    if(!isInstrument||!usable())return {};
    if(readFlag(channel.s->programRequest)==programNamesRequest)return "Reading patches...";
    if(programsPending())return "Switching patch...";
    if(readFlag(channel.s->programResult)<0)return "Patch not accepted";
    auto& s=*channel.s;
    CurrentProgram info;
    // An in-progress refresh is brief; avoid combining metadata from
    // different programs. The rack's normal UI timer will retry.
    if(!readCurrentProgram(s.programCount,s.programIndex,s.currentProgramName,info,readFlag))
        return "Reading patch...";
    patchName=String::fromUTF8(info.name.data()).replaceCharacters("\r\n\t","   ").trim();
    if(info.count<=1&&patchName.isEmpty())return "No host patches";
    return "Patch "+(info.index>=0?String(info.index+1):String("-"))+"/"+String(info.count);
}
}
