#pragma once
namespace tr {
// One pointer gesture yields at most one action. A hold or context press
// consumes the gesture before the menu is presented, suppressing recall on up.
constexpr int presetHoldMilliseconds=600;
constexpr int presetDragThreshold=12;
enum class PresetGestureAction { none, recall, menu };
class PresetGesture {
public:
    PresetGestureAction begin(bool context){
        armed=!context;
        return context?PresetGestureAction::menu:PresetGestureAction::none;
    }
    void cancel(){armed=false;}
    bool move(int distance,bool inside){
        if(distance>presetDragThreshold||!inside)cancel();
        return armed;
    }
    PresetGestureAction hold(){
        if(!armed)return PresetGestureAction::none;
        cancel();return PresetGestureAction::menu;
    }
    PresetGestureAction release(bool inside){
        const bool recall=armed&&inside;
        cancel();return recall?PresetGestureAction::recall:PresetGestureAction::none;
    }
private:
    bool armed=false;
};
}
