/** diagram・game・図形再生のポインターイベントと破棄を共有する。 */
import { Vec2 } from "@shared/core/vector";

export abstract class AbstractCanvas {
    /** 画面が所有する描画先。 */
    canvas : HTMLCanvasElement;
    /** 2D描画コンテキスト。 */
    ctx : CanvasRenderingContext2D;
    /** 押下位置。 */
    downPos : Vec2 = Vec2.zero();
    /** 現在の移動位置。 */
    movePos : Vec2 = Vec2.zero();
    /** ドラッグ開始時のUI位置。 */
    uiOrgPos : Vec2 = Vec2.zero();
    /** 操作中のポインター。 */
    pointerId : number = NaN;
    /** 押下後に移動したか。 */
    moved : boolean = false;
    /** このキャンバスのイベントをまとめて解除する。 */
    protected listeners = new AbortController();
    get eventSignal(): AbortSignal {
        return this.listeners.signal;
    }
    /** 破棄後の再描画予約を抑止する状態。 */
    protected disposed = false;

    /** 派生キャンバスへポインターイベントを渡す。DOM要素は呼出元で用意する。 */
    constructor(canvas_html : HTMLCanvasElement){
        this.canvas = canvas_html;
        this.ctx = this.canvas.getContext('2d')!;
        if (!this.ctx) {
            console.error("Canvas context not supported!");
        }

        this.canvas.addEventListener("pointerdown", this.pointerdown.bind(this), { signal: this.listeners.signal });
        this.canvas.addEventListener("pointermove", this.pointermove.bind(this), { signal: this.listeners.signal });
        this.canvas.addEventListener("pointerup"  , async (ev:PointerEvent)=>{
            await this.pointerup(ev);
        }, { signal: this.listeners.signal });
    }

    /** 破棄後は同じDOM上で再初期化せず、画面を再読込みする。 */
    dispose(): void {
        this.disposed = true;
        this.listeners.abort();
    }

    abstract getPositionInCanvas(event : MouseEvent) : Vec2;
    abstract pointerdown(ev:PointerEvent) : void;
    abstract pointermove(ev:PointerEvent) : void;
    abstract pointerup(ev:PointerEvent) : Promise<void>;
    abstract resizeCanvas() : void;
    abstract repaint() : void;
    abstract clearCanvas() : void;
}
