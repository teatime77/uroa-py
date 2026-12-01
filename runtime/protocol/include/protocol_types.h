/**
 * @file protocol_types.h
 * @brief transportとrpcが共有する通信方式に依存しない公開型を宣言する。
 * @details Code・byte列・メソッド参照はここで一度だけ定義する。RPCの要求状態や接続状態は持たない。
 * 型付きmessageと配置・番号はweb/diagram/rpc/protocol.protoと参照先から生成する。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <memory>
#include "protocol_constants.generated.h"

namespace uroa {
    /**
     * @brief 所有しないuint8列。有効期間は呼出し元が保証する。
     */
    struct RpcByteView {
        /**
         * @brief 所有せず参照する領域を指定する。空列ならnullptrを使用できる。
         * @param bytes 借用する先頭。
         * @param length 有効長。
         */
        RpcByteView(const uint8_t *bytes = nullptr, size_t length = 0);
        const uint8_t *data = nullptr; ///< 借用する領域。lengthが0ならnullptrも可。
        size_t length = 0; ///< 有効なバイト数。全体コピーはしない。
    };

    /**
     * @brief コピーせず所有を移すuint8列。
     */
    struct RpcOwnedBytes {
        std::unique_ptr<uint8_t[]> data; ///< 成功した受渡しで移譲する領域。元の所有者は以後使用しない。
        size_t length = 0; ///< 有効なバイト数。移譲後は0とする。
    };

    /**
     * @brief 固定サービスまたはPython公開メソッドの参照。
     */
    struct RpcMethod {
        uint16_t service = 0; ///< 生成した固定サービス番号。
        uint16_t method = 0; ///< サービスまたは公開オブジェクト内のメソッド番号。
        uint16_t object = 0; ///< Browser公開オブジェクト番号。固定サービスでは0。
        bool expectsResult = false; ///< trueなら受付ACK後も実行結果を待つ。
        uint8_t argumentCount = 0; ///< selfを含めない引数の個数。動的Remoteの生成署名から設定する。
    };

    /**
     * @brief 呼出し元が準備する書込み先。Protocolは全体の領域確保を行わない。
     */
    struct ProtocolBuffer {
        /**
         * @brief 呼出し元が用意した最終領域を指定する。
         * @param bytes 書込み先。
         * @param capacity 書込み容量。
         */
        ProtocolBuffer(uint8_t *bytes = nullptr, size_t capacity = 0);
        uint8_t *data = nullptr; ///< 書込み領域。capacityが0ならnullptrも可。
        size_t capacity = 0; ///< 書込み可能なバイト数。
        size_t length = 0; ///< 成功時にProtocolが設定する有効長。失敗時は変更しない。
    };

    /**
     * @brief 生成したchannelとGATT／HTTP／WebSocketの対応。資格情報や接続状態は含めない。
     */
    struct ProtocolChannel {
        uint16_t id = 0; ///< ローカルchannel番号。既存パケットへの追加フィールドではない。
        size_t maximum = 0; ///< フレームの上限。合意MTUによる制限はtransportが加える。
        bool requiresControl = true; ///< 通常操作権が必要か。falseのBLE設定窓口でも認証は必要。
        const char *bleUuid = nullptr; ///< BLE特性のUUID。該当しなければnullptr。
        bool readable = false; ///< BLE特性のRead属性。端末側の動作はadapterが決める。
        bool writable = false; ///< BLE特性のWrite属性。
        bool notifiable = false; ///< BLE特性のNotify属性。
        const char *httpPath = nullptr; ///< HTTP窓口。該当しなければnullptr。
        const char *httpMethod = nullptr; ///< HTTPのGET／POST。文字列は生成定義が保持する。
        const char *socketOperation = nullptr; ///< 署名付きWebSocket命令のop。該当しなければnullptr。
        uint32_t pollMs = 0; ///< Read取得の間隔。単位はms。期限とは別の配送間隔。
        bool latest = false; ///< HTTPイベントの途中値を最新1件へ集約できるか。ACKは集約しない。
    };

    /**
     * @brief .protoから生成する型付き要求。具体的な定義はprotocol_messages.generated.h。
     */
    struct ProtocolRequest;
    /**
     * @brief .protoから生成する受付結果または実行結果。
     */
    struct ProtocolResult;
    /**
     * @brief .protoから生成するセンサー・デバッグ等の型付き通知。
     */
    struct ProtocolNotification;
    /**
     * @brief .protoから生成する開始・データ・確定・中断・選択の段階情報。
     */
    struct ProtocolTransfer;
    /**
     * @brief VM参照を含まないRemoteのスカラー・文字列・1次元数値配列。
     */
    struct ProtocolValue;
}
