#pragma once
#include "Bridge.h"
#include "ControlValues.h"
#include "PresetGesture.h"
#include "Catalog.h"
#include "MidiRouting.h"
#include "AudioRouting.h"
#include "LiveLayout.h"
#include "Metronome.h"
#include <map>
#include <array>
namespace tr {
struct MidiRoute {
    String identifier,name; // Empty identifier means every enabled input.
    int channel=0; // 0 = all MIDI channels
    MidiSourceToken source=anyMidiSource;
};
struct OutputRoute {
    int first=masterOutputRoute; // Physical left channel; -1 = master bus.
    String deviceType,deviceName;
};
struct OutputLayout {
    String deviceType,deviceName;
    StringArray names;
    std::vector<int> active;
    OutputRoute masterSelection; // -1 = automatic first complete pair.
    int masterFirst=masterOutputRoute; // Resolved physical pair, or no output.
    bool sameDevice(const OutputRoute& route) const {
        return route.deviceType==deviceType&&route.deviceName==deviceName;
    }
    int resolveMaster(const OutputRoute& route) const {
        return resolveMasterPair(active,route.first,sameDevice(route));
    }
    void assignMaster(const OutputRoute& route){
        masterSelection=route;
        masterFirst=resolveMaster(route);
    }
    bool directUsesPair(const OutputRoute& route,int first) const {
        return first>=0&&route.first==first&&sameDevice(route);
    }
    int indexFor(const OutputRoute& route,int callbackChannels=-1) const {
        if(route.first!=masterOutputRoute&&(route.deviceType!=deviceType||route.deviceName!=deviceName))return -1;
        return laneOutputPairIndex(active,masterFirst,route.first,callbackChannels);
    }
    bool reserved(const OutputRoute& route) const {
        return route.first!=masterOutputRoute&&route.first==masterFirst
            &&route.deviceType==deviceType&&route.deviceName==deviceName;
    }
};
class Engine final:public AudioIODeviceCallback,private MidiInputCallback {
public:
    using Chain=std::array<std::unique_ptr<Bridge>,effects+1>;
    struct Slot {
        Chain chain;
        std::atomic<float> gain{defaultVolumeGain},peak{0},pan{0};
        MidiRoute route; // Message thread writes while holding mutex; audio reads token/channel under mutex.
        bool routePanic=false;
        OutputRoute output; // Protected by rack mutex; message-thread writes only.
        std::atomic<bool> mute{false},solo{false};
        float audio[2][maxFrames]{};
        MidiPacket messages[maxMidi]{};
        int count=0;
    };
    Engine();
    ~Engine() override;
    void audioDeviceAboutToStart(AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceIOCallbackWithContext(const float* const*,int,float* const*,int,int,const AudioIODeviceCallbackContext&) override;
    void load(int slot,int position,const File&,Bits,const String& id={});
    void remove(int slot,int position);
    void move(int slot,int from,int to);
    void maintenance();
    bool queuePatch(int slot,bool forward);
    MidiRoute makeMidiRoute(const String& identifier,const String& name,int channel);
    void setMidiRoute(int slot,const MidiRoute&);
    OutputLayout getOutputLayout();
    bool setOutputRoute(int slot,const OutputRoute&);
    bool setMasterOutputRoute(const OutputRoute&);
    void restoreMasterOutputRoute(const OutputRoute&);
    void releaseMidiDevice(const String& identifier);
    void toggleBypass(int slot,int position);
    void panic(){panicRequested.store(true);}
    // Metronome has its own physical stereo output, independent of lane reservations.
    struct ClickSettings {
        ClickMeter meter;
        OutputRoute output;
        std::array<String,clickSounds> paths;
        std::array<bool,clickSounds> loaded{};
    };
    ClickSettings getClickSettings();
    void setClickMeter(ClickMeter);
    void setClickOutput(const OutputRoute&);
    bool setClickSound(int,const File&);
    void loadClickPreferences();
    void saveClickPreferences();
    std::atomic<bool> clickEnabled{false};
    std::atomic<float> clickGain{.35f},clickPan{0.f};
    std::atomic<uint32_t> clickFlash{0};
    std::atomic<int> clickFlashDuration{60};
    AudioDeviceManager devices;
    std::array<Slot,slots> rack;
    // The master bus uses positions 1..effects, with no instrument at position 0.
    Chain masterChain;
    Chain& chainFor(int lane){return lane==slots?masterChain:rack[(size_t)lane].chain;}
    std::atomic<float> master{defaultVolumeGain},masterPeak{0};
    std::atomic<bool> masterFxBypass{false},masterMuted{false};
    std::atomic<int> rate{48000}, block{256};
    std::atomic<bool> running{false}, snapshotPaused{false}, externalClock{false}, playing{false}, resetClock{false};
    std::atomic<float> bpm{120}, actualBpm{120}, cpu{0};
    std::atomic<bool> actualPlaying{false}, clockLocked{false};
    std::atomic<uint32_t> dropouts{0}, workerMisses{0};
    std::array<std::atomic<int>,learnTargets> mappings;
    std::atomic<int> learnTarget{-1}, lastLearned{-1};
    CriticalSection mutex;
    String deviceError;
private:
    OutputLayout outputLayout; // Rebuilt only during device start/stop.
    float masterAudio[2][maxFrames]{};
    MidiPacket masterMessages[maxMidi]{};
    bool masterMidiPanic=false; // Under the rack mutex.
    Clock clock;
    Metronome metronome;
    ClickSettings clickSettings;
    bool clickReset=true;
    float clickAudio[2][maxFrames]{};
    bool previousInternalPlaying=false;
    bool handleCC(int channel,int cc,int value);
    // Device identifiers are resolved to tokens only outside the audio thread.
    CriticalSection midiMutex;
    std::map<String,MidiSourceToken> midiSourceTokens;
    MidiSourceToken nextMidiSource=1;
    MidiSourceToken tokenForLocked(const String&);
    MidiIngress midiIngress;
    MidiIngressBlock incomingMidi{};
    void handleIncomingMidiMessage(MidiInput*,const MidiMessage&) override;
    std::atomic<bool> panicRequested{false};
};
class RackView final:public Component,private Timer {
public:
    RackView();
    ~RackView() override;
    void paint(Graphics&) override;
    void resized() override;
    std::function<void()> onToggleFullScreen;
private:
    struct Row {
        Label index, gainLabel, channelLabel, outputLabel, panLabel;
        TextButton instrument{"+ Instrument"},fx{"FX 0/4"};
        TextButton channel{"All inputs\nOmni"},output{"Master"};
        TextButton mute{"Mute"},solo{"Solo"},patchPrev{"Prev"},patchNext{"Next"},patchPicker{"Patches"};
        Slider gain,pan;
        juce::Rectangle<int> meter;
    };
    class Skin;
    std::unique_ptr<Skin> skin;
    TooltipWindow tooltips{nullptr,700};
    Engine engine;
    Catalog catalog;
    std::array<Row,slots> rows;
    TextButton optionsButton{"Options"}, panicButton{"Panic"};
    class LogoButton final:public Button {
    public:
        LogoButton();
        void paintButton(Graphics&,bool,bool) override;
    private:
        Image logo;
    };
    LogoButton heading;
    Component::SafePointer<Component> aboutPage;
    void showAbout();
    class CpuMeter final:public Component,public SettableTooltipClient {
    public:
        CpuMeter();
        void update(double,bool);
        void paint(Graphics&) override;
        void mouseEnter(const MouseEvent&) override;
    private:
        double percent=0;
        bool running=false;
        uint32 lastTipUpdate=0;
        void refreshTooltip();
    };
    CpuMeter cpuMeter;
    Label subheading, deviceStatus, masterLabel, activity, tempoLabel, presetLabel, operationStatus;
    Slider tempo,clickVolume;
    Label clickVolumeLabel;
    TextEditor tempoValue;
    bool tempoEntryDirty=false;
    void updateTempoEntry(double);
    void commitTempoEntry();
    TextButton play{"Play"}, stop{"Stop"}, sync{"MIDI clock"}, tap{"Tap"}, clickButton{"Metronome"}, saveRack{"Save rack"}, openRack{"Open rack"};
    class RackPresetButton final:public TextButton,private Timer {
    public:
        ~RackPresetButton() override{stopTimer();}
        std::function<void()> onContext;
        void mouseDown(const MouseEvent&) override;
        void mouseDrag(const MouseEvent&) override;
        void mouseUp(const MouseEvent&) override;
    private:
        void timerCallback() override;
        void showContext();
        PresetGesture gesture;
    };
    std::array<RackPresetButton,rackPresetCount> presets;
    juce::Rectangle<int> tempoPanel,presetPanel;
    bool presetPromptOpen=false;
    double lastTap=0;
    int activePreset=-1;
    struct PendingRack;
    std::unique_ptr<PendingRack> pendingRack;
    File pendingSave;
    double operationStart=0;
    int pendingPreset=-1;
    String operationMessage;
    void syncControls();
    void showMidiRouteMenu(int lane);
    void showOutputRouteMenu(int lane);
    void showMasterOutputMenu();
    void updateMasterOutputButton(const OutputLayout&);
    void updateOutputRouteButton(int lane,const OutputLayout&);
    void refreshMidiInputs();
    void updateMidiRouteButton(int lane);
    Array<MidiDeviceInfo> midiInputs;
    StringArray enabledMidiInputs;
    int midiRefreshTicks=0;
    bool midiInputsInitialised=false;
    void chooseRackFile(bool save);
    void beginSave(File,int preset=-1);
    void completeSave();
    void beginRecall(File,int preset=-1);
    void completeRecall();
    void setBusy(bool);
    void showRackPresetMenu(int);
    void requestPresetSave(int);
    void requestPresetClear(int);
    void learnMenu();
    class ClickSettingsView;
    Component::SafePointer<Component> clickSettingsView;
    void showClickSettings();
    // A separate lightweight timer avoids increasing plug-in maintenance frequency.
    class ClickLamp final:public Timer {
    public:
        explicit ClickLamp(RackView& v):view(v){}
        void timerCallback() override;
        RackView& view;
    } clickLamp{*this};
    void showBrowser(int,int);
    static File presetFile(int);
    Slider master;
    Label masterTitle, masterOutputLabel;
    TextButton masterFx{"Master FX 0/4"},masterMute{"MASTER MUTE"},masterOutput{"Auto"};
    juce::Rectangle<int> masterMeter,masterPanel;
    TextButton& pluginButton(int lane,int position){return lane==slots?masterFx:(position==0?rows[(size_t)lane].instrument:rows[(size_t)lane].fx);}
    std::unique_ptr<FileChooser> chooser;
    void timerCallback() override;
    void pluginMenu(int,int);
    void fxMenu(int lane);
    class PresetBrowser;
    Component::SafePointer<Component> presetBrowser;
    void showPresetBrowser(int lane);

    void browse(int,int);
    void chooseArchitecture(int,int,File);
    class OptionsOverlay;
    std::unique_ptr<OptionsOverlay> optionsOverlay;
    bool showStats=true,showCpuMeter=true,roundTapTempo=false;
    void applyStatVisibility();
    void saveUiPreferences();
    void showOptions();
    void closeOptions();
    void handleOptionsChoice(int);
    void showSettings();
    void showScanPaths();
};
}
