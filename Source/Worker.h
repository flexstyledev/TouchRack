#pragma once
#include "Bridge.h"
namespace tr {
class Worker final : private Timer, private Thread {
public:
    Worker(const String& key,const File& path);
    ~Worker() override;
private:
    void run() override;
    void timerCallback() override;
    void fail(const String&);
    bool prepare(int rate,int block);
    void refreshPrograms();
    double lastProgramRefresh=0;
    class EditorWindow;
    class Playhead final:public AudioPlayHead {
    public:
        Transport transport;
        int rate=48000;
        Optional<PositionInfo> getPosition() const override {
            PositionInfo info;
            info.setBpm(transport.bpm);info.setPpqPosition(transport.ppq);
            info.setTimeInSamples(transport.samples);info.setIsPlaying(transport.playing!=0);
            info.setTimeSignature(AudioPlayHead::TimeSignature{4,4});
            info.setTimeInSeconds((double)transport.samples/jmax(1,rate));
            info.setPpqPositionOfLastBarStart(std::floor(transport.ppq/4)*4); return info;
        }
    } playhead;
    File stateFile;
    Channel channel;
    Handle parent;
    AudioPluginFormatManager formats;
    std::unique_ptr<AudioPluginInstance> plugin;
    std::unique_ptr<EditorWindow> editor;
    CriticalSection processorLock;
    AudioBuffer<float> scratch;
    MidiBuffer midi;
    int channels=2, inputs=0, outputs=2;
};
}
