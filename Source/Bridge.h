#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <windows.h>
#include <atomic>
#include <vector>
#include "Protocol.h"
#include "Architecture.h"
#include "Programs.h"
namespace tr {
using namespace juce;
inline int32_t readFlag(int32_t& field) { return InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(&field),0,0); }
inline void writeFlag(int32_t& field, int32_t n) { InterlockedExchange(reinterpret_cast<volatile LONG*>(&field),n); }
struct Handle {
    HANDLE h=nullptr;
    Handle()=default; explicit Handle(HANDLE v):h(v){}
    ~Handle(){ if(h) CloseHandle(h); }
    Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete;
    void reset(HANDLE v=nullptr){ if(h)CloseHandle(h); h=v; }
    operator HANDLE() const {return h;}
    explicit operator bool() const {return h!=nullptr;}
};
struct Channel {
    Handle map, request, done;
    Shared* s=nullptr;
    ~Channel(){if(s) UnmapViewOfFile(s);}
    bool create(const String& key);
    bool open(const String& key);
};
File workerExecutable(Bits);
Bits pluginBits(const File&);
std::vector<Bits> pluginArchitectures(const File&);
File bridgeStateFile(const String& key);
bool writeBridgeState(const File&,const MemoryBlock&);
bool readBridgeState(const File&,MemoryBlock&);
class Bridge {
public:
    Bridge(const File& file, Bits bits, bool instrument, int rate, int block, const String& identifier={}, const MemoryBlock* state=nullptr);
    ~Bridge();
    bool begin(const float* left, const float* right, int frames, const MidiPacket* midi, int count, int rate, int block, const Transport& transport);
    bool finish(float* left,float* right,int frames, double deadline);
    void configure(int rate,int block);
    void edit();
    bool queueProgramStep(int direction);
    bool queueProgramSelection(int index);
    bool requestProgramNames(int start);
    int programNamesStatus() const;
    bool readProgramNames(int& start,StringArray& names) const;
    String instanceKey; // Unique to the live worker, not the plug-in file.

    bool programsPending() const;
    int programCount() const;
    int programIndex() const;
    bool requestSnapshot();
    int snapshotStatus() const;
    bool readSnapshot(MemoryBlock&) const;
    String identifier;
    String pluginIdentifier() const;
    bool loadFailed() const;
    bool isLate() const {return late.load();}
    void requestQuit();
    String status();
    String programSummary(String& patchName) const;
    String title();
    bool usable() const;
    bool isInstrument, pending=false;
    std::atomic<bool> bypass{false};
    File path; Bits architecture;
private:
    Channel channel;
    Handle process;
    std::atomic<bool> timedOut{false}, late{false};
    double lateSince=0;
    ProgramQueue programQueue;
    double programStarted=0;
    void servicePrograms();
    bool queueProgramCommand(int command);
    bool reapLate();
    String launchError;
    File stateFile;
    double started=0;
};
}
