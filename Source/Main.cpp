#include "Rack.h"
#include "Worker.h"
#include "Catalog.h"
#include "BinaryData.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <shobjidl.h>
namespace tr {
namespace {
Image applicationIcon(){
    return ImageCache::getFromMemory(BinaryData::app_icon_png,BinaryData::app_icon_pngSize);
}
}

class MainWindow final:public DocumentWindow {
public:
    MainWindow():DocumentWindow(hostBits()==Bits::x86?"TouchRack (x86)":"TouchRack",Colour(0xff101019),allButtons){
        setUsingNativeTitleBar(true);setResizable(true,true);
        setIcon(applicationIcon());
        setResizeLimits(1000,670,3840,2160);
        auto* rack=new RackView();
        rack->onToggleFullScreen=[this]{toggleStageFullscreen();};
        setContentOwned(rack,true);
        auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        auto bounds=display?display->userArea:juce::Rectangle<int>(0,0,1280,860);
        centreWithSize(jmax(1000,jmin(1280,bounds.getWidth())),jmax(670,jmin(860,bounds.getHeight())));setVisible(true);
    }
    ~MainWindow() override{
        if(Desktop::getInstance().getKioskModeComponent()==this)leaveStageFullscreen();
    }
    void closeButtonPressed() override {JUCEApplicationBase::quit();}
    bool keyPressed(const KeyPress& key) override{
        if(key.getKeyCode()==KeyPress::F11Key){toggleStageFullscreen();return true;}
        return DocumentWindow::keyPressed(key);
    }
private:
    String previousWindowState;
    void markFullscreenForShell(bool enabled){
        // Inform Explorer that this is a fullscreen application, rather than
        // globally hiding the user's taskbar or placing an always-on-top
        // window above plug-in editors.
        if(auto* peer=getPeer()){
            ITaskbarList2* taskbar=nullptr;
            if(SUCCEEDED(CoCreateInstance(CLSID_TaskbarList,nullptr,CLSCTX_INPROC_SERVER,
                                         IID_ITaskbarList2,reinterpret_cast<void**>(&taskbar)))&&taskbar){
                if(SUCCEEDED(taskbar->HrInit()))
                    taskbar->MarkFullscreenWindow(static_cast<HWND>(peer->getNativeHandle()),enabled?TRUE:FALSE);
                taskbar->Release();
            }
        }
    }
    void toggleStageFullscreen(){
        auto& desktop=Desktop::getInstance();
        if(desktop.getKioskModeComponent()==this){leaveStageFullscreen();return;}
        previousWindowState=getWindowStateAsString();
        auto* display=desktop.getDisplays().getDisplayForRect(getBounds());
        const auto target=display?display->totalArea:getBounds();
        if(isFullScreen())setFullScreen(false); // leave ordinary Windows maximisation
        setUsingNativeTitleBar(false);
        setTitleBarHeight(0);
        setResizable(false,false);
        setResizeLimits(1,1,32767,32767);
        desktop.setKioskModeComponent(this,false);
        // Kiosk mode should use the full monitor, not its taskbar-reduced work area.
        // Retain the monitor chosen before the title-bar peer was recreated.
        if(getBounds()!=target)setBounds(target);
        markFullscreenForShell(true);
        toFront(true);
    }
    void leaveStageFullscreen(){
        markFullscreenForShell(false);
        Desktop::getInstance().setKioskModeComponent(nullptr);
        setTitleBarHeight(26);
        setUsingNativeTitleBar(true);
        setResizable(true,true);
        setResizeLimits(1000,670,3840,2160);
        restoreWindowStateFromString(previousWindowState);
    }
};
// One notification-area icon per visible host instance, never per scan or
// bridged plug-in worker. Clicking it just restores the live rack window.
class TrayIcon final:public SystemTrayIconComponent {
public:
    explicit TrayIcon(MainWindow& rack):window(&rack){
        const auto icon=ImageCache::getFromMemory(BinaryData::app_icon_small_png,BinaryData::app_icon_small_pngSize);
        setIconImage(icon,Image());
        setIconTooltip(hostBits()==Bits::x86?"TouchRack (x86)":"TouchRack");
    }
    void mouseDown(const MouseEvent& event) override{
        if(event.mods.isLeftButtonDown())
            if(auto* rack=window.getComponent()){
                rack->setMinimised(false);
                rack->setVisible(true);
                rack->toFront(true);
            }
    }
private:
    Component::SafePointer<MainWindow> window;
};
class Application final:public JUCEApplication {
    std::unique_ptr<MainWindow> main;
    std::unique_ptr<TrayIcon> tray;
    std::unique_ptr<Worker> worker;
public:
    const String getApplicationName() override{return "TouchRack";}
    const String getApplicationVersion() override{return "0.6.6";}
    bool moreThanOneInstanceAllowed() override{return true;}
    void initialise(const String& commandLine) override{
        auto args=StringArray::fromTokens(commandLine,true);args.removeEmptyStrings();args.trim();
        for(auto& arg:args)arg=arg.unquoted();
        if(args.size()==3&&args[0]=="--scan"){scanPlugin(File(args[1]),File(args[2]));quit();return;}
        if(args.size()==3&&args[0]=="--worker"){worker=std::make_unique<Worker>(args[1],File(args[2]));return;}
        main=std::make_unique<MainWindow>();
        tray=std::make_unique<TrayIcon>(*main);
    }
    void shutdown() override{tray.reset();main.reset();worker.reset();}
};
}
START_JUCE_APPLICATION(tr::Application)
