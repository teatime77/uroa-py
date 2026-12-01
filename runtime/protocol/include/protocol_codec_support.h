/**
 * @file protocol_codec_support.h
 * @brief 生成codecに共通の領域検査とlittle endian変換を提供する。
 * @details 番号・配置は生成物が持つ。機器・VM・通信I/Oに依存しない。
 */
#pragma once
#include "protocol_types.h"

namespace uroa {
    namespace protocol_detail {
        /**
         * @brief 空列または実体のある借用領域か確認する。容量の保証は呼出し元が行う。
         * @param bytes 借用領域。
         * @return 有効ならtrue。
         */
        bool validView(RpcByteView bytes);
        /**
         * @brief 書込み前に領域と容量を確認する。出力は変更しない。
         * @param output 最終領域。
         * @param length 必要長。
         * @return 成功、不正領域、容量不足の分類。
         */
        RpcCode writable(const ProtocolBuffer &output, size_t length);
        /**
         * @brief 検査済み領域からlittle endianの整数を読む。
         * @param data 入力位置。
         * @param width 幅。1・2・4バイト。
         * @return 整数のビット列。
         */
        uint32_t readUnsigned(const uint8_t *data, size_t width);
        /**
         * @brief 検査済み領域から符号付き整数を読む。
         * @param data 入力位置。
         * @param width 幅。1・2・4バイト。
         * @return 符号拡張した整数。
         */
        int32_t readSigned(const uint8_t *data, size_t width);
        /**
         * @brief 整数をlittle endianで書く。
         * @param data 最終領域の書込み位置。
         * @param width 幅。1・2・4バイト。
         * @param value 書くビット列。
         */
        void writeUnsigned(uint8_t *data, size_t width, uint32_t value);
        /**
         * @brief アラインメントに依存せずfloat32を読む。
         * @param data 入力位置。
         * @return 浮動小数点値。
         */
        float readFloat(const uint8_t *data);
        /**
         * @brief float32をlittle endianで書く。
         * @param data 書込み位置。
         * @param value 書く値。
         */
        void writeFloat(uint8_t *data, float value);
        /**
         * @brief UTF-8の不正な継続・過長・代理符号・範囲外を領域確保せず検査する。
         * @param bytes 長さ検査済みの本体。
         * @return 有効ならtrue。
         */
        bool validUtf8(RpcByteView bytes);
        /**
         * @brief float32配列に非有限値がないか検査する。
         * @param bytes 長さが4で割り切れる検査済み本体。
         * @return 全要素が有限ならtrue。
         */
        bool finiteArray(RpcByteView bytes);
    }
}
