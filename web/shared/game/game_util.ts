import { getDocumentSize } from "@shared/ui/grid";
import { msg, MyError } from "@shared/core/util";
import { Vec2 } from "@shared/core/vector";
import { UI, worldCanvas } from "./widget/core";

export function getUIFromId(id : string) : UI {
    for(const ui of worldCanvas.getUIMenus()){
        const ui2 = ui.getAllUI().find(x => x.id == id);
        if(ui2 != undefined){
            return ui2;
        }
    }

    throw new MyError();
}

export function updateRoot(ui : UI){
    const root = ui.getRootUI();
    root.setMinSize();
    root.layout(root.position, getDocumentSize());

    worldCanvas.requestUpdateCanvas();
}
