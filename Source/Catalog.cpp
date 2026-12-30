#include "Catalog.h"
#include "CatalogPreferences.h"
namespace tr {
File appFolder(){
    auto folder=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Flexstyle").getChildFile(profileFolder(hostBits()));
    folder.createDirectory();return folder;
}
void scanPlugin(const File& file,const File& output){
    AudioPluginFormatManager formats;formats.addDefaultFormats();
    XmlElement result("Plugins");
    for(int i=0;i<formats.getNumFormats();++i){
        auto* f=formats.getFormat(i);
        if(!f->fileMightContainThisPluginType(file.getFullPathName()))continue;
        OwnedArray<PluginDescription> found;f->findAllTypesForFile(found,file.getFullPathName());
        for(auto* d:found)result.addChildElement(d->createXml().release());
    }
    result.writeTo(output);
}
namespace {
String entryKey(const CatalogEntry& e){
    return String::fromUTF8(catalogPluginKey(e.file.getFullPathName().toLowerCase().toStdString(),
        e.bits==Bits::x86?32:64,e.description.createIdentifierString().toStdString()).c_str());
}
void saveError(){
    AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"Could not save preferences",
        "TouchRack could not save the plug-in catalog. Check the application data folder permissions and try again.");
}
}
Array<File> Catalog::defaultFolders(){
    Array<File> result;
    auto defaults=[&result](const char* env,const String& path){
        auto base=SystemStats::getEnvironmentVariable(env,{});
        if(base.isNotEmpty())result.addIfNotAlreadyThere(File(base).getChildFile(path));
    };
    defaults("CommonProgramFiles","VST3");defaults("CommonProgramFiles(x86)","VST3");
    defaults("ProgramFiles","VstPlugins");defaults("ProgramFiles","Steinberg/VstPlugins");
    defaults("ProgramFiles(x86)","VstPlugins");defaults("ProgramFiles(x86)","Steinberg/VstPlugins");
    defaults("LOCALAPPDATA","Programs/Common/VST3");
    return result;
}
Catalog::Catalog():Thread("TouchRack plug-in scanner"),roots(defaultFolders()){
    if(auto xml=XmlDocument::parse(appFolder().getChildFile("plugins.xml"))){
        if(xml->hasTagName("Catalog")){
            if(xml->getBoolAttribute("pathsConfigured",false))roots.clear();
            for(auto* e:xml->getChildIterator()){
                if(e->hasTagName("Folder")&&e->getStringAttribute("path").isNotEmpty())roots.addIfNotAlreadyThere(File(e->getStringAttribute("path")));
                else if(e->hasTagName("Hidden")&&e->getStringAttribute("key").isNotEmpty())hiddenKeys.addIfNotAlreadyThere(e->getStringAttribute("key"));
                else if(e->hasTagName("Entry")){
                    CatalogEntry item;
                    item.file=File(e->getStringAttribute("path"));item.bits=e->getIntAttribute("bits")==32?Bits::x86:Bits::x64;
                    if(auto* d=e->getFirstChildElement();d&&item.description.loadFromXml(*d))cache.push_back(item);
                }
            }
            status=String((int)cache.size())+" indexed plug-ins";
        }
    }else scan();
}
Catalog::~Catalog(){signalThreadShouldExit();stopThread(4000);}
void Catalog::scan(){if(!isThreadRunning())startThread(Thread::Priority::low);}
bool Catalog::addFolder(const File& f){
    if(!f.isDirectory())return false;
    const ScopedLock guard(lock);
    if(roots.contains(f))return true;
    auto previous=roots;
    roots.add(f);
    if(save())return true;
    roots=previous;return false;
}
bool Catalog::removeFolder(const File& f){
    const ScopedLock guard(lock);
    auto previous=roots;
    roots.removeFirstMatchingValue(f);
    if(save())return true;
    roots=previous;return false;
}
bool Catalog::restoreDefaultFolders(){
    const ScopedLock guard(lock);
    auto previous=roots;roots=defaultFolders();
    if(save())return true;
    roots=previous;return false;
}
Array<File> Catalog::folders(){const ScopedLock guard(lock);return roots;}
bool Catalog::setHidden(const CatalogEntry& item,bool hidden){
    const ScopedLock guard(lock);
    auto key=entryKey(item);
    auto previous=hiddenKeys;
    if(hidden)hiddenKeys.addIfNotAlreadyThere(key);
    else hiddenKeys.removeString(key);
    if(!save()){hiddenKeys=previous;return false;}
    ++generation;return true;
}
std::vector<CatalogEntry> Catalog::entries(){
    const ScopedLock guard(lock);
    auto result=cache;
    for(auto& e:result)e.hidden=hiddenKeys.contains(entryKey(e));
    return result;
}
String Catalog::progress(){const ScopedLock guard(lock);return status;}
bool Catalog::save(){
    XmlElement xml("Catalog");
    xml.setAttribute("pathsConfigured",true);
    for(auto& r:roots)xml.createNewChildElement("Folder")->setAttribute("path",r.getFullPathName());
    for(auto& key:hiddenKeys)xml.createNewChildElement("Hidden")->setAttribute("key",key);
    for(auto& item:cache){
        auto* e=xml.createNewChildElement("Entry");e->setAttribute("path",item.file.getFullPathName());
        e->setAttribute("bits",item.bits==Bits::x86?32:64);e->addChildElement(item.description.createXml().release());
    }
    return xml.writeTo(appFolder().getChildFile("plugins.xml"));
}
void Catalog::collect(const File& directory,Array<File>& list,int depth){
    if(depth>20||threadShouldExit()||!directory.isDirectory())return;
    for(auto& f:directory.findChildFiles(File::findFilesAndDirectories,false)){
        if(threadShouldExit())return;
        if(f.hasFileExtension("vst3")){list.addIfNotAlreadyThere(f);continue;}
        if(f.isDirectory()){if(!f.isSymbolicLink())collect(f,list,depth+1);continue;}
#if JUCE_PLUGINHOST_VST
        if(f.hasFileExtension("dll"))list.addIfNotAlreadyThere(f);
#endif
    }
}
bool Catalog::probe(const File& file,Bits bits,std::vector<CatalogEntry>& found){
    auto exe=workerExecutable(bits);
    if(!exe.existsAsFile())return false;
    auto out=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("TouchRack-scan",".xml",false);
    ChildProcess child;
    StringArray args{exe.getFullPathName(),"--scan",file.getFullPathName(),out.getFullPathName()};
    if(!child.start(args,0))return false;
    auto start=Time::getMillisecondCounterHiRes();
    while(child.isRunning()&&!threadShouldExit()&&Time::getMillisecondCounterHiRes()-start<15000)Thread::sleep(50);
    if(child.isRunning()){child.kill();child.waitForProcessToFinish(1000);out.deleteFile();return false;}
    auto xml=XmlDocument::parse(out);out.deleteFile();
    if(!xml||child.getExitCode()!=0)return false;
    for(auto* e:xml->getChildIterator()){
        CatalogEntry entry;entry.file=file;entry.bits=bits;
        if(entry.description.loadFromXml(*e))found.push_back(entry);
    }
    return true;
}
void Catalog::run(){
    Array<File> folders,files;
    {const ScopedLock guard(lock);folders=roots;status="Discovering plug-ins...";}
    for(auto& f:folders)collect(f,files,0);
    std::vector<CatalogEntry> found;
    int failures=0,done=0;
    for(auto& f:files){
        if(threadShouldExit())break;
        {const ScopedLock guard(lock);status="Scanning "+String(++done)+"/"+String(files.size())+" | "+f.getFileName();}
        auto architectures=pluginArchitectures(f);
        if(architectures.empty()){++failures;continue;}
        for(auto b:architectures)if(!threadShouldExit()&&canHostPlugin(hostBits(),b)&&!probe(f,b,found))++failures;
    }
    const ScopedLock guard(lock);
    if(threadShouldExit()){status="Scan canceled | existing index retained";return;}
    std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.description.name.compareIgnoreCase(b.description.name)<0;});
    cache=std::move(found);++generation;
    const bool saved=save();
    status=String((int)cache.size())+" indexed | "+String(failures)+" skipped/failed"+(saved?String():String(" | Could not save index"));
}
Browser::Browser(Catalog& c,bool inst,std::function<void(CatalogEntry)> callback,std::function<void()> browse)
    :catalog(c),instrument(inst),onSelect(std::move(callback)),onBrowse(std::move(browse)){
    query.setTextToShowWhenEmpty("Search by name, vendor or format",Colours::grey);
    query.setFont(Font(19.f));query.onTextChange=[this]{refresh();};
    list.setModel(this);
    addAndMakeVisible(query);addAndMakeVisible(list);list.setRowHeight(54);
    for(auto* b:{&use,&rescan,&cancel,&add,&manual,&showHidden,&hide})addAndMakeVisible(*b);
    showHidden.setClickingTogglesState(true);
    showHidden.onClick=[this]{showHidden.setButtonText(showHidden.getToggleState()?"Show Hidden: On":"Show Hidden: Off");refresh();};
    hide.onClick=[this]{toggleHidden();};
    list.getViewport()->setScrollOnDragMode(Viewport::ScrollOnDragMode::all);
    addAndMakeVisible(status);status.setFont(Font(15.f));
    use.onClick=[this]{select(list.getSelectedRow());};
    rescan.onClick=[this]{catalog.scan();};cancel.onClick=[this]{catalog.cancel();};
    add.onClick=[this]{addFolder();};
    manual.onClick=[this]{auto callback=onBrowse; if(auto* w=findParentComponentOfClass<DialogWindow>())w->exitModalState(0);MessageManager::callAsync(callback);};
    refresh();startTimerHz(3);setSize(810,600);
}
Browser::~Browser(){stopTimer();list.setModel(nullptr);}
void Browser::resized(){
    auto a=getLocalBounds().reduced(12);query.setBounds(a.removeFromTop(48));
    auto filters=a.removeFromTop(54);
    showHidden.setBounds(filters.removeFromLeft(filters.getWidth()/2).reduced(3));
    hide.setBounds(filters.reduced(3));
    status.setBounds(a.removeFromBottom(30));auto bottom=a.removeFromBottom(52);
    for(auto* b:{&use,&rescan,&cancel,&add,&manual})b->setBounds(bottom.removeFromLeft(bottom.getWidth()/(b==&use?5:b==&rescan?4:b==&cancel?3:b==&add?2:1)).reduced(3));
    list.setBounds(a.reduced(0,8));
}
void Browser::refresh(){
    auto selection=list.getSelectedRow();
    String selected=(selection>=0&&selection<(int)filtered.size())?entryKey(filtered[(size_t)selection]):String();
    filtered.clear();seenRevision=catalog.revision();auto q=query.getText().trim();
    for(auto& e:catalog.entries()){
        auto text=e.description.name+" "+e.description.manufacturerName+" "+e.description.pluginFormatName+" "+(e.bits==Bits::x86?"32-bit":"64-bit");
        if(canHostPlugin(hostBits(),e.bits)&&catalogPluginVisible(e.description.isInstrument==instrument,q.isEmpty()||text.containsIgnoreCase(q),e.hidden,showHidden.getToggleState()))filtered.push_back(std::move(e));
    }
    list.updateContent();list.deselectAllRows();
    if(selected.isNotEmpty())for(int i=0;i<(int)filtered.size();++i)
        if(entryKey(filtered[(size_t)i])==selected){list.selectRow(i);break;}
    list.repaint();updateSelection();
}
void Browser::selectedRowsChanged(int){updateSelection();}
void Browser::updateSelection(){
    auto row=list.getSelectedRow();
    const bool valid=row>=0&&row<(int)filtered.size();
    use.setEnabled(valid);hide.setEnabled(valid);
    hide.setButtonText(valid&&filtered[(size_t)row].hidden?"Unhide selected":"Hide selected");
}
void Browser::toggleHidden(){
    auto row=list.getSelectedRow();
    if(row<0||row>=(int)filtered.size())return;
    const auto& item=filtered[(size_t)row];
    if(!catalog.setHidden(item,!item.hidden)){saveError();return;}
    refresh();
}
void Browser::timerCallback(){
    auto scanning=catalog.scanning();rescan.setEnabled(!scanning);cancel.setEnabled(scanning);add.setEnabled(!scanning);
    status.setText(catalog.progress(),dontSendNotification);if(seenRevision!=catalog.revision())refresh();
}
void Browser::paintListBoxItem(int row,Graphics& g,int w,int h,bool selected){
    if(row<0||row>=(int)filtered.size())return;
    auto& e=filtered[(size_t)row];g.fillAll(selected?Colour(0xff245868):Colour(e.hidden?0xff30263d:(row%2?0xff1b2938:0xff223144)));
    g.setColour(Colours::white);g.setFont(Font(19.f));g.drawFittedText(e.description.name+(e.hidden?"  [Hidden]":""),12,3,w-24,25,Justification::centredLeft,1);
    g.setColour(Colour(0xffb4c5d5));g.setFont(Font(14.f));
    g.drawFittedText(e.description.manufacturerName+" | "+e.description.pluginFormatName+" | "+(e.bits==Bits::x86?"32-bit":"64-bit"),12,28,w-24,h-30,Justification::centredLeft,1);
}
void Browser::listBoxItemDoubleClicked(int row,const MouseEvent&){select(row);}
void Browser::returnKeyPressed(int row){select(row);}
void Browser::select(int row){
    if(row<0||row>=(int)filtered.size())return;
    auto item=filtered[(size_t)row];auto callback=onSelect;
    if(auto* w=findParentComponentOfClass<DialogWindow>())w->exitModalState(0);
    MessageManager::callAsync([callback,item]{callback(item);});
}
void Browser::addFolder(){
    if(chooser)return;chooser=std::make_unique<FileChooser>("Add plug-in folder");
    auto safe=Component::SafePointer<Browser>(this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,[safe](const FileChooser& c){
        auto folder=c.getResult();
        MessageManager::callAsync([safe,folder]{if(safe){safe->chooser.reset();if(folder.isDirectory()){if(safe->catalog.addFolder(folder))safe->catalog.scan();else saveError();}}});
    });
}
ScanPathsEditor::ScanPathsEditor(Catalog& c):catalog(c){
    info.setFont(Font(16.f));info.setJustificationType(Justification::centredLeft);
    info.setText("Changes are saved immediately. Use Scan / refresh in the plug-in browser to update the list.",dontSendNotification);
    list.setModel(this);
    addAndMakeVisible(info);addAndMakeVisible(list);list.setRowHeight(58);
    list.getViewport()->setScrollOnDragMode(Viewport::ScrollOnDragMode::all);
    for(auto* b:{&add,&remove,&defaults,&close})addAndMakeVisible(*b);
    add.onClick=[this]{chooseFolder();};
    remove.onClick=[this]{
        auto row=list.getSelectedRow();
        if(row>=0&&row<paths.size()){
            if(catalog.removeFolder(paths[row]))refresh();else saveError();
        }
    };
    defaults.onClick=[this]{if(catalog.restoreDefaultFolders())refresh();else saveError();};
    close.onClick=[this]{if(auto* w=findParentComponentOfClass<DialogWindow>())w->exitModalState(0);};
    refresh();setSize(810,490);
}
ScanPathsEditor::~ScanPathsEditor(){list.setModel(nullptr);}
void ScanPathsEditor::refresh(){
    paths=catalog.folders();list.deselectAllRows();list.updateContent();list.repaint();
    selectedRowsChanged(-1);
}
void ScanPathsEditor::selectedRowsChanged(int row){remove.setEnabled(row>=0&&row<paths.size());}
void ScanPathsEditor::paintListBoxItem(int row,Graphics& g,int w,int h,bool selected){
    if(row<0||row>=paths.size())return;
    const auto path=paths[row];
    g.fillAll(selected?Colour(0xff245868):Colour(row%2?0xff1b2938:0xff223144));
    g.setColour(Colours::white);g.setFont(Font(17.f));
    g.drawFittedText(path.getFullPathName(),12,3,w-24,29,Justification::centredLeft,1);
    g.setColour(path.isDirectory()?Colour(0xffb4c5d5):Colour(0xffeac38c));g.setFont(Font(14.f));
    g.drawFittedText(path.isDirectory()?"Folder available":"Folder not found",12,32,w-24,h-34,Justification::centredLeft,1);
}
void ScanPathsEditor::resized(){
    auto a=getLocalBounds().reduced(12);
    info.setBounds(a.removeFromTop(52));
    auto bottom=a.removeFromBottom(55);
    for(auto* b:{&add,&remove,&defaults,&close})
        b->setBounds(bottom.removeFromLeft(bottom.getWidth()/(b==&add?4:b==&remove?3:b==&defaults?2:1)).reduced(3));
    list.setBounds(a.reduced(0,5));
}
void ScanPathsEditor::chooseFolder(){
    if(chooser)return;
    chooser=std::make_unique<FileChooser>("Add plug-in scan folder");
    auto safe=Component::SafePointer<ScanPathsEditor>(this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,[safe](const FileChooser& c){
        auto folder=c.getResult();
        MessageManager::callAsync([safe,folder]{
            if(!safe)return;
            safe->chooser.reset();
            if(folder.isDirectory()){
                if(safe->catalog.addFolder(folder))safe->refresh();else saveError();
            }
        });
    });
}
}
