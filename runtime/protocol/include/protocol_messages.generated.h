/**
 * @file protocol_messages.generated.h
 * @brief protocol.protoと参照先から自動生成。編集は生成元で行う。
 */
#pragma once
#include "protocol_types.h"

namespace uroa {
    /**
     * @brief CommandPacketの固定領域。wire長10バイト。sizeofで通信しない。
     */
    struct CommandPacket {
        uint8_t version; ///< offset=0、1バイト。version。
        CommandOpcode opcode; ///< offset=1、1バイト。opcode。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint8_t channel; ///< offset=4、1バイト。channel。
        uint8_t reserved; ///< offset=5、1バイト。reserved。
        uint16_t value; ///< offset=6、2バイト。value。
        uint16_t duration; ///< offset=8、2バイト。duration。
    };

    /**
     * @brief CommandPacketのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct CommandPacketLayout {
        static constexpr size_t ByteLength = 10; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t opcode = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t channel = 4; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 5; ///< フィールドのバイト位置。
        static constexpr size_t value = 6; ///< フィールドのバイト位置。
        static constexpr size_t duration = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief NoHeaderの固定領域。wire長0バイト。sizeofで通信しない。
     */
    struct NoHeader {
        uint8_t unused; ///< wireには出力しない。
    };

    /**
     * @brief NoHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct NoHeaderLayout {
        static constexpr size_t ByteLength = 0; ///< パディングを含まない通信長。

    };

    /**
     * @brief DeviceTagの固定領域。wire長1バイト。sizeofで通信しない。
     */
    struct DeviceTag {
        uint8_t deviceType; ///< offset=0、1バイト。deviceType。
    };

    /**
     * @brief DeviceTagのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DeviceTagLayout {
        static constexpr size_t ByteLength = 1; ///< パディングを含まない通信長。
        static constexpr size_t deviceType = 0; ///< フィールドのバイト位置。
    };

    /**
     * @brief DeviceServoの固定領域。wire長3バイト。sizeofで通信しない。
     */
    struct DeviceServo {
        uint8_t deviceType; ///< offset=0、1バイト。deviceType。
        uint8_t channel; ///< offset=1、1バイト。channel。
        uint8_t mode; ///< offset=2、1バイト。mode。
    };

    /**
     * @brief DeviceServoのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DeviceServoLayout {
        static constexpr size_t ByteLength = 3; ///< パディングを含まない通信長。
        static constexpr size_t deviceType = 0; ///< フィールドのバイト位置。
        static constexpr size_t channel = 1; ///< フィールドのバイト位置。
        static constexpr size_t mode = 2; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugHeaderの固定領域。wire長8バイト。sizeofで通信しない。
     */
    struct DebugHeader {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint32_t revision; ///< offset=4、4バイト。revision。
    };

    /**
     * @brief DebugHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugHeaderLayout {
        static constexpr size_t ByteLength = 8; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t revision = 4; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugChunkの固定領域。wire長16バイト。sizeofで通信しない。
     */
    struct DebugChunk {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint32_t revision; ///< offset=4、4バイト。revision。
        uint32_t stopId; ///< offset=8、4バイト。stopId。
        uint32_t offset; ///< offset=12、4バイト。offset。
    };

