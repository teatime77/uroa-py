/**
 * @file protocol_codec.generated.h
 * @brief protocol.protoと参照先から自動生成。編集は生成元で行う。
 */
#pragma once
#include "protocol_messages.generated.h"

namespace uroa {
    namespace protocol_codec {
        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeCommandPacket(const CommandPacket &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeCommandPacket(RpcByteView bytes, CommandPacket &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeNoHeader(const NoHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeNoHeader(RpcByteView bytes, NoHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDeviceTag(const DeviceTag &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDeviceTag(RpcByteView bytes, DeviceTag &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDeviceServo(const DeviceServo &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDeviceServo(RpcByteView bytes, DeviceServo &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugHeader(const DebugHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugHeader(RpcByteView bytes, DebugHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugChunk(const DebugChunk &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugChunk(RpcByteView bytes, DebugChunk &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugExecute(const DebugExecute &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugExecute(RpcByteView bytes, DebugExecute &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteRequestId4(const RemoteRequestId4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteRequestId4(RpcByteView bytes, RemoteRequestId4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteHeader4(const RemoteHeader4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteHeader4(RpcByteView bytes, RemoteHeader4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteSelect4(const RemoteSelect4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteSelect4(RpcByteView bytes, RemoteSelect4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeProvisionFrame(const ProvisionFrame &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeProvisionFrame(RpcByteView bytes, ProvisionFrame &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeStatusPacket(const StatusPacket &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeStatusPacket(RpcByteView bytes, StatusPacket &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeTransferResult(const TransferResult &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeTransferResult(RpcByteView bytes, TransferResult &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugResult(const DebugResult &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugResult(RpcByteView bytes, DebugResult &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteResult4(const RemoteResult4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteResult4(RpcByteView bytes, RemoteResult4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeTelemetryHeader(const TelemetryHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeTelemetryHeader(RpcByteView bytes, TelemetryHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeImuRecord(const ImuRecord &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeImuRecord(RpcByteView bytes, ImuRecord &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDistanceRecord(const DistanceRecord &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDistanceRecord(RpcByteView bytes, DistanceRecord &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugEvent(const DebugEvent &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugEvent(RpcByteView bytes, DebugEvent &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteEvent4(const RemoteEvent4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteEvent4(RpcByteView bytes, RemoteEvent4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeTransferHeader(const TransferHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeTransferHeader(RpcByteView bytes, TransferHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugBegin(const DebugBegin &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugBegin(RpcByteView bytes, DebugBegin &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeDebugData(const DebugData &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeDebugData(RpcByteView bytes, DebugData &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteBegin4(const RemoteBegin4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteBegin4(RpcByteView bytes, RemoteBegin4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteData4(const RemoteData4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteData4(RpcByteView bytes, RemoteData4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteReplyBegin4(const RemoteReplyBegin4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteReplyBegin4(RpcByteView bytes, RemoteReplyBegin4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRemoteReplyData4(const RemoteReplyData4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRemoteReplyData4(RpcByteView bytes, RemoteReplyData4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeNoneValue(const NoneValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeNoneValue(RpcByteView bytes, NoneValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeIntegerValue(const IntegerValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeIntegerValue(RpcByteView bytes, IntegerValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeFloatValue(const FloatValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeFloatValue(RpcByteView bytes, FloatValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeStringValue(const StringValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeStringValue(RpcByteView bytes, StringValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeArrayValue(const ArrayValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeArrayValue(RpcByteView bytes, ArrayValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRegistryHeader4(const RegistryHeader4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRegistryHeader4(RpcByteView bytes, RegistryHeader4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRegistryRecord4(const RegistryRecord4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRegistryRecord4(RpcByteView bytes, RegistryRecord4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeRegistryArgument4(const RegistryArgument4 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeRegistryArgument4(RpcByteView bytes, RegistryArgument4 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeBundleHeader(const BundleHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeBundleHeader(RpcByteView bytes, BundleHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeSnapshotHeader(const SnapshotHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeSnapshotHeader(RpcByteView bytes, SnapshotHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeSnapshotValue(const SnapshotValue &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeSnapshotValue(RpcByteView bytes, SnapshotValue &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeStringHeader(const StringHeader &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeStringHeader(RpcByteView bytes, StringHeader &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodeWord32(const Word32 &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodeWord32(RpcByteView bytes, Word32 &output);

        /**
         * @brief 固定領域だけを符号化する。
         * @param input 値。固定値は生成定義から設定する。
         * @param output 呼出し元の領域。
         * @return 変換結果。成功時だけlengthを更新する。
         */
        RpcCode encodePc(const Pc &input, ProtocolBuffer &output);

        /**
         * @brief 固定領域だけを復号する。
         * @param bytes 借用する入力。
         * @param output 成功時の出力。
         * @return 変換結果。失敗時は出力を変更しない。
         */
        RpcCode decodePc(RpcByteView bytes, Pc &output);

        /**
         * @brief 型付きフレームを符号化する。詳細はProtocolの公開入口を参照する。
         * @param channel ローカル窓口。
         * @param input 型付き固定領域と借用本体。
         * @param output 最終領域。
         * @return 変換結果。
         */
        RpcCode encodeRequest(uint16_t channel, const ProtocolRequest &input, ProtocolBuffer &output);

        /**
         * @brief フレームを全体検査して復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param output 成功時だけ更新する型付き出力。
         * @return 変換結果。
         */
        RpcCode decodeRequest(uint16_t channel, RpcByteView bytes, ProtocolRequest &output);

        /**
         * @brief 型付きフレームを符号化する。詳細はProtocolの公開入口を参照する。
         * @param channel ローカル窓口。
         * @param input 型付き固定領域と借用本体。
         * @param output 最終領域。
         * @return 変換結果。
         */
        RpcCode encodeResult(uint16_t channel, const ProtocolResult &input, ProtocolBuffer &output);

        /**
         * @brief フレームを全体検査して復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param output 成功時だけ更新する型付き出力。
         * @return 変換結果。
         */
        RpcCode decodeResult(uint16_t channel, RpcByteView bytes, ProtocolResult &output);

        /**
         * @brief 型付きフレームを符号化する。詳細はProtocolの公開入口を参照する。
         * @param channel ローカル窓口。
         * @param input 型付き固定領域と借用本体。
         * @param output 最終領域。
         * @return 変換結果。
         */
        RpcCode encodeNotification(uint16_t channel, const ProtocolNotification &input, ProtocolBuffer &output);

        /**
         * @brief フレームを全体検査して復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param output 成功時だけ更新する型付き出力。
         * @return 変換結果。
         */
        RpcCode decodeNotification(uint16_t channel, RpcByteView bytes, ProtocolNotification &output);

        /**
         * @brief 型付きフレームを符号化する。詳細はProtocolの公開入口を参照する。
         * @param channel ローカル窓口。
         * @param input 型付き固定領域と借用本体。
         * @param output 最終領域。
         * @return 変換結果。
         */
        RpcCode encodeTransfer(uint16_t channel, const ProtocolTransfer &input, ProtocolBuffer &output);

        /**
         * @brief フレームを全体検査して復号する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @param output 成功時だけ更新する型付き出力。
         * @return 変換結果。
         */
        RpcCode decodeTransfer(uint16_t channel, RpcByteView bytes, ProtocolTransfer &output);

        /**
         * @brief 型付きフレームを符号化する。詳細はProtocolの公開入口を参照する。
         * @param input 型付き固定領域と借用本体。
         * @param output 最終領域。
         * @return 変換結果。
         */
        RpcCode encodeValue(const ProtocolValue &input, ProtocolBuffer &output);

        /**
         * @brief フレームを全体検査して復号する。
         * @param bytes 借用入力。
         * @param output 成功時だけ更新する型付き出力。
         * @return 変換結果。
         */
        RpcCode decodeValue(RpcByteView bytes, ProtocolValue &output);

        /**
         * @brief 既存/eventsの配送先だけを生成定義の版から識別する。
         * @param bytes 借用入力。
         * @return 窓口番号。未対応は0。
         */
        uint16_t eventChannel(RpcByteView bytes);

        /**
         * @brief channelの静的な配送情報を取得する。
         * @param channel 窓口番号。
         * @param output 成功時の出力。
         * @return 未定義ならUnsupported。
         */
        RpcCode channelInfo(uint16_t channel, ProtocolChannel &output);

        /**
         * @brief 認証後に優先STOPの最小条件だけを確認する。
         * @param channel 受信窓口。
         * @param bytes 借用入力。
         * @return 優先STOPならtrue。
         */
        bool priorityStop(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 固定サービスを生成窓口へ対応付ける。service=0はmethodがローカル窓口番号。
         * @param service 固定サービス番号。
         * @param method メソッド番号。
         * @return 生成した対応または未対応値。
         */
        uint16_t methodChannel(uint16_t service, uint16_t method);

        /**
         * @brief 要求窓口に対応する結果窓口を取得する。
         * @param channel 要求窓口。
         * @return 生成した対応または未対応値。
         */
        uint16_t replyChannel(uint16_t channel);

        /**
         * @brief device.protoの優先指令を送信待ちの先頭へ回す。受信側の安全停止判定とは分ける。
         * @param channel 送信先。
         * @param bytes 生成した指令。
         * @return 生成した対応または未対応値。
         */
        bool isPriority(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 最小の長さ確認で既存IDを読む。パケット全体の検査と意味検証は受信の所有者が行う。
         * @param channel 受信窓口。
         * @param bytes 実体のある借用入力。
         * @return 生成した対応または未対応値。
         */
        uint32_t frameId(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 最小の長さ確認で既存IDを読む。パケット全体の検査と意味検証は受信の所有者が行う。
         * @param channel 受信窓口。
         * @param bytes 実体のある借用入力。
         * @return 生成した対応または未対応値。
         */
        uint32_t frameRun(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 最小の長さ確認で既存IDを読む。パケット全体の検査と意味検証は受信の所有者が行う。
         * @param channel 受信窓口。
         * @param bytes 実体のある借用入力。
         * @return 生成した対応または未対応値。
         */
        uint32_t frameOperation(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 要求IDが未指定の0の場合だけ生成配置へ設定する。転送途中の同一IDは保持する。
         * @param channel 要求窓口。
         * @param bytes 所有する要求フレーム。
         * @param length C++領域の有効長。
         * @param id ローカル要求番号。
         * @return 生成した対応または未対応値。
         */
        void assignRequestId(uint16_t channel, uint8_t *bytes, size_t length, uint32_t id);

        /**
         * @brief 結果全体を検査し、要求ID・操作・進捗・COMMITの完了状態を照合する。
         * @param channel 要求窓口。
         * @param bytes 保持中の要求。
         * @param receivedChannel 受信窓口。
         * @param received 照合する結果。
         * @return 生成した対応または未対応値。
         */
        bool matchReply(uint16_t channel, RpcByteView bytes, uint16_t receivedChannel, RpcByteView received);

        /**
         * @brief 検証済み結果の機器コードを取得する。
         * @param channel 結果窓口。
         * @param bytes matchReplyで検証済みの結果。
         * @return 生成した対応または未対応値。
         */
        uint16_t deviceCode(uint16_t channel, RpcByteView bytes);

        /**
         * @brief 生成した版と固定値を持つ未開始のRead値を作る。機器やVMの状態を複製しない。
         * @param channel Read窓口。
         * @param output 最終領域。
         * @return 生成した対応または未対応値。
         */
        RpcCode initialChannelValue(uint16_t channel, ProtocolBuffer &output);

        /**
         * @brief 既存Read値の能力フィールドへ現在のMTU上限を反映する。配置は生成定義に従う。
         * @param channel Read窓口。
         * @param bytes コピーしたRead値。
         * @param length C++領域の有効長。
         * @param maximum 現在の一回の転送上限。
         * @return 生成した対応または未対応値。
         */
        void channelWindow(uint16_t channel, uint8_t *bytes, size_t length, uint32_t maximum);

        /**
         * @brief 既存の要求IDがない形式は書込み後に古いRead結果を失効させる。
         * @param channel 受信したWrite窓口。
         * @return 生成した対応または未対応値。
         */
        uint16_t clearReplyOnWrite(uint16_t channel);

        /**
         * @brief .protoの対応からtransferPlanを行う。
         * @param packet 生成した転送情報。
         * @param plan 生成した転送情報。
         * @return 対応の結果。
         */
        bool transferPlan(const ProtocolTransfer &packet, TransferPlan &plan);

        /**
         * @brief .protoの対応からmethodTransferを行う。
         * @param service 生成した転送情報。
         * @param method 生成した転送情報。
         * @return 対応の結果。
         */
        uint16_t methodTransfer(uint16_t service, uint16_t method);

        /**
         * @brief .protoの対応からtransferMaximumを行う。
         * @param group 生成した転送情報。
         * @return 対応の結果。
         */
        uint32_t transferMaximum(uint16_t group);

        /**
         * @brief .protoの対応からtransferFinalReplyOnlyを行う。
         * @param group 生成した転送情報。
         * @return 対応の結果。
         */
        bool transferFinalReplyOnly(uint16_t group);

        /**
         * @brief .protoの対応からtransferHeaderLengthを行う。
         * @param group 生成した転送情報。
         * @return 対応の結果。
         */
        uint32_t transferHeaderLength(uint16_t group);

        /**
         * @brief .protoの対応からtransferChannelを行う。
         * @param group 生成した転送情報。
         * @return 対応の結果。
         */
        uint32_t transferChannel(uint16_t group);

        /**
         * @brief .protoの対応からtransferChunkLengthを行う。
         * @param group 生成した転送情報。
         * @param maximum 生成した転送情報。
         * @return 対応の結果。
         */
        uint32_t transferChunkLength(uint16_t group, uint32_t maximum);

        /**
         * @brief .protoの対応からencodeTransferPhaseを行う。
         * @param group 生成した転送情報。
         * @param phase 生成した転送情報。
         * @param seed 生成した転送情報。
         * @param position 生成した転送情報。
         * @param body 生成した転送情報。
         * @param sequence 生成した転送情報。
         * @param output 生成した転送情報。
         * @return 対応の結果。
         */
        RpcCode encodeTransferPhase(uint16_t group, uint16_t phase, RpcByteView seed, uint32_t position, RpcByteView body, uint16_t sequence, ProtocolBuffer &output);

        /**
         * @brief .protoの対応からencodeTransferReceiptを行う。
         * @param receipt 生成した転送情報。
         * @param output 生成した転送情報。
         * @return 対応の結果。
         */
        RpcCode encodeTransferReceipt(const TransferReceipt &receipt, ProtocolBuffer &output);

        /**
         * @brief .protoの対応からtransferWindowを行う。
         * @param channel 生成した転送情報。
         * @param bytes 生成した転送情報。
         * @return 対応の結果。
         */
        uint32_t transferWindow(uint16_t channel, RpcByteView bytes);
    }
}
