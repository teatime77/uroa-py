/**
 * @file byte_receiver.h
 * @brief 両端から見たuint8列の受信器を宣言する。
 * @details TypeScriptのbyte-receiver.tsと同じ契約。パケット復号と単位変換は生成したprotocolが行う。
 */
#pragma once
#include "rpc_types.h"
#include "rpc_deadline.h"

namespace uroa {
    /**
     * @brief 所有領域または固定領域へ受信し、完全受信した本体だけを公開する。
     * @details 命令・PC・Snapshotの意味検証はservicesで行う。通信受付から蓄積する場合は
     * Rpcの受信ロック内、それ以外は制御ループから操作し、同じ領域を同時に変更しない。
     */
    class ByteReceiver {
        public:
        const uint8_t *data = nullptr; ///< 受信領域。sealed後に機能側が参照する。更新は受信器のみ。
        size_t total = 0; ///< 全体のバイト数。外部は参照のみ。
        size_t received = 0; ///< コピー済みの連続バイト数。外部は参照のみ。
        bool receiving = false; ///< begin後、commit前。外部は参照のみ。
        bool sealed = false; ///< 全件受信・commit済み。機能側の採用済みという意味ではない。

        /**
         * @brief 受信領域をまだ持たない受信器を作る。
         */
        ByteReceiver();

        /**
         * @brief 所有している受信領域を解放する。借用固定領域は解放しない。
         */
        ~ByteReceiver();

        /**
         * @brief 受信領域を準備し、共通無進捗の計測を開始する。
         * @param total 全体のバイト数。0も扱う。
         * @param maximum 対象messageの容量上限。
         * @param now 現在時刻。単位はms。
         * @param storage 借用する固定領域。指定する場合はmaximumバイト以上を終了まで保持する。
         * @return 領域と長さの受付結果。省略時だけ必要な所有領域を確保する。
         */
        RpcCode begin(size_t total, size_t maximum, uint32_t now, uint8_t *storage = nullptr);
        /**
         * @brief 全長を送らない既存形式を上限付きで受ける。COMMITで実長を確定する。
         * @param maximum 領域と本体の上限。
         * @param now 現在時刻。
         * @param storage 必要なら借用する領域。
         * @return 受付結果。
         */
        RpcCode beginUnknown(size_t maximum, uint32_t now, uint8_t *storage = nullptr);

        /**
         * @brief 次の連続チャンクを最終領域へ一度コピーする。
         * @param offset 全体先頭からのバイト位置。
         * @param bytes 呼出し中だけ借用する受信部分。
         * @param now 現在時刻。単位はms。
         * @return 順序・範囲の検査とコピーの結果。受信量が増えた場合だけ期限を更新する。
         */
        RpcCode append(size_t offset, RpcByteView bytes, uint32_t now);

        /**
         * @brief 全件受信を確認して封印する。
         * @return receivedがtotalに一致すればOk。機能側の意味検証は行わない。
         */
        RpcCode commit();

        /**
         * @brief 封印済みの所有領域をコピーせず移譲する。
         * @param bytes 成功時に所有と有効長を受け取る。失敗時は変更しない。
         * @return 成功時はOk。未封印または固定領域借用中はInvalidArgument。
         */
        RpcCode release(RpcOwnedBytes &bytes);

        /**
         * @brief 共通無進捗5秒を超えたか判定する。
         * @param now 現在時刻。単位はms。
         * @return 未封印の転送が期限切れならtrue。失敗の配送はRpcが行う。
         */
        bool expired(uint32_t now) const;

        /**
         * @brief 受信と保持を終了する。借用固定領域の所有は変更しない。
         */
        void cancel();

        private:
        std::unique_ptr<uint8_t[]> owned_; ///< 固定領域を借用しない場合の所有領域。
        uint8_t *storage_ = nullptr; ///< 最終受信先。公開dataは読み取り専用。
        RpcDeadline deadline_; ///< 転送無進捗だけを計測する。
        bool unknown_ = false; ///< COMMIT時に受信量を全長とする既存形式。
    };
}
