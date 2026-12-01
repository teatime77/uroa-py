/**
 * @file uroa_rpc.h
 * @brief 両端で同じ公開APIを使うRPC共通基盤を宣言する。
 * @details rpc_types.hは公開型、ByteSender／ByteReceiverはuint8列、RpcDeadlineは共通期限を担当する。
 * transportはI/O、生成したprotocolはcodec・配送表、servicesは機器・VM・UIを担当する。
 * TypeScript側のrpc.tsと同じメソッド・処理契約を持ち、環境差はI/Oの接続へ分離する。機能側はservicesのBindingsへ束縛する。
 */
#pragma once
#include "rpc_types.h"
#include "rpc_deadline.h"
#include "byte_sender.h"
#include "byte_receiver.h"
#include <array>
#include <mutex>

/**
 * @brief transportライブラリーが提供する接続と入出力の所有者。
 */
class ControlTransport;

namespace uroa {
    /**
     * @brief 生成した接続から返信・通知に使う共通RPC。
     */
    class Rpc;

    /**
     * @brief 生成した同期の配送入口。非同期の機能結果は後からRpc::replyで返す。
     */
    struct RpcBindings {
        void *context = nullptr; ///< 機能側の所有者。TypeScriptのクロージャーに相当し、Rpcの稼働中保持する。
        /**
         * @brief 確認済み本体量を表示へ渡す。
         * @param context 表示元。
         * @param id 要求ID。
         * @param received 確認量。
         * @param total 全体量。
         */
        void (*progress)(void *context, uint32_t id, size_t received, size_t total) = nullptr;
        /**
         * @brief 領域を準備する前に機能側で受付条件を確認する。
         * @param context 機能側の所有者。
         * @param rpc 返送と取消の共通窓口。
         * @param request 転送の識別。
         * @param total 全体のバイト数。
         * @return 機能側の受付結果。VM停止などの意味上の処理だけを行う。
         */
        RpcTransferOutcome (*preparing)(void *context, Rpc &rpc, const RpcContext &request, size_t total) = nullptr;
        /**
         * @brief 完全受信した本体の所有を機能側へ渡す。
         * @param context 機能側の所有者。
         * @param rpc 返送と取消の共通窓口。
         * @param request 転送の識別。
         * @param body 完成した本体。コピーせず所有を移す。
         * @return 本体の適用結果。機器・VMの意味検証は機能側が行う。
         */
        RpcTransferOutcome (*committed)(
            void *context, Rpc &rpc, const RpcContext &request, RpcOwnedBytes &&body) = nullptr;
        /**
         * @brief 受信を復号して機能へ渡し、受付だけ返す。
         * @param context 機能側の所有者。
         * @param rpc 受付ACK・結果・通知の返送先。
         * @param request 非同期返送まで値コピーできる要求識別。
         * @param bytes 同期呼出し中だけ借用する受信値。
         * @return 機能への受付結果。Worker受付と実行完了は別に扱う。
         */
        RpcCode (*dispatch)(void *context, Rpc &rpc, const RpcContext &request, RpcByteView bytes) = nullptr;
        /**
         * @brief 通常待ち列が満杯でも受け付ける優先STOPを識別する。
         * @param channel 認証・利用条件を確認した受信窓口。
         * @param bytes 同期呼出し中だけ借用する入力。
         * @return 許可された優先STOPならtrue。
         */
        bool (*urgentStop)(uint16_t channel, RpcByteView bytes) = nullptr;
    };

    /**
     * @brief 要求の発行・受付・返信・通知を両側で同じ形に揃える。
     * @details I/Oコールバックはenqueueだけを呼び、機能配送・通知・結果処理はtickから行う。
     * 一回のtickは有限量を処理し、応答待ちで制御ループを止めない。
     * 共通APIは最大32呼出し、Remote要求は最大8件。STOPは通常待ち列の満杯を迂回する。
     * 機能側はbeginで束縛し、tickを制御ループで呼ぶ。
     */
    class Rpc {
        public:
        /**
         * @brief I/Oを開始しない共通RPCを構築する。
         */
        Rpc();

        /**
         * @brief 通信停止後に所有している要求・領域を解放する。
         */
        ~Rpc();

        /**
         * @brief 接続と要求の所有者を複製しない。
         * @param other 複製元。
         */
        Rpc(const Rpc &other) = delete;

