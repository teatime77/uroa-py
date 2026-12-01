/**
 * @file rpc_types.h
 * @brief 両端で同じRPCが使う要求状態と結果の公開型を宣言する。
 * @details Code・byte列・メソッド参照はprotocol_types.h、接続識別はtransport_types.hから使う。
 * 同じ型をRPC側へ重複定義しない。共通上限RpcLimitsもprotocolの生成物を使う。
 */
#pragma once
#include <protocol_types.h>
#include <transport_types.h>

namespace uroa {
    /**
     * @brief 非同期の結果返送まで値として保持できる要求識別。
     * @details 受信時に全フィールドを設定する。接続オブジェクトへの借用参照を持たず、
     * ブラウザ側と同じsource・generation・run・id・channelで旧要求を排除する。
     */
    struct RpcContext {
        ControlSource source; ///< 要求を受けた経路。
        uint32_t generation = 0; ///< 要求を受けた接続世代。
        uint32_t run = 0; ///< 実行nonce。固定サービスでは0。
        uint32_t id = 0; ///< 実行内で再利用しない要求ID。
        uint16_t channel = 0; ///< 生成経路表のローカルchannel。
        uint8_t operation = 0; ///< 既存ヘッダーの操作番号。追加の通信フィールドではない。
        uint16_t transfer = 0; ///< 共通uint8列転送の種類。
        uint32_t transferKey = 0; ///< 同じ転送を識別する既存値。
        uint32_t revision = 0; ///< Debugのプログラム世代。
        RpcMethod method; ///< 動的Remoteの呼出し先。固定フレームでは既定値。
    };

    /**
     * @brief requestの即時受付結果。実行完了やVM Futureではない。
     */
    struct RpcRequest {
        RpcCode code = RpcCode::Ok; ///< ローカル受付の結果。
        uint32_t id = 0; ///< 成功時の非0の要求ID。失敗時は0。
    };

    /**
     * @brief replyへ所有を移す実行結果。大きい本体も共通ByteSenderで送る。
     */
    struct RpcReply {
        RpcCode code = RpcCode::Ok; ///< 成功・失敗分類。
        RpcOwnedBytes payload; ///< 符号化済み本体。reply成功時だけ所有を移す。
        uint16_t deviceCode = 0; ///< 詳細が必要な元の機器番号。詳細がなければ0。
    };

    /**
     * @brief takeResultの出力先。機能側が結果と本体の所有を受け取る。
     */
    struct RpcCompletion {
        uint32_t run = 0; ///< 結果が属する実行nonce。
        uint32_t id = 0; ///< 対応する要求ID。
        RpcCode code = RpcCode::Ok; ///< 成功・失敗分類。
        RpcOwnedBytes payload; ///< 全件受信・検証済みの本体。
        uint16_t deviceCode = 0; ///< 詳細が必要な元の機器番号。詳細がなければ0。
    };

    /**
     * @brief subscribeの即時受付結果。
     */
    struct RpcSubscription {
        RpcCode code = RpcCode::Ok; ///< 購読登録の結果。
        uint32_t id = 0; ///< 成功時の非0のローカル購読ID。失敗時は0。
    };

    /**
     * @brief 完成した本体の適用結果。wire配置と分割の進行はRpcに任せる。
     */
    struct RpcTransferOutcome {
        RpcCode code = RpcCode::Ok; ///< 機能側の適用結果。
        uint16_t deviceCode = 0; ///< 必要な場合の機器・VMの詳細コード。
        uint32_t revision = 0; ///< 採用したプログラム世代。
        uint8_t state = 0; ///< DebugのVM状態。
        RpcOwnedBytes response; ///< JSON等の既存の可変長結果。使用する場合だけ所有を渡す。
    };

    /**
     * @brief 制御ループから呼ぶ通知先。C++のcontextはTypeScriptのクロージャーに相当する。
     */
    struct RpcListener {
        void *context = nullptr; ///< 通知先の所有者。unsubscribeまで保持する。
        /**
         * @brief 現接続・窓口を確認した通知を受ける。本体の全件復号は生成したサービス入口で一度だけ行う。
         * @param context 通知先の所有者。
         * @param request 値コピーできる通知識別。
         * @param bytes 呼出し中だけ借用する通知本体。保存する場合は必要な分だけコピーする。
         */
        void (*receive)(void *context, const RpcContext &request, RpcByteView bytes) = nullptr;
    };
}