    /**
     * @brief DebugChunkのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugChunkLayout {
        static constexpr size_t ByteLength = 16; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t revision = 4; ///< フィールドのバイト位置。
        static constexpr size_t stopId = 8; ///< フィールドのバイト位置。
        static constexpr size_t offset = 12; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugExecuteの固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct DebugExecute {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint32_t revision; ///< offset=4、4バイト。revision。
        uint32_t stopId; ///< offset=8、4バイト。stopId。
    };

    /**
     * @brief DebugExecuteのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugExecuteLayout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t revision = 4; ///< フィールドのバイト位置。
        static constexpr size_t stopId = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteRequestId4の固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct RemoteRequestId4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint32_t id; ///< offset=8、4バイト。id。
    };

    /**
     * @brief RemoteRequestId4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteRequestId4Layout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t id = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteHeader4の固定領域。wire長8バイト。sizeofで通信しない。
     */
    struct RemoteHeader4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
    };

    /**
     * @brief RemoteHeader4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteHeader4Layout {
        static constexpr size_t ByteLength = 8; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteSelect4の固定領域。wire長16バイト。sizeofで通信しない。
     */
    struct RemoteSelect4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint32_t id; ///< offset=8、4バイト。id。
        uint16_t offset; ///< offset=12、2バイト。offset。
        uint16_t length; ///< offset=14、2バイト。length。
    };

    /**
     * @brief RemoteSelect4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteSelect4Layout {
        static constexpr size_t ByteLength = 16; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t id = 8; ///< フィールドのバイト位置。
        static constexpr size_t offset = 12; ///< フィールドのバイト位置。
        static constexpr size_t length = 14; ///< フィールドのバイト位置。
    };

    /**
     * @brief ProvisionFrameの固定領域。wire長1バイト。sizeofで通信しない。
     */
    struct ProvisionFrame {
        uint8_t op; ///< offset=0、1バイト。op。
    };

    /**
     * @brief ProvisionFrameのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct ProvisionFrameLayout {
        static constexpr size_t ByteLength = 1; ///< パディングを含まない通信長。
        static constexpr size_t op = 0; ///< フィールドのバイト位置。
    };

    /**
     * @brief StatusPacketの固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct StatusPacket {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t code; ///< offset=1、1バイト。code。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint8_t flags; ///< offset=4、1バイト。flags。
        uint8_t channel; ///< offset=5、1バイト。channel。
        uint16_t current; ///< offset=6、2バイト。current。
        uint16_t target; ///< offset=8、2バイト。target。
        uint16_t remaining; ///< offset=10、2バイト。remaining。
    };

    /**
     * @brief StatusPacketのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct StatusPacketLayout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t code = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t flags = 4; ///< フィールドのバイト位置。
        static constexpr size_t channel = 5; ///< フィールドのバイト位置。
        static constexpr size_t current = 6; ///< フィールドのバイト位置。
        static constexpr size_t target = 8; ///< フィールドのバイト位置。
        static constexpr size_t remaining = 10; ///< フィールドのバイト位置。
    };

    /**
     * @brief TransferResultの固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct TransferResult {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t code; ///< offset=1、1バイト。code。
        uint16_t transfer; ///< offset=2、2バイト。transfer。
        uint16_t frame; ///< offset=4、2バイト。frame。
        uint8_t op; ///< offset=6、1バイト。op。
        uint8_t state; ///< offset=7、1バイト。state。
        uint32_t received; ///< offset=8、4バイト。received。
        uint32_t revision; ///< offset=12、4バイト。revision。
        uint32_t reserved; ///< offset=16、4バイト。常に0。既存の20バイトRead枠を維持する。。
    };

    /**
     * @brief TransferResultのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct TransferResultLayout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t code = 1; ///< フィールドのバイト位置。
        static constexpr size_t transfer = 2; ///< フィールドのバイト位置。
        static constexpr size_t frame = 4; ///< フィールドのバイト位置。
        static constexpr size_t op = 6; ///< フィールドのバイト位置。
        static constexpr size_t state = 7; ///< フィールドのバイト位置。
        static constexpr size_t received = 8; ///< フィールドのバイト位置。
        static constexpr size_t revision = 12; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 16; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugResultの固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct DebugResult {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint8_t code; ///< offset=4、1バイト。code。
        uint8_t state; ///< offset=5、1バイト。state。
        uint16_t reserved; ///< offset=6、2バイト。reserved。
        uint32_t revision; ///< offset=8、4バイト。revision。
        uint32_t value; ///< offset=12、4バイト。value。
        uint32_t extra; ///< offset=16、4バイト。extra。
    };

    /**
     * @brief DebugResultのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugResultLayout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t code = 4; ///< フィールドのバイト位置。
        static constexpr size_t state = 5; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 6; ///< フィールドのバイト位置。
        static constexpr size_t revision = 8; ///< フィールドのバイト位置。
        static constexpr size_t value = 12; ///< フィールドのバイト位置。
        static constexpr size_t extra = 16; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteResult4の固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct RemoteResult4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        RpcCode code; ///< offset=8、1バイト。code。
        uint8_t state; ///< offset=9、1バイト。state。
        uint16_t received; ///< offset=10、2バイト。received。
        uint32_t reserved; ///< offset=12、4バイト。reserved。
        uint32_t extra; ///< offset=16、4バイト。extra。
    };

    /**
     * @brief RemoteResult4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteResult4Layout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t code = 8; ///< フィールドのバイト位置。
        static constexpr size_t state = 9; ///< フィールドのバイト位置。
        static constexpr size_t received = 10; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 12; ///< フィールドのバイト位置。
        static constexpr size_t extra = 16; ///< フィールドのバイト位置。
    };

    /**
     * @brief TelemetryHeaderの固定領域。wire長8バイト。sizeofで通信しない。
     */
    struct TelemetryHeader {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t flags; ///< offset=1、1バイト。flags。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t millis; ///< offset=4、4バイト。millis。
    };

    /**
     * @brief TelemetryHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct TelemetryHeaderLayout {
        static constexpr size_t ByteLength = 8; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t flags = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t millis = 4; ///< フィールドのバイト位置。
    };

    /**
     * @brief ImuRecordの固定領域。wire長13バイト。sizeofで通信しない。
     */
    struct ImuRecord {
        uint8_t deviceType; ///< offset=0、1バイト。deviceType。
        int16_t accX; ///< offset=1、2バイト。accX。
        int16_t accY; ///< offset=3、2バイト。accY。
        int16_t accZ; ///< offset=5、2バイト。accZ。
        int16_t gyroX; ///< offset=7、2バイト。gyroX。
        int16_t gyroY; ///< offset=9、2バイト。gyroY。
        int16_t gyroZ; ///< offset=11、2バイト。gyroZ。
    };

    /**
     * @brief ImuRecordのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct ImuRecordLayout {
        static constexpr size_t ByteLength = 13; ///< パディングを含まない通信長。
        static constexpr size_t deviceType = 0; ///< フィールドのバイト位置。
        static constexpr size_t accX = 1; ///< フィールドのバイト位置。
        static constexpr size_t accY = 3; ///< フィールドのバイト位置。
        static constexpr size_t accZ = 5; ///< フィールドのバイト位置。
        static constexpr size_t gyroX = 7; ///< フィールドのバイト位置。
        static constexpr size_t gyroY = 9; ///< フィールドのバイト位置。
        static constexpr size_t gyroZ = 11; ///< フィールドのバイト位置。
    };

    /**
     * @brief DistanceRecordの固定領域。wire長3バイト。sizeofで通信しない。
     */
    struct DistanceRecord {
        uint8_t deviceType; ///< offset=0、1バイト。deviceType。
        uint16_t distanceMm; ///< offset=1、2バイト。distanceMm。
    };

    /**
     * @brief DistanceRecordのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DistanceRecordLayout {
        static constexpr size_t ByteLength = 3; ///< パディングを含まない通信長。
        static constexpr size_t deviceType = 0; ///< フィールドのバイト位置。
        static constexpr size_t distanceMm = 1; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugEventの固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct DebugEvent {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t state; ///< offset=1、1バイト。state。
        uint8_t code; ///< offset=2、1バイト。code。
        uint8_t error; ///< offset=3、1バイト。error。
        uint32_t stopId; ///< offset=4、4バイト。stopId。
        uint32_t revision; ///< offset=8、4バイト。revision。
        uint32_t size; ///< offset=12、4バイト。size。
        uint32_t pc; ///< offset=16、4バイト。pc。
    };

    /**
     * @brief DebugEventのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugEventLayout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t state = 1; ///< フィールドのバイト位置。
        static constexpr size_t code = 2; ///< フィールドのバイト位置。
        static constexpr size_t error = 3; ///< フィールドのバイト位置。
        static constexpr size_t stopId = 4; ///< フィールドのバイト位置。
        static constexpr size_t revision = 8; ///< フィールドのバイト位置。
        static constexpr size_t size = 12; ///< フィールドのバイト位置。
        static constexpr size_t pc = 16; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteEvent4の固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct RemoteEvent4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteKind kind; ///< offset=1、1バイト。kind。
        uint32_t nonce; ///< offset=2、4バイト。nonce。
        uint32_t id; ///< offset=6、4バイト。id。
        uint16_t object; ///< offset=10、2バイト。object。
        uint16_t method; ///< offset=12、2バイト。method。
        uint8_t argc; ///< offset=14、1バイト。argc。
        uint8_t flags; ///< offset=15、1バイト。flags。
        uint16_t total; ///< offset=16、2バイト。total。
        RpcCode code; ///< offset=18、1バイト。code。
        uint8_t reserved; ///< offset=19、1バイト。reserved。
    };

    /**
     * @brief RemoteEvent4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteEvent4Layout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t kind = 1; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 2; ///< フィールドのバイト位置。
        static constexpr size_t id = 6; ///< フィールドのバイト位置。
        static constexpr size_t object = 10; ///< フィールドのバイト位置。
        static constexpr size_t method = 12; ///< フィールドのバイト位置。
        static constexpr size_t argc = 14; ///< フィールドのバイト位置。
        static constexpr size_t flags = 15; ///< フィールドのバイト位置。
        static constexpr size_t total = 16; ///< フィールドのバイト位置。
        static constexpr size_t code = 18; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 19; ///< フィールドのバイト位置。
    };

    /**
     * @brief TransferHeaderの固定領域。wire長10バイト。sizeofで通信しない。
     */
    struct TransferHeader {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t transfer; ///< offset=2、2バイト。transfer。
        uint16_t sequence; ///< offset=4、2バイト。sequence。
        uint32_t position; ///< offset=6、4バイト。position。
    };

    /**
     * @brief TransferHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct TransferHeaderLayout {
        static constexpr size_t ByteLength = 10; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t transfer = 2; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 4; ///< フィールドのバイト位置。
        static constexpr size_t position = 6; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugBeginの固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct DebugBegin {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint32_t revision; ///< offset=4、4バイト。revision。
        uint32_t count; ///< offset=8、4バイト。count。
    };

    /**
     * @brief DebugBeginのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugBeginLayout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t revision = 4; ///< フィールドのバイト位置。
        static constexpr size_t count = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief DebugDataの固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct DebugData {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t op; ///< offset=1、1バイト。op。
        uint16_t request; ///< offset=2、2バイト。request。
        uint32_t revision; ///< offset=4、4バイト。revision。
        uint32_t index; ///< offset=8、4バイト。index。
    };

    /**
     * @brief DebugDataのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct DebugDataLayout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t request = 2; ///< フィールドのバイト位置。
        static constexpr size_t revision = 4; ///< フィールドのバイト位置。
        static constexpr size_t index = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteBegin4の固定領域。wire長10バイト。sizeofで通信しない。
     */
    struct RemoteBegin4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint16_t total; ///< offset=8、2バイト。total。
    };

    /**
     * @brief RemoteBegin4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteBegin4Layout {
        static constexpr size_t ByteLength = 10; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t total = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteData4の固定領域。wire長10バイト。sizeofで通信しない。
     */
    struct RemoteData4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint16_t offset; ///< offset=8、2バイト。offset。
    };

    /**
     * @brief RemoteData4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteData4Layout {
        static constexpr size_t ByteLength = 10; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t offset = 8; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteReplyBegin4の固定領域。wire長16バイト。sizeofで通信しない。
     */
    struct RemoteReplyBegin4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint32_t id; ///< offset=8、4バイト。id。
        RpcCode code; ///< offset=12、1バイト。code。
        uint8_t reserved; ///< offset=13、1バイト。reserved。
        uint16_t total; ///< offset=14、2バイト。total。
    };

    /**
     * @brief RemoteReplyBegin4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteReplyBegin4Layout {
        static constexpr size_t ByteLength = 16; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t id = 8; ///< フィールドのバイト位置。
        static constexpr size_t code = 12; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 13; ///< フィールドのバイト位置。
        static constexpr size_t total = 14; ///< フィールドのバイト位置。
    };

    /**
     * @brief RemoteReplyData4の固定領域。wire長14バイト。sizeofで通信しない。
     */
    struct RemoteReplyData4 {
        uint8_t version; ///< offset=0、1バイト。version。
        RemoteOperation op; ///< offset=1、1バイト。op。
        uint16_t sequence; ///< offset=2、2バイト。sequence。
        uint32_t nonce; ///< offset=4、4バイト。nonce。
        uint32_t id; ///< offset=8、4バイト。id。
        uint16_t offset; ///< offset=12、2バイト。offset。
    };

    /**
     * @brief RemoteReplyData4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RemoteReplyData4Layout {
        static constexpr size_t ByteLength = 14; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t op = 1; ///< フィールドのバイト位置。
        static constexpr size_t sequence = 2; ///< フィールドのバイト位置。
        static constexpr size_t nonce = 4; ///< フィールドのバイト位置。
        static constexpr size_t id = 8; ///< フィールドのバイト位置。
        static constexpr size_t offset = 12; ///< フィールドのバイト位置。
    };

    /**
     * @brief NoneValueの固定領域。wire長1バイト。sizeofで通信しない。
     */
    struct NoneValue {
        uint8_t kind; ///< offset=0、1バイト。kind。
    };

    /**
     * @brief NoneValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct NoneValueLayout {
        static constexpr size_t ByteLength = 1; ///< パディングを含まない通信長。
        static constexpr size_t kind = 0; ///< フィールドのバイト位置。
    };

    /**
     * @brief IntegerValueの固定領域。wire長5バイト。sizeofで通信しない。
     */
    struct IntegerValue {
        uint8_t kind; ///< offset=0、1バイト。kind。
        int32_t value; ///< offset=1、4バイト。value。
    };

    /**
     * @brief IntegerValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct IntegerValueLayout {
        static constexpr size_t ByteLength = 5; ///< パディングを含まない通信長。
        static constexpr size_t kind = 0; ///< フィールドのバイト位置。
        static constexpr size_t value = 1; ///< フィールドのバイト位置。
    };

    /**
     * @brief FloatValueの固定領域。wire長5バイト。sizeofで通信しない。
     */
    struct FloatValue {
        uint8_t kind; ///< offset=0、1バイト。kind。
        float value; ///< offset=1、4バイト。value。
    };

    /**
     * @brief FloatValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct FloatValueLayout {
        static constexpr size_t ByteLength = 5; ///< パディングを含まない通信長。
        static constexpr size_t kind = 0; ///< フィールドのバイト位置。
        static constexpr size_t value = 1; ///< フィールドのバイト位置。
    };

    /**
     * @brief StringValueの固定領域。wire長3バイト。sizeofで通信しない。
     */
    struct StringValue {
        uint8_t kind; ///< offset=0、1バイト。kind。
        uint16_t length; ///< offset=1、2バイト。length。
    };

    /**
     * @brief StringValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct StringValueLayout {
        static constexpr size_t ByteLength = 3; ///< パディングを含まない通信長。
        static constexpr size_t kind = 0; ///< フィールドのバイト位置。
        static constexpr size_t length = 1; ///< フィールドのバイト位置。
    };

    /**
     * @brief ArrayValueの固定領域。wire長6バイト。sizeofで通信しない。
     */
    struct ArrayValue {
        uint8_t kind; ///< offset=0、1バイト。kind。
        DataType dtype; ///< offset=1、1バイト。dtype。
        uint32_t elements; ///< offset=2、4バイト。elements。
    };

    /**
     * @brief ArrayValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct ArrayValueLayout {
        static constexpr size_t ByteLength = 6; ///< パディングを含まない通信長。
        static constexpr size_t kind = 0; ///< フィールドのバイト位置。
        static constexpr size_t dtype = 1; ///< フィールドのバイト位置。
        static constexpr size_t elements = 2; ///< フィールドのバイト位置。
    };

    /**
     * @brief RegistryHeader4の固定領域。wire長4バイト。sizeofで通信しない。
     */
    struct RegistryHeader4 {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t count; ///< offset=1、1バイト。count。
        uint16_t reserved; ///< offset=2、2バイト。reserved。
    };

    /**
     * @brief RegistryHeader4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RegistryHeader4Layout {
        static constexpr size_t ByteLength = 4; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t count = 1; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 2; ///< フィールドのバイト位置。
    };

    /**
     * @brief RegistryRecord4の固定領域。wire長12バイト。sizeofで通信しない。
     */
    struct RegistryRecord4 {
        uint16_t native; ///< offset=0、2バイト。native。
        uint16_t object; ///< offset=2、2バイト。object。
        uint16_t method; ///< offset=4、2バイト。method。
        uint16_t classId; ///< offset=6、2バイト。classId。
        uint8_t argc; ///< offset=8、1バイト。argc。
        uint8_t flags; ///< offset=9、1バイト。flags。
        ValueTag result; ///< offset=10、1バイト。result。
        DataType dtype; ///< offset=11、1バイト。dtype。
    };

    /**
     * @brief RegistryRecord4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RegistryRecord4Layout {
        static constexpr size_t ByteLength = 12; ///< パディングを含まない通信長。
        static constexpr size_t native = 0; ///< フィールドのバイト位置。
        static constexpr size_t object = 2; ///< フィールドのバイト位置。
        static constexpr size_t method = 4; ///< フィールドのバイト位置。
        static constexpr size_t classId = 6; ///< フィールドのバイト位置。
        static constexpr size_t argc = 8; ///< フィールドのバイト位置。
        static constexpr size_t flags = 9; ///< フィールドのバイト位置。
        static constexpr size_t result = 10; ///< フィールドのバイト位置。
        static constexpr size_t dtype = 11; ///< フィールドのバイト位置。
    };

    /**
     * @brief RegistryArgument4の固定領域。wire長2バイト。sizeofで通信しない。
     */
    struct RegistryArgument4 {
        ValueTag type; ///< offset=0、1バイト。type。
        DataType dtype; ///< offset=1、1バイト。dtype。
    };

    /**
     * @brief RegistryArgument4のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct RegistryArgument4Layout {
        static constexpr size_t ByteLength = 2; ///< パディングを含まない通信長。
        static constexpr size_t type = 0; ///< フィールドのバイト位置。
        static constexpr size_t dtype = 1; ///< フィールドのバイト位置。
    };

    /**
     * @brief BundleHeaderの固定領域。wire長20バイト。sizeofで通信しない。
     */
    struct BundleHeader {
        uint32_t signature; ///< offset=0、4バイト。UPR2。
        uint16_t version; ///< offset=4、2バイト。version。
        uint16_t flags; ///< offset=6、2バイト。flags。
        uint32_t length; ///< offset=8、4バイト。length。
        uint32_t breakpoints; ///< offset=12、4バイト。breakpoints。
        uint32_t points; ///< offset=16、4バイト。points。
    };

    /**
     * @brief BundleHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct BundleHeaderLayout {
        static constexpr size_t ByteLength = 20; ///< パディングを含まない通信長。
        static constexpr size_t signature = 0; ///< フィールドのバイト位置。
        static constexpr size_t version = 4; ///< フィールドのバイト位置。
        static constexpr size_t flags = 6; ///< フィールドのバイト位置。
        static constexpr size_t length = 8; ///< フィールドのバイト位置。
        static constexpr size_t breakpoints = 12; ///< フィールドのバイト位置。
        static constexpr size_t points = 16; ///< フィールドのバイト位置。
    };

    /**
     * @brief SnapshotHeaderの固定領域。wire長24バイト。sizeofで通信しない。
     */
    struct SnapshotHeader {
        uint8_t version; ///< offset=0、1バイト。version。
        uint8_t reason; ///< offset=1、1バイト。reason。
        uint16_t slotBytes; ///< offset=2、2バイト。slotBytes。
        uint32_t pc; ///< offset=4、4バイト。pc。
        uint32_t bp; ///< offset=8、4バイト。bp。
        uint32_t sp; ///< offset=12、4バイト。sp。
        uint32_t globals; ///< offset=16、4バイト。globals。
        uint32_t stack; ///< offset=20、4バイト。stack。
    };

    /**
     * @brief SnapshotHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct SnapshotHeaderLayout {
        static constexpr size_t ByteLength = 24; ///< パディングを含まない通信長。
        static constexpr size_t version = 0; ///< フィールドのバイト位置。
        static constexpr size_t reason = 1; ///< フィールドのバイト位置。
        static constexpr size_t slotBytes = 2; ///< フィールドのバイト位置。
        static constexpr size_t pc = 4; ///< フィールドのバイト位置。
        static constexpr size_t bp = 8; ///< フィールドのバイト位置。
        static constexpr size_t sp = 12; ///< フィールドのバイト位置。
        static constexpr size_t globals = 16; ///< フィールドのバイト位置。
        static constexpr size_t stack = 20; ///< フィールドのバイト位置。
    };

    /**
     * @brief SnapshotValueの固定領域。wire長8バイト。sizeofで通信しない。
     */
    struct SnapshotValue {
        uint8_t tag; ///< offset=0、1バイト。tag。
        uint8_t reserved; ///< offset=1、1バイト。reserved。
        uint16_t classId; ///< offset=2、2バイト。classId。
        uint32_t payload; ///< offset=4、4バイト。payload。
    };

    /**
     * @brief SnapshotValueのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct SnapshotValueLayout {
        static constexpr size_t ByteLength = 8; ///< パディングを含まない通信長。
        static constexpr size_t tag = 0; ///< フィールドのバイト位置。
        static constexpr size_t reserved = 1; ///< フィールドのバイト位置。
        static constexpr size_t classId = 2; ///< フィールドのバイト位置。
        static constexpr size_t payload = 4; ///< フィールドのバイト位置。
    };

    /**
     * @brief StringHeaderの固定領域。wire長8バイト。sizeofで通信しない。
     */
    struct StringHeader {
        uint32_t id; ///< offset=0、4バイト。id。
        uint32_t length; ///< offset=4、4バイト。length。
    };

    /**
     * @brief StringHeaderのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct StringHeaderLayout {
        static constexpr size_t ByteLength = 8; ///< パディングを含まない通信長。
        static constexpr size_t id = 0; ///< フィールドのバイト位置。
        static constexpr size_t length = 4; ///< フィールドのバイト位置。
    };

    /**
     * @brief Word32の固定領域。wire長4バイト。sizeofで通信しない。
     */
    struct Word32 {
        uint32_t value; ///< offset=0、4バイト。value。
    };

    /**
     * @brief Word32のwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct Word32Layout {
        static constexpr size_t ByteLength = 4; ///< パディングを含まない通信長。
        static constexpr size_t value = 0; ///< フィールドのバイト位置。
    };

    /**
     * @brief Pcの固定領域。wire長2バイト。sizeofで通信しない。
     */
    struct Pc {
        uint16_t value; ///< offset=0、2バイト。value。
    };

    /**
     * @brief Pcのwire配置。部分領域のcodecでもsizeofや手書きの幅を使わない。
     */
    struct PcLayout {
        static constexpr size_t ByteLength = 2; ///< パディングを含まない通信長。
        static constexpr size_t value = 0; ///< フィールドのバイト位置。
    };

    /**
     * @brief ローカルの種類。wireへ追加しない。
     */
    enum class ProtocolRequestKind : uint8_t {
        Unspecified = 0, ///< 未設定。
        Command = 1, ///< command。
        Devices = 2, ///< devices。
        Query = 3, ///< query。
        Clear = 4, ///< clear。
        Select = 5, ///< select。
        Execute = 6, ///< execute。
        Acknowledge = 7, ///< acknowledge。
        End = 8, ///< end。
        RemoteSelect = 9, ///< remoteSelect。
        WifiReset = 10, ///< wifiReset。
        WifiCommit = 11, ///< wifiCommit。
    };

    /**
     * @brief 固定領域のunionと借用本体。kindが有効なメンバーを決める。
     */
    struct ProtocolRequest {
        ProtocolRequestKind kind = ProtocolRequestKind::Unspecified; ///< 有効な種類。
        /**
         * @brief 固定領域。PODなので追加の動的領域を持たない。
         */
        union Data {
            CommandPacket command; ///< commandの固定領域。
            NoHeader devices; ///< devicesの固定領域。
            DebugHeader query; ///< queryの固定領域。
            DebugHeader clear; ///< clearの固定領域。
            DebugChunk select; ///< selectの固定領域。
            DebugExecute execute; ///< executeの固定領域。
            RemoteRequestId4 acknowledge; ///< acknowledgeの固定領域。
            RemoteHeader4 end; ///< endの固定領域。
            RemoteSelect4 remoteSelect; ///< remoteSelectの固定領域。
            ProvisionFrame wifiReset; ///< wifiResetの固定領域。
            ProvisionFrame wifiCommit; ///< wifiCommitの固定領域。
        } data = {}; ///< kindが選ぶメンバー。
        RpcByteView body; ///< 入力または呼出し元の本体を借用。
    };

    /**
     * @brief ローカルの種類。wireへ追加しない。
     */
    enum class ProtocolResultKind : uint8_t {
        Unspecified = 0, ///< 未設定。
        Status = 1, ///< status。
        Program = 2, ///< program。
        Debug = 3, ///< debug。
        Remote = 4, ///< remote。
        Wifi = 5, ///< wifi。
    };

    /**
     * @brief 固定領域のunionと借用本体。kindが有効なメンバーを決める。
     */
    struct ProtocolResult {
        ProtocolResultKind kind = ProtocolResultKind::Unspecified; ///< 有効な種類。
        /**
         * @brief 固定領域。PODなので追加の動的領域を持たない。
         */
        union Data {
            StatusPacket status; ///< statusの固定領域。
            TransferResult program; ///< programの固定領域。
            DebugResult debug; ///< debugの固定領域。
            RemoteResult4 remote; ///< remoteの固定領域。
            NoHeader wifi; ///< wifiの固定領域。
        } data = {}; ///< kindが選ぶメンバー。
        RpcByteView body; ///< 入力または呼出し元の本体を借用。
    };

    /**
     * @brief ローカルの種類。wireへ追加しない。
     */
    enum class ProtocolNotificationKind : uint8_t {
        Unspecified = 0, ///< 未設定。
        Telemetry = 1, ///< telemetry。
        Status = 2, ///< status。
        Debug = 3, ///< debug。
        Remote = 4, ///< remote。
    };

    /**
     * @brief 固定領域のunionと借用本体。kindが有効なメンバーを決める。
     */
    struct ProtocolNotification {
        ProtocolNotificationKind kind = ProtocolNotificationKind::Unspecified; ///< 有効な種類。
        /**
         * @brief 固定領域。PODなので追加の動的領域を持たない。
         */
        union Data {
            TelemetryHeader telemetry; ///< telemetryの固定領域。
            StatusPacket status; ///< statusの固定領域。
            DebugEvent debug; ///< debugの固定領域。
            RemoteEvent4 remote; ///< remoteの固定領域。
        } data = {}; ///< kindが選ぶメンバー。
        RpcByteView body; ///< 入力または呼出し元の本体を借用。
    };

    /**
     * @brief ローカルの種類。wireへ追加しない。
     */
    enum class ProtocolTransferKind : uint8_t {
        Unspecified = 0, ///< 未設定。
        ProgramBegin = 1, ///< programBegin。
        ProgramData = 2, ///< programData。
        ProgramCommit = 3, ///< programCommit。
        ProgramAbort = 4, ///< programAbort。
        BreakpointsBegin = 5, ///< breakpointsBegin。
        BreakpointsData = 6, ///< breakpointsData。
        BreakpointsCommit = 7, ///< breakpointsCommit。
        PointsBegin = 8, ///< pointsBegin。
        PointsData = 9, ///< pointsData。
        PointsCommit = 10, ///< pointsCommit。
        SnapshotData = 11, ///< snapshotData。
        RemoteBegin = 12, ///< remoteBegin。
        RemoteData = 13, ///< remoteData。
        RemoteCommit = 14, ///< remoteCommit。
        RemoteAbort = 15, ///< remoteAbort。
        ResultBegin = 16, ///< resultBegin。
        ResultData = 17, ///< resultData。
        ResultCommit = 18, ///< resultCommit。
        RemoteBody = 19, ///< remoteBody。
        WifiData = 20, ///< wifiData。
        WifiBegin = 21, ///< wifiBegin。
        WifiCommit = 22, ///< wifiCommit。
    };

    /**
     * @brief 固定領域のunionと借用本体。kindが有効なメンバーを決める。
     */
    struct ProtocolTransfer {
        ProtocolTransferKind kind = ProtocolTransferKind::Unspecified; ///< 有効な種類。
        /**
         * @brief 固定領域。PODなので追加の動的領域を持たない。
         */
        union Data {
            TransferHeader programBegin; ///< programBeginの固定領域。
            TransferHeader programData; ///< programDataの固定領域。
            TransferHeader programCommit; ///< programCommitの固定領域。
            TransferHeader programAbort; ///< programAbortの固定領域。
            DebugBegin breakpointsBegin; ///< breakpointsBeginの固定領域。
            DebugData breakpointsData; ///< breakpointsDataの固定領域。
            DebugHeader breakpointsCommit; ///< breakpointsCommitの固定領域。
            DebugBegin pointsBegin; ///< pointsBeginの固定領域。
            DebugData pointsData; ///< pointsDataの固定領域。
            DebugHeader pointsCommit; ///< pointsCommitの固定領域。
            NoHeader snapshotData; ///< snapshotDataの固定領域。
            RemoteBegin4 remoteBegin; ///< remoteBeginの固定領域。
            RemoteData4 remoteData; ///< remoteDataの固定領域。
            RemoteHeader4 remoteCommit; ///< remoteCommitの固定領域。
            RemoteHeader4 remoteAbort; ///< remoteAbortの固定領域。
            RemoteReplyBegin4 resultBegin; ///< resultBeginの固定領域。
            RemoteReplyData4 resultData; ///< resultDataの固定領域。
            RemoteRequestId4 resultCommit; ///< resultCommitの固定領域。
            NoHeader remoteBody; ///< remoteBodyの固定領域。
            ProvisionFrame wifiData; ///< wifiDataの固定領域。
            ProvisionFrame wifiBegin; ///< wifiBeginの固定領域。
            ProvisionFrame wifiCommit; ///< wifiCommitの固定領域。
        } data = {}; ///< kindが選ぶメンバー。
        RpcByteView body; ///< 入力または呼出し元の本体を借用。
        uint32_t position = 0; ///< 全長・位置のバイト単位の値。
    };

    /**
     * @brief ローカルの種類。wireへ追加しない。
     */
    enum class ProtocolValueKind : uint8_t {
        Unspecified = 0, ///< 未設定。
        None = 1, ///< none。
        Integer = 2, ///< integer。
        Real = 3, ///< real。
        Text = 4, ///< text。
        Array = 5, ///< array。
    };

    /**
     * @brief 固定領域のunionと借用本体。kindが有効なメンバーを決める。
     */
    struct ProtocolValue {
        ProtocolValueKind kind = ProtocolValueKind::Unspecified; ///< 有効な種類。
        /**
         * @brief 固定領域。PODなので追加の動的領域を持たない。
         */
        union Data {
            NoneValue none; ///< noneの固定領域。
            IntegerValue integer; ///< integerの固定領域。
            FloatValue real; ///< realの固定領域。
            StringValue text; ///< textの固定領域。
            ArrayValue array; ///< arrayの固定領域。
        } data = {}; ///< kindが選ぶメンバー。
        RpcByteView body; ///< 入力または呼出し元の本体を借用。
    };
    /**
     * @brief wireへそのまま並べない、共通転送の生成モデル。
     */
    struct TransferPlan {
        TransferGroup group = static_cast<TransferGroup>(0); ///< group。
        TransferPhase phase = static_cast<TransferPhase>(0); ///< phase。
        uint32_t key = 0; ///< key。
        uint32_t maximum = 0; ///< maximum。
        uint32_t revision = 0; ///< revision。
        RpcCode code = static_cast<RpcCode>(0); ///< code。
        bool unknownLength = false; ///< unknownLength。
        bool implicitPosition = false; ///< implicitPosition。
        bool finalReplyOnly = false; ///< finalReplyOnly。
    };

    /**
     * @brief wireへそのまま並べない、共通転送の生成モデル。
     */
    struct TransferReceipt {
        uint32_t channel = 0; ///< channel。
        uint32_t id = 0; ///< id。
        uint32_t operation = 0; ///< operation。
        uint32_t nonce = 0; ///< nonce。
        uint32_t received = 0; ///< received。
        uint32_t revision = 0; ///< revision。
        uint32_t window = 0; ///< window。
        RpcCode code = static_cast<RpcCode>(0); ///< code。
        uint32_t deviceCode = 0; ///< deviceCode。
        bool ready = false; ///< ready。
        uint32_t state = 0; ///< state。
    };
}