        /**
         * @brief 接続と要求の所有者を代入で複製しない。
         * @param other 複製元。
         * @return 代入先。代入は禁止する。
         */
        Rpc &operator=(const Rpc &other) = delete;

        /**
         * @brief 接続と生成したサービス配送を束縛する。
         * @param transport BLE／Wi-FiのI/O所有者。Rpcより長く保持する。
         * @param bindings 生成した配送と優先STOP識別。参照先も稼働中保持する。
         * @return 準備の受付結果。通信開始・完了を同期的に待たない。
         */
        RpcCode begin(ControlTransport &transport, const RpcBindings &bindings);

        /**
         * @brief transportの送信終了を受け、入力領域の借用を解く。
         * @param operationId sendで得たI/O番号。
         * @param code driverへの送信結果。機能の実行結果とは別。
         * @param session 送信先の接続。
         * @details tickから接続する。結果が先に届いてもここまでは入力を保持する。
         */
        void sent(uint32_t operationId, RpcCode code, const ControlSession &session);

        /**
         * @brief I/Oコールバックから入力を所有領域へ一度受け付ける。
         * @param channel 生成経路表の受信先。
         * @param bytes 呼出し中だけ借用する入力。必要な量をコピーして保持する。
         * @param session 認証・操作権の確認済み接続元。識別を値として保持する。
         * @return 受付結果。機能本体を直接実行せず、満杯ならBusy。
         * @details この入口だけ通信タスクから呼べる。排他はRpcが一か所で所有する。
         * 大きい本体は受信器の最終領域へ蓄積し、全体の二重コピーを作らない。
         */
        RpcCode enqueue(uint16_t channel, RpcByteView bytes, const ControlSession &session);

        /**
         * @brief 優先STOP・配送・送受信・通知・共通期限を有限量だけ進める。
         * @param now millis()による現在時刻。単位はms。折返しは差分で扱う。
         */
        void tick(uint32_t now);

        /**
         * @brief 要求を一度登録してすぐ戻る。結果はtakeResultで取り出す。
         * @param method 固定サービスまたはPython公開メソッド。
         * @param payload 符号化済み本体。成功時だけ所有を移し、元を空にする。
         * @param run 登録・コードと対応する実行nonce。固定サービスでは0。
         * @return 即時受付結果と要求ID。失敗時は本体を変更しない。
         */
        RpcRequest request(const RpcMethod &method, RpcOwnedBytes &&payload, uint32_t run);
        /**
         * @brief 選択ACK後だけDataを読み、受信器の最終領域へ蓄積する。
         * @param method 生成した選択要求の窓口。
         * @param payload 選択要求。
         * @param run 実行nonce。
         * @param receiver 完了まで呼出元が保持する共通受信器。
         * @param channel Data窓口。
         * @param position 追記位置。
         * @param length 今回の受信長。
         * @return 即時受付結果。
         */
        RpcRequest requestSelected(const RpcMethod &method, RpcOwnedBytes &&payload, uint32_t run,
            ByteReceiver &receiver, uint16_t channel, size_t position, size_t length);

        /**
         * @brief 完了結果を一度取り出す。VM値への反映はservicesで行う。
         * @param completion 成功時に識別・結果・本体の所有を受け取る。結果がなければ変更しない。
         * @return 一件取り出したらtrue。
         */
        bool takeResult(RpcCompletion &completion);

        /**
         * @brief Worker等が受け付けたことを返す。実行結果とは区別する。
         * @param context 受け付けた要求の値コピー。
         * @return 受付確認の送信登録結果。Futureの結果待ちは解除しない。
         */
        RpcCode acknowledge(const RpcContext &context);

        /**
         * @brief 同じ要求へ実行結果を登録する。大きい本体もByteSenderを使う。
         * @param context 要求識別。古い接続・終了した実行は拒否する。
         * @param result 成功時だけ本体の所有を移し、result.payloadを空にする。
         * @return 返送の受付結果。転送完了をここで待たない。
         */
        RpcCode reply(const RpcContext &context, RpcReply &&result);

        /**
         * @brief 短い通知フレームまたはRead用データを公開する。
         * @param channel 生成した送信先。
         * @param bytes 呼出し中だけ借用し、最終フレームを公開先へコピーする。
         * @param session 接続元と世代。旧接続へは公開しない。
         * @return 公開の受付結果。大きい本体は共通ByteSenderへ渡す。
         */
        RpcCode publish(uint16_t channel, RpcByteView bytes, const ControlSession &session);

