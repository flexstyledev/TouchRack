#include "../Source/Programs.h"
#include "../Source/Protocol.h"
struct MockProcessor {
    int count=5,current=0,calls=0;
    int getNumPrograms() const{return count;}
    int getCurrentProgram() const{return current;}
    void setCurrentProgram(int n){current=n;++calls;}
};
int main(){
    using namespace tr;
    MockProcessor p;
    if(applyProgramStep(p,1)!=1||p.current!=1||p.calls!=1)return 1;
    if(applyProgramStep(p,-1)!=0||p.current!=0)return 2;
    if(applyProgramStep(p,-1)!=4||p.current!=4)return 3;
    if(applyProgramStep(p,1)!=0||p.current!=0)return 4;
    p.current=-1;
    if(applyProgramStep(p,-1)!=4)return 5;
    p.current=99;
    if(applyProgramStep(p,1)!=0)return 6;
    const int calls=p.calls;
    p.count=0;if(applyProgramStep(p,1)!=-1||p.calls!=calls)return 7;
    p.count=1;if(applyProgramStep(p,-1)!=-1||p.calls!=calls)return 8;
    p.count=5;if(applyProgramStep(p,0)!=-1||p.calls!=calls)return 9;
    ProgramQueue queue;
    if(!queue.empty()||queue.front()!=0||queue.push(0))return 10;
    if(!queue.push(1)||!queue.push(-1)||!queue.push(1))return 11;
    if(queue.front()!=1)return 12;
    queue.pop();if(queue.front()!=-1)return 13;
    queue.pop();if(queue.front()!=1)return 14;
    queue.pop();if(!queue.empty())return 15;
    for(int i=0;i<32;++i)if(!queue.push(i%2?1:-1))return 16;
    if(queue.push(1))return 17;
    for(int i=0;i<32;++i){if(queue.front()!=(i%2?1:-1))return 18;queue.pop();}
    if(!queue.empty())return 19;
    queue.push(-1);queue.clear();if(!queue.empty())return 20;
    p.count=5;p.current=0;
    if(directProgramCommand(0)!=2||directProgramCommand(4)!=6||directProgramCommand(-1)!=0)return 21;
    if(directProgramCommand(std::numeric_limits<int>::max())!=0)return 22;
    if(applyProgramCommand(p,directProgramCommand(3))!=3||p.current!=3)return 23;
    if(applyProgramCommand(p,-1)!=2||p.current!=2)return 24;
    const int before=p.calls;
    if(applyProgramCommand(p,directProgramCommand(5))!=-1||applyProgramCommand(p,programNamesRequest)!=-1||p.calls!=before)return 25;
    p.count=1;if(applyProgramCommand(p,directProgramCommand(0))!=-1||p.calls!=before)return 26;
    if(queue.push(programNamesRequest)||!queue.push(directProgramCommand(3))||!queue.push(-1))return 27;
    if(queue.front()!=5)return 28;
    queue.pop();
    if(queue.front()!=-1)return 29;
    if(programPageStart(128,13)!=0||programPageStart(128,127)!=112||programPageStart(0,0)!=0)return 30;
    if(programPageLength(128,112)!=16||programPageLength(129,128)!=1||programPageLength(128,128)!=0||programPageLength(128,-1)!=0)return 31;
    if(programPageLength(std::numeric_limits<int>::max(),std::numeric_limits<int>::max()-1)!=1)return 32;
    // Current index and name must be one consistent IPC snapshot, separate
    // from the browser's paged names. Simulate the worker/host atomics.
    Shared shared{};
    auto read=[](int32_t& field){return field;};
    auto write=[](int32_t& field,int32_t value){field=value;};
    CurrentProgram source,received;
    source.count=128;source.index=13;
    const char text[]="Warm Pad \xc3\xa9";
    std::memcpy(source.name.data(),text,sizeof(text));
    publishCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,source,read,write);
    if(!readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read)
       ||received.count!=128||received.index!=13||received.name!=source.name)return 33;
    // Switch to an unnamed patch; the old name must disappear.
    source.index=14;source.name.fill(0);
    publishCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,source,read,write);
    if(!readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read)
       ||received.index!=14||received.name[0]!=0)return 34;
    // A named single program can still be displayed even without a browser.
    source.count=1;source.index=0;source.name[0]='A';
    publishCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,source,read,write);
    if(!readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read)
       ||received.count!=1||received.index!=0||received.name[0]!='A')return 35;
    source.count=0;source.index=0;
    publishCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,source,read,write);
    if(!readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read)
       ||received.index!=-1||received.name[0]!=0)return 36;
    shared.currentProgramName.sequence=7;
    if(readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read))return 37;
    shared.currentProgramName.sequence=8;
    auto interrupted=[&](int32_t& field){
        if(&field==&shared.currentProgramName.words[0])shared.currentProgramName.sequence=10;
        return field;
    };
    if(readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,interrupted))return 38;
    // Sequence rollover and non-terminated input must remain bounded.
    shared.currentProgramName.sequence=0x7ffffffe;
    source.count=2;source.index=1;source.name.fill('Z');
    publishCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,source,read,write);
    if(shared.currentProgramName.sequence!=0
       ||!readCurrentProgram(shared.programCount,shared.programIndex,shared.currentProgramName,received,read)
       ||received.index!=1||received.name.front()!='Z'||received.name.back()!=0)return 39;
    return 0;
}
