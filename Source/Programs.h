#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <cstring>
namespace tr {
constexpr int programNamesRequest=-2;
constexpr int programNamePageSize=16, programNameBytes=256;
// Current patch metadata is independent of paged patch-browser requests.
// Use aligned 32-bit IPC words so Windows Interlocked accesses are safe on
// both architectures. The writer brackets a complete snapshot with a
// sequence number; readers never accept a partly updated name/index.
struct CurrentProgram {
    int32_t count=0,index=-1;
    std::array<char,programNameBytes> name{};
};
struct CurrentProgramName {
    int32_t sequence;
    int32_t words[programNameBytes/sizeof(int32_t)];
};
static_assert(sizeof(CurrentProgramName)==260);

template<class Read,class Write>
void publishCurrentProgram(int32_t& count,int32_t& index,CurrentProgramName& shared,
                           const CurrentProgram& value,Read read,Write write){
    const auto previous=read(shared.sequence)&0x7ffffffe;
    write(shared.sequence,previous+1);
    write(count,value.count);
    write(index,value.index);
    for(std::size_t i=0;i<programNameBytes/sizeof(int32_t);++i){
        int32_t word=0;
        std::memcpy(&word,value.name.data()+i*sizeof(word),sizeof(word));
        write(shared.words[i],word);
    }
    write(shared.sequence,previous==0x7ffffffe?0:previous+2);
}
template<class Read>
bool readCurrentProgram(int32_t& count,int32_t& index,CurrentProgramName& shared,
                        CurrentProgram& value,Read read){
    const auto before=read(shared.sequence);
    if(before&1)return false;
    CurrentProgram snapshot;
    snapshot.count=read(count);
    snapshot.index=read(index);
    for(std::size_t i=0;i<programNameBytes/sizeof(int32_t);++i){
        const int32_t word=read(shared.words[i]);
        std::memcpy(snapshot.name.data()+i*sizeof(word),&word,sizeof(word));
    }
    if(read(shared.sequence)!=before)return false;
    snapshot.name.back()=0;
    if(snapshot.index<0||snapshot.index>=snapshot.count){
        snapshot.index=-1;snapshot.name.fill(0);
    }
    value=snapshot;
    return true;
}

constexpr int directProgramCommand(int index){
    return index>=0&&index<=std::numeric_limits<int>::max()-2?index+2:0;
}
constexpr int programPageStart(int count,int index){
    return count>0&&index>=0&&index<count?(index/programNamePageSize)*programNamePageSize:0;
}
constexpr int programPageLength(int count,int start){
    return start>=0&&start<count?(count-start<programNamePageSize?count-start:programNamePageSize):0;
}

// Page requests are internal; locate only the first uncached page intersecting
// the visible rows of the virtual list (no user-facing pagination).
template<class HasPage>
int missingVisibleProgramPage(int count,int first,int last,HasPage&& hasPage){
    if(count<=0||first<0||first>=count||last<first)return -1;
    const int end=last<count?last:count-1;
    int page=programPageStart(count,first);
    for(;;){
        if(!hasPage(page))return page;
        if(end-page<programNamePageSize)return -1;
        page+=programNamePageSize;
    }
}

// VST programs use zero-based indices. No next/previous exists for a
// plug-in reporting zero or one program.
constexpr int nextProgram(int count,int current,int direction){
    if(count<=1||(direction!=1&&direction!=-1))return -1;
    if(current<0||current>=count)return direction==1?0:count-1;
    return direction==1?(current==count-1?0:current+1):(current==0?count-1:current-1);
}
template<class Processor>
int applyProgramStep(Processor& plugin,int direction){
    const int count=plugin.getNumPrograms();
    if(count<=1)return -1;
    const int target=nextProgram(count,plugin.getCurrentProgram(),direction);
    if(target>=0)plugin.setCurrentProgram(target);
    return target;
}
template<class Processor>
int applyProgramCommand(Processor& plugin,int command){
    if(command==1||command==-1)return applyProgramStep(plugin,command);
    if(command<2)return -1;
    const int target=command-2;
    const int count=plugin.getNumPrograms();
    if(count<=1||target>=count)return -1;
    plugin.setCurrentProgram(target);
    return target;
}
// Host message-thread-only FIFO, protected by the existing rack mutex.
// One request is sent to the worker at a time; preserve tap order.
class ProgramQueue {
    std::array<int32_t,32> items{};
    std::size_t head=0,count=0;
public:
    bool push(int command){
        if((command!=-1&&command<1)||count==items.size())return false;
        items[(head+count)%items.size()]=command;++count;return true;
    }
    int front() const{return count?items[head]:0;}
    bool empty() const{return count==0;}
    void pop(){if(count){head=(head+1)%items.size();--count;}}
    void clear(){head=count=0;}
};
}