        /**
         * @brief 受信通知の購読を登録する。
         * @param channel 生成した受信先。
         * @param listener tickから呼ぶ通知先。参照先は解除まで保持する。
         * @return 登録結果とローカル購読ID。物理STREAMの共有はservicesが担当する。
         */
        RpcSubscription subscribe(uint16_t channel, const RpcListener &listener);

        /**
         * @brief ローカルの通知先を解除する。
         * @param subscriptionId subscribeで受け取った非0のID。
         * @return 解除結果。実行済みの副作用は巻き戻さない。
         */
        RpcCode unsubscribe(uint32_t subscriptionId);

        /**
         * @brief 実行の未完了要求・部分転送・新しい結果採用を終了する。
         * @param run 終了する実行nonce。
         * @param reason 失敗分類。通常のStopはCancelled。
         */
        void cancel(uint32_t run, RpcCode reason = RpcCode::Cancelled);
        /**
         * @brief 一件の呼出しだけを取り消し、同じ実行の別の操作を維持する。
         * @param id 取り消すローカル要求番号。
         * @param reason 取消の分類。
         */
        void cancelRequest(uint32_t id, RpcCode reason = RpcCode::Cancelled);

        /**
         * @brief 旧接続の待ち・転送・購読を失効させる。
         * @param session 切断・経路切替・操作権変更の対象。未完了要求はUnavailableになる。
         */
        void invalidate(const ControlSession &session);

        private:
        /**
         * @brief 短いフレームと受信時の接続。保持領域は一つだけ所有する。
         */
        struct Frame {
            uint16_t channel = 0; ///< 生成窓口。
            RpcOwnedBytes payload; ///< 有効長だけ確保する最終フレーム。
            ControlSession session; ///< 受信または送信先の識別。
        };

        /**
         * @brief 一回の要求。完了を渡してもsentまでは入力を保持する。
         */
        struct Call {
            bool used = false; ///< この枠を所有中。
            bool started = false; ///< driverへの送信開始済み。
            bool done = false; ///< 完了を配送済み。
            bool expectsResult = false; ///< ACKまたは実行結果を待つ。
            uint32_t id = 0; ///< ローカル要求番号。
            uint32_t run = 0; ///< 実行nonce。
            uint32_t io = 0; ///< driverが借用中のI/O番号。
            uint16_t reply = 0; ///< 結果窓口。0なら書込み完了。
            Frame frame; ///< 送信入力と接続。
            RpcDeadline deadline; ///< 共通の結果待ち。
            ByteReceiver *selected = nullptr; ///< 選択Read中だけ借用する最終受信器。
            uint16_t selectedChannel = 0; ///< ACK後に受けるData窓口。
            size_t selectedPosition = 0; ///< 今回の追記位置。
            size_t selectedLength = 0; ///< 今回の受信長。
            bool selectedReady = false; ///< 選択ACKを確認済みか。
            RpcOwnedBytes selectedAck; ///< Dataを追記した後に返すACKの所有領域。
            bool remote = false; ///< ESP32発の動的Remote要求。
            bool accepted = false; ///< Worker受付が確認済み。
            RpcOwnedBytes arguments; ///< Remote引数の本体。
            ByteSender sender; ///< 引数本体を借用する共通送信器。
            size_t windowEnd = 0; ///< 直前にRead公開した範囲の末尾。
        };

        /**
         * @brief 任意の機能の分割受信。同じbegin/append/commitを一度だけ実装する。
         */
        struct Upload {
            bool used = false; ///< この枠を使用中。
            RpcContext context; ///< 現接続と転送の識別。
            std::unique_ptr<ByteReceiver> receiver; ///< 最終領域と無進捗期限。
            RpcTransferOutcome outcome; ///< 機能側の受付結果。
            RpcCode resultCode = RpcCode::Ok; ///< Remote実行結果の分類。
        };

        /**
         * @brief ローカル購読。領域の所有や物理STREAMは持たない。
         */
        struct Subscription {
            uint32_t id = 0; ///< 0は空き。
            uint16_t channel = 0; ///< 通知窓口。
            RpcListener listener; ///< tickから呼ぶ参照。
            ControlSession session; ///< 登録時の接続。
        };

