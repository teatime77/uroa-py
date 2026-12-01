/**
 * @file uroa_protocol.h
 * @brief 両端で同じ公開APIを持つ、状態を持たない通信データ変換。
 * @details protocol_types.hはCodeとbyte列、protocol_messages.generated.hは型付きmessageを持つ。
 * codecとchannelもweb/diagram/rpc/protocol.protoと参照先から生成する。旧実装はplatforms/esp32/lib/protocol-legacy。
 * 既存形式に共通の新しいヘッダーや動的フィールド探索を追加しない。
 * 接続・認証・待ち列・期限・VM操作は行わない。通信と機能側の移行は別工程。
 * 復号は固定値・列挙・長さ・UTF-8・有限float・全レコードを確認してから出力を更新する。
 * encodeは最終領域へ書く。容量不足はBusy。失敗時は出力を変更しない。
 * messageのkindがdataのunionメンバーを選び、bodyは借用する。dataは値初期化して渡す。
 * 固定値・単一の操作番号・本体長・配列要素数はencodeで設定し、重複指定は使わない。
 * Transferは共通positionが正本。既存ヘッダーのcount/index等への単位変換も生成する。
 */
#pragma once
#include "protocol_types.h"
#include "protocol_messages.generated.h"

namespace uroa {
    /**
     * @brief .protoから生成する型付きcodecとchannel表の共通入口。
     * @details 入力の形式検査は復号境界で一度行う。encodeは呼出し元の最終領域へ書き、
     * 文字列・配列を復号する場合は入力の借用ビューを返す。全体コピー・VM値確保は行わない。
     */
    class Protocol {
        public:
        /**
         * @brief 状態を持たない静的変換なのでインスタンスを作らない。
         */
        Protocol() = delete;

        /**
         * @brief 型付き要求を既存形式へ符号化する。
         * @param channel 生成した送信先。
         * @param request .protoから生成する要求型。
         * @param output 呼出し元が確保した最終フレームの領域。
         * @return 変換結果。成功時だけoutput.lengthを設定する。
         */
        static RpcCode encodeRequest(uint16_t channel, const ProtocolRequest &request, ProtocolBuffer &output);

        /**
         * @brief 要求を全体検査し、型付きの値へ復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。接続・認証はtransportで確認する。
         * @param request 成功時の出力。本体ビューはbytesの有効期間内だけ参照する。
         * @return 形式検査と復号の結果。失敗時はrequestを変更しない。
         */
        static RpcCode decodeRequest(uint16_t channel, RpcByteView bytes, ProtocolRequest &request);

        /**
         * @brief 受付結果または実行結果を宣言した形式へ符号化する。
         * @param channel 生成した結果窓口。
         * @param result 要求対応・コード・値を持つ生成型。
         * @param output 書込み先の最終フレーム。
         * @return 変換結果。受付ACKと実行完了は生成した契約で区別する。
         */
        static RpcCode encodeResult(uint16_t channel, const ProtocolResult &result, ProtocolBuffer &output);

        /**
         * @brief 結果を形式検査して復号する。実行中要求との照合はRpcが行う。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param result 成功時の出力。本体ビューは入力を借用する。
         * @return 形式検査と復号の結果。
         */
        static RpcCode decodeResult(uint16_t channel, RpcByteView bytes, ProtocolResult &result);

        /**
         * @brief センサー・デバッグ等の通知を符号化する。
         * @param channel 生成した通知窓口。
         * @param notification 型付き通知。計測やSnapshotの作成は機能側が行う。
         * @param output 書込み先。
         * @return 変換結果。
         */
        static RpcCode encodeNotification(uint16_t channel, const ProtocolNotification &notification,
            ProtocolBuffer &output);

        /**
         * @brief 通知全体を検査してから復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param notification 成功時の型付き通知。
         * @return 全レコードの形式検査と復号の結果。UIや機器状態は変更しない。
         */
        static RpcCode decodeNotification(uint16_t channel, RpcByteView bytes, ProtocolNotification &notification);

        /**
         * @brief 開始・データ・確定・中断・チャンク選択を既存フレームへ変換する。
         * @param channel 生成した転送窓口。
         * @param transfer 型付き段階情報。位置・全長はバイト単位。
         * @param output 書込み先。既存の要素単位への変換は生成した対応で行う。
         * @return 変換結果。転送の状態・所有はRpcとByteSender／ByteReceiverが持つ。
         */
        static RpcCode encodeTransfer(uint16_t channel, const ProtocolTransfer &transfer, ProtocolBuffer &output);

        /**
         * @brief 転送フレームをバイト単位の段階情報へ変換する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param transfer 成功時の段階情報。本体は入力を借用する。
         * @return 形式検査と単位変換の結果。
         */
        static RpcCode decodeTransfer(uint16_t channel, RpcByteView bytes, ProtocolTransfer &transfer);

        /**
         * @brief Remoteのスカラー・文字列・1次元数値配列を符号化する。
         * @param value VM参照を含まない生成型。int32・float32・UTF-8・uint8／float32配列を扱う。
         * @param output 呼出し元が確保した書込み先。
         * @return 変換結果。コード・Snapshotのbyte本体を数値配列へ包み直さない。
         */
        static RpcCode encodeValue(const ProtocolValue &value, ProtocolBuffer &output);

        /**
         * @brief Remoteの値を形式検査して復号する。VM値の確保・GCは行わない。
         * @param bytes 型タグと値を持つ借用入力。
         * @param value 成功時の生成型。文字列・配列は入力を借用する。
         * @return 形式検査と復号の結果。
         */
        static RpcCode decodeValue(RpcByteView bytes, ProtocolValue &value);

        /**
         * @brief channelの静的な形式・経路情報を取得する。
         * @param channel ローカルchannel番号。
         * @param info 成功時の生成情報。接続状態を複製しない。
         * @return 定義があればOk、未定義ならUnsupported。
         */
        static RpcCode channelInfo(uint16_t channel, ProtocolChannel &info);

        /**
         * @brief 優先STOPに必要な最小条件を検査する。
         * @param channel 認証・利用条件を確認した窓口。
         * @param bytes 入力。通常要求の完全復号とは区別する。
         * @return 宣言した優先STOPならtrue。機器の停止自体は行わない。
         */
        static bool priorityStop(uint16_t channel, RpcByteView bytes);
    };
}
