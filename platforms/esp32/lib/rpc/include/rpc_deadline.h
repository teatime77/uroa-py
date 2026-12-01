/**
 * @file rpc_deadline.h
 * @brief 両端で同じ2種類の期限を計測する宣言。I/Oや機能処理は行わない。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <protocol_constants.generated.h>

namespace uroa {
    /**
     * @brief 結果待ちと転送無進捗を切り替えて計測する。
     * @details nowはmillis()に基づくuint32のms。差分で折返しを扱う。
     * デバッグ停止中も実時間で進め、型・経路ごとの期限を追加しない。
     */
    class RpcDeadline {
        public:
        /**
         * @brief 計測していない期限を作る。
         */
        RpcDeadline();

        /**
         * @brief 結果待ち10秒を開始する。ローカル待ち列中には呼ばない。
         * @param now 現在時刻。単位はms。
         */
        void waitResult(uint32_t now);

        /**
         * @brief 結果待ちを終了し、転送無進捗5秒を開始する。
         * @param now 現在時刻。単位はms。
         */
        void beginTransfer(uint32_t now);

        /**
         * @brief 受信・受付済みの量が増えた場合だけ無進捗の起点を進める。
         * @param received 確定した連続バイト数。同じ量では延長しない。
         * @param now 現在時刻。単位はms。
         */
        void progress(size_t received, uint32_t now);

        /**
         * @brief 現在の共通期限を超えたか判定する。
         * @param now 現在時刻。単位はms。
         * @return 期限切れならtrue。失敗の配送・領域解放は所有者が行う。
         */
        bool expired(uint32_t now) const;

        /**
         * @brief 計測を終了する。確定済み要求を再開しない。
         */
        void cancel();

        private:
        enum class Mode : uint8_t {
            None,
            Result,
            Transfer
        }; ///< 計測中の共通期限。
        Mode mode_ = Mode::None; ///< 未計測で開始する。
        uint32_t started_ = 0; ///< 最後の開始・進捗時刻。
        size_t received_ = 0; ///< 最後に確定した連続バイト数。
    };
}
