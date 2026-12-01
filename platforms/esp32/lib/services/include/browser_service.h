/**
 * @file browser_service.h
 * @brief Browser公開表をVMのnative APIへ結び付ける。
 * @details 通信の分割・要求待ち列・Worker受付はRpcへ委譲する。
 * VMの現在の通知命令はNone戻り値と0〜1個のint引数を扱う。共通RPCの型や結果配送とは別のVMの範囲である。
 */
#pragma once
#include <bytecode_vm.h>
#include <uroa_rpc.h>
#include <uroa_transport.h>
#include <protocol_messages.generated.h>

/**
 * @brief VMとブラウザーの公開オブジェクトを結ぶ機能サービス。
 */
class BrowserService {
    public:
    /**
     * @brief 稼働中の依存先を借用する。
     * @param vm VM。
     * @param base 基本機器API。
     * @param transport 接続。
     * @param rpc 共通RPC。
     */
    BrowserService(BytecodeVM &vm, const BytecodeVM::NativeApi &base, ControlTransport &transport, uroa::Rpc &rpc);
    /**
     * @brief 完成した登録表を検証する。
     * @param request 登録した実行。
     * @param body 公開表。
     * @return 検証結果。
     */
    uroa::RpcCode configure(const uroa::RpcContext &request, uroa::RpcOwnedBytes &&body);
    /**
     * @brief 同じ接続で登録した表を一度だけ開始へ結ぶ。
     * @param session 開始元。
     * @return VMへの登録成功。
     */
    bool bindProgram(ControlSession session);
    /**
     * @brief VMを止め、公開表と当該実行の要求を破棄する。
     */
    void stop();
    /**
     * @brief 共通RPCの完了を受け、通知配送の失敗を次のVM呼出しへ伝える。
     * @param completion 取り出した結果。
     */
    void completed(const uroa::RpcCompletion &completion);
    uint32_t run = 0; ///< 現在の登録nonce。未登録は0。

    private:
    /**
     * @brief 基本機器またはBrowserへ配送する。
     * @param call VMの入出力。
     * @return 実行結果。
     */
    static BytecodeVM::Error invoke(BytecodeVM::NativeCall &call);
    /**
     * @brief VM所有機器を停止する。
     * @param context このサービス。
     */
    static void reset(void *context);
    BytecodeVM &vm_; ///< 制御ループで操作するVM。
    const BytecodeVM::NativeApi &base_; ///< 基本機器の固定表。
    ControlTransport &transport_; ///< 接続世代の照合先。
    uroa::Rpc &rpc_; ///< 要求と転送の共通所有者。
    ControlSession session_; ///< 表を登録した接続。
    uroa::RegistryRecord4 records_[uroa::RpcLimits::RemoteBindings]{}; ///< 検証済み公開定義。
    size_t count_ = 0; ///< 公開定義数。
    bool used_ = false; ///< この表を開始へ使ったか。
    bool failed_ = false; ///< 通知の配送に失敗したか。
    std::unique_ptr<BytecodeVM::NativeEntry[]> entries_; ///< 基本表と公開表を結ぶID順のVM表。
    BytecodeVM::NativeApi api_; ///< entries_を借用するAPI。
};