        ControlTransport *transport_ = nullptr; ///< 稼働中保持するI/O所有者。
        RpcBindings bindings_; ///< 生成した配送。
        std::mutex inputMutex_; ///< 通信受付とloopの取り出しだけを排他する。
        std::array<Frame, RpcLimits::PendingCalls> incoming_; ///< 通常受信の有限待ち列。全長なし設定の全断片も収める。
        size_t incomingCount_ = 0; ///< 通常受信件数。
        std::array<Frame, RpcLimits::PendingCalls> urgent_; ///< 通常満杯を迂回するSTOP。
        size_t urgentCount_ = 0; ///< STOPの待ち件数。
        std::array<Call, RpcLimits::PendingCalls> calls_; ///< 要求と送信終了待ちの所有領域。
        std::array<RpcCompletion, RpcLimits::PendingCalls * 2> completed_; ///< 一度だけ渡す完了。取消とSTOPの分も保持。
        size_t completedCount_ = 0; ///< 未消費の完了数。
        std::array<Frame, RpcLimits::PendingCalls> outgoing_; ///< 公開する短い最終フレーム。
        size_t outgoingCount_ = 0; ///< 公開待ち数。
        std::array<Subscription, RpcLimits::PendingCalls> listeners_; ///< 通知先。
        Frame ioFrame_; ///< publishでdriverが借用中の一件。
        uint32_t io_ = 0; ///< 一件のI/O番号。
        Call *ioCall_ = nullptr; ///< driverが借用中の要求。固定配列の枠はsentまで解放しない。
        uint32_t nextId_ = 0; ///< ローカル要求・購読番号。
        uint32_t now_ = 0; ///< 直近tickの時刻。
        std::array<Upload, RpcLimits::RemoteRequests> uploads_; ///< 機能に依存しない分割受信の枠。
        uint32_t publishedRemote_ = 0; ///< Read公開中の動的要求ID。0は空。

        /**
         * @brief 既存形式の結果または機能の要求を配送する。
         * @param frame 所有して受け付けた短いフレーム。
         */
        void receive(Frame &frame);
        /**
         * @brief 出力待ちへコピーせず所有を渡す。
         * @param channel 送信先。
         * @param payload 成功時だけ所有を移す。
         * @param session 宛先。
         * @return 即時受付結果。
         */
        RpcCode queueOwned(uint16_t channel, RpcOwnedBytes &payload, const ControlSession &session);
        /**
         * @brief 完了を一度だけ配送し、sent済みなら要求枠を解放する。
         * @param call 完了する要求。
         * @param code 共通分類。
         * @param payload 結果本体の所有。指定した場合は移譲する。
         * @param deviceCode 元の機器コード。
         */
        void finish(Call &call, RpcCode code, RpcOwnedBytes *payload = nullptr, uint16_t deviceCode = 0);
        /**
         * @brief 接続・実行・要求の値コピーを作る。
         * @param frame 受信フレーム。
         * @return 機能へ渡す識別。
         */
        RpcContext context(const Frame &frame) const;
        /**
         * @brief 共通分割受信のフレームを処理する。
         * @param frame 借用できる受信フレーム。
         * @return 共通転送で処理したらtrue。
         */
        bool receiveTransfer(Frame &frame);
        /**
         * @brief Remoteの受付確認・Data選択を処理する。
         * @param frame 受信フレーム。
         * @return Remote内部の操作ならtrue。
         */
        bool receiveRemote(Frame &frame);
        /**
         * @brief 共通受信器の期限とRemoteキュー先頭のRead公開を進める。
         */
        void tickTransfers();
        /**
         * @brief 生成した配置で転送ACKを作る。
         * @param request 元のフレーム識別。
         * @param outcome 機能側の結果。
         * @param received 確認済みバイト数。
         * @param ready 完全受信・採用済み。
         * @return 返送の即時受付結果。
         */
        RpcCode transferReceipt(
            const RpcContext &request, const RpcTransferOutcome &outcome, size_t received, bool ready);
        /**
         * @brief 所有する引数本体からRemote要求を準備する。
         * @param method 公開オブジェクト・メソッド・引数個数。
         * @param payload 成功時だけ所有を移す引数本体。
         * @param run 実行nonce。
         * @return 受付結果と要求ID。
         */
        RpcRequest requestRemote(const RpcMethod &method, RpcOwnedBytes &payload, uint32_t run);
    };
}
