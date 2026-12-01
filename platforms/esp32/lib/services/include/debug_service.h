/**
 * @file debug_service.h
 * @brief VMの命令停止点と停止Snapshotを所有する。
 * @details wire.protoから生成したDebugServerが固定要求を配送し、RpcがPC列の分割受信と結果配送を行う。
 * このクラスはプログラム世代・命令境界・停止IDを検証する。通信キューと転送期限は持たない。
 */
#pragma once
#include <uroa_transport.h>
#include <uroa_rpc.h>
#include <uroa_wire.generated.h>
#include <memory>
#include "control_rpc.generated.h"
#include "program_service.h"
#include <bytecode_vm.h>

/**
 * @brief 制御ループでVMのデバッグ状態を操作するサービス。
 */
class DebugService {
    public:
    /**
     * @brief 稼働中の依存先を借用する。
     * @param receiver プログラム所有者。
     * @param vm VM。
     * @param transport 接続識別。
     * @param rpc 結果の配送先。
     */
    DebugService(ProgramService &receiver, BytecodeVM &vm, ControlTransport &transport, uroa::Rpc &rpc);
    /**
     * @brief 固定要求を生成した振分けへ渡す。
     * @param request 受信識別。
     * @param bytes 同期呼出し中に借用する要求。
     */
    void accept(const uroa::RpcContext &request, uroa::RpcByteView bytes);
    /**
     * @brief 完成したPC列を全件検証して適用する。
     * @param body PC列。
     * @param points ステップ停止点か。
     * @return 適用成功。
     */
    bool applyPcs(uroa::RpcByteView body, bool points);
    /**
     * @brief 接続・コード世代の変更で旧停止情報を失効する。
     * @param enabled 現接続が使えるか。
     * @param session 現接続。
     */
    void process(bool enabled, ControlSession session);
    /**
     * @brief VM状態の変化とRunningの進捗を公開し、Pausedで不変Snapshotを作る。
     */
    void publishState();
    /**
     * @brief 開始・停止・再開で旧Snapshotの寿命を終了する。
     */
    void invalidateSnapshot();
    /**
     * @brief 採用バンドルの行PCとステップPCを開始前に適用する。
     * @return 適用成功。
     */
    bool installDeployment();

    private:
    friend struct uroa::wire::DebugServer; ///< 生成した振分けだけが型付きハンドラーを呼ぶ。
    using Code = uroa::wire::DebugCode::Value; ///< 機能の結果分類。
    /**
     * @brief 今回の返信先を記録する。
     * @param header 生成codecで読んだ要求。
     * @return 受付可能ならtrue。
     */
    bool begin(const uroa::wire::DebugHeader &header);
    /**
     * @brief 要求のコード世代を検査する。
     * @param revision 対象世代。
     * @return 現在の保持コードならtrue。
     */
    bool currentProgram(uint32_t revision);
    /**
     * @brief 保持イメージの世代と長さを返す。
     */
    void query();
    /**
     * @brief 固定のClear要求へ返信する。部分転送の寿命は共通Rpcが管理する。
     */
    void clear();
    /**
     * @brief 同じ停止のDataを選択してからACKを返す。
     * @param stopId 対象停止ID。
     * @param offset Snapshot内の位置。
     */
    void chunk(uint32_t stopId, uint32_t offset);
    /**
     * @brief 同じ停止から継続・ステップする。
     * @param action VMのDebugAction。
     * @param stopId 対象停止ID。
     */
    void execute(uint8_t action, uint32_t stopId);
    /**
     * @brief 検証済みイメージの命令列を借用する。
     * @param length 命令列長の出力。
     * @return 命令列。不在ならnullptr。
     */
    uint8_t *code(uint32_t &length);
    /**
     * @brief 同じプログラムの命令先頭の停止bitを解除する。
     */
    void clearFlags();
    /**
     * @brief 機能結果を生成codecで作りRpcへ渡す。
     * @param code 結果。
     * @param value 操作別値。
     * @param extra 操作別値。
     */
    void reply(Code code, uint32_t value = 0, uint32_t extra = 0);
    ProgramService &receiver_; ///< 稼働中借用する確定プログラム。
    BytecodeVM &vm_; ///< 制御ループで操作するVM。
    uroa::Rpc &rpc_; ///< 通信配送の共通所有者。
    ControlTransport &transport_; ///< 接続世代の照合先。
    bool enabled_ = false; ///< 現接続でデバッグが可能か。
    ControlSession session_; ///< 結果の宛先。
    uint32_t revision_ = 0; ///< 命令停止点を設定したコード世代。
    uint16_t requestId_ = 0; ///< 今回の返信対象。要求の対応はRpcが管理する。
    uint8_t operation_ = 0; ///< 今回の操作。
    uint8_t event_[uroa::wire::DebugEventLayout::ByteLength]{}; ///< 重複通知を抑える最後の状態。
    uint32_t lastProgressMs_ = 0; ///< Runningの進捗公開時刻。
    uint32_t stopId_ = 0; ///< 稼働中に再利用しない停止ID。
    bool snapshotAttempted_ = false; ///< この停止でSnapshot確保を試したか。
    std::unique_ptr<uint8_t[]> snapshot_; ///< 停止中だけ保持する不変Snapshot。
    uint32_t snapshotLength_ = 0; ///< Snapshotの長さ。
    Code snapshotError_ = Code::Ok; ///< Snapshot作成の結果。
};
