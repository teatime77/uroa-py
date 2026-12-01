/**
 * @file byte_sender.h
 * @brief 両端から見たuint8列の送信器を宣言する。
 * @details TypeScriptのbyte-sender.tsと同じ契約。ByteReceiverと対になり、I/Oの進行はRpcが担当する。
 */
#pragma once
#include "rpc_types.h"
#include "rpc_deadline.h"

namespace uroa {
    /**
     * @brief 本体を借用し、必要な範囲だけを提供する。
     * @details 送信終了・取消まで元領域を保持する。全体コピーや送信用ndarrayは作らない。
     * 操作は制御ループで行い、公開状態は送信器だけが更新する。
     */
    class ByteSender {
        public:
        size_t total = 0; ///< 全体のバイト数。外部は参照のみ。
        size_t confirmed = 0; ///< 相手で受付が確認できた連続バイト数。選択だけでは増やさない。
        bool active = false; ///< 本体を借用中。外部は参照のみ。

        /**
         * @brief 送信本体をまだ借用しない送信器を作る。
         */
        ByteSender();

        /**
         * @brief 送信本体を借用し、共通無進捗の計測を開始する。
         * @param bytes 終了・取消まで変更・解放しない本体。
         * @param maximum 対象messageの容量。コード・Snapshotにも8KiBを一律適用しない。
         * @param now 現在時刻。単位はms。
         * @return 長さと領域の受付結果。通信を同期的に待たない。
         */
        RpcCode begin(RpcByteView bytes, size_t maximum, uint32_t now);

        /**
         * @brief 一つの送信範囲を検査し、借用ビューを作る。
         * @param offset 全体先頭からのバイト位置。
         * @param length 生成したフレーム上限内の長さ。
         * @param bytes 成功時の部分ビュー出力。失敗時は変更しない。
         * @return 範囲の検査結果。選択だけでは無進捗期限を延長しない。
         */
        RpcCode select(size_t offset, size_t length, RpcByteView &bytes) const;

        /**
         * @brief 相手が受け付けた量を記録する。
         * @param received 確認できた連続バイト数。
         * @param now 現在時刻。単位はms。
         * @return 進捗の受付結果。量が増えた場合だけ期限を更新する。
         */
        RpcCode progress(size_t received, uint32_t now);

        /**
         * @brief 全量の受付確認後に送信を終了し、借用を解く。
         * @return confirmedがtotalに達していればOk。機能側の検証・実行完了は意味しない。
         */
        RpcCode finish();

        /**
         * @brief 共通無進捗5秒を超えたか判定する。
         * @param now 現在時刻。単位はms。
         * @return 期限切れならtrue。失敗の配送はRpcが行う。
         */
        bool expired(uint32_t now) const;

        /**
         * @brief 借用と送信状態を終了する。元の領域は解放しない。
         */
        void cancel();

        private:
        RpcByteView bytes_; ///< 終了まで借用する本体。
        RpcDeadline deadline_; ///< 転送無進捗だけを計測する。
    };
}
