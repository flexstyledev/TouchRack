#pragma once
#include "Bridge.h"
#include <vector>
#include <functional>
namespace tr {
File appFolder();
struct CatalogEntry {
    PluginDescription description;
    File file;
    Bits bits=Bits::unknown;
    bool hidden=false; // Snapshot for browser filtering; not part of rack state.
};
void scanPlugin(const File& file,const File& output);
class Catalog final:private Thread {
public:
    Catalog();
    ~Catalog() override;
    void scan();
    void cancel(){signalThreadShouldExit();}
    bool scanning() const{return isThreadRunning();}
    bool addFolder(const File&);
    bool removeFolder(const File&);
    bool restoreDefaultFolders();
    Array<File> folders();
    bool setHidden(const CatalogEntry&,bool);
    std::vector<CatalogEntry> entries();
    String progress();
    uint32_t revision() const {return generation.load();}
private:
    void run() override;
    void collect(const File&,Array<File>&,int);
    bool probe(const File&,Bits,std::vector<CatalogEntry>&);
    bool save(); // Caller holds lock.
    static Array<File> defaultFolders();
    CriticalSection lock;
    std::vector<CatalogEntry> cache;
    Array<File> roots;
    StringArray hiddenKeys;
    String status;
    std::atomic<uint32_t> generation{0};
};
class Browser final:public Component,private ListBoxModel,private Timer {
public:
    Browser(Catalog&,bool instrument,std::function<void(CatalogEntry)>,std::function<void()>);
    ~Browser() override;
    void resized() override;
private:
    void refresh();
    void timerCallback() override;
    int getNumRows() override{return (int)filtered.size();}
    void paintListBoxItem(int,Graphics&,int,int,bool) override;
    void listBoxItemDoubleClicked(int,const MouseEvent&) override;
    void returnKeyPressed(int) override;
    void select(int);
    void selectedRowsChanged(int) override;
    void updateSelection();
    void toggleHidden();
    void addFolder();
    Catalog& catalog;
    bool instrument;
    std::function<void(CatalogEntry)> onSelect;
    std::function<void()> onBrowse;
    std::vector<CatalogEntry> filtered;
    uint32_t seenRevision=0;
    TextEditor query;
    ListBox list{"Plug-ins",nullptr};
    TextButton use{"Load selected"}, rescan{"Scan / refresh"}, cancel{"Cancel scan"}, add{"Add folder"}, manual{"Browse file"};
    TextButton showHidden{"Show Hidden: Off"}, hide{"Hide selected"};
    Label status;
    std::unique_ptr<FileChooser> chooser;
};
class ScanPathsEditor final:public Component,private ListBoxModel {
public:
    explicit ScanPathsEditor(Catalog&);
    ~ScanPathsEditor() override;
    void resized() override;
private:
    int getNumRows() override{return paths.size();}
    void paintListBoxItem(int,Graphics&,int,int,bool) override;
    void selectedRowsChanged(int) override;
    void refresh();
    void chooseFolder();
    Catalog& catalog;
    Array<File> paths;
    ListBox list{"Scan paths",nullptr};
    TextButton add{"Add folder"}, remove{"Remove selected"}, defaults{"Restore defaults"}, close{"Done"};
    Label info;
    std::unique_ptr<FileChooser> chooser;
};
}
