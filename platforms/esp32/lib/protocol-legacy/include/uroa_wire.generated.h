/**
 * @file uroa_wire.generated.h
 * @brief .protoの部分領域codec。手動編集しない。
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
namespace uroa {
    namespace wire {
        namespace GattUuidValues {
            constexpr char service[] = "f3641400-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char command[] = "f3641401-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char telemetry[] = "f3641402-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char status[] = "f3641403-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char wifiConfig[] = "f3641404-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char wifiResult[] = "f3641405-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char deviceInfo[] = "f3641406-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char bytecode[] = "f3641407-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char bytecodeResult[] = "f3641408-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char debugControl[] = "f3641409-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char debugResult[] = "f364140a-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char debugEvent[] = "f364140b-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char debugData[] = "f364140c-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char rpcControl[] = "f364140d-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char rpcResult[] = "f364140e-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
            constexpr char rpcEvent[] = "f364140f-00b0-4240-ba50-05ca45bf8abc"; ///< 既存GATT UUID。
        }
        namespace TransferOperation {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                None = 0,
                Begin = 1,
                Data = 2,
                Commit = 3,
                Abort = 4,
            };
        }
        namespace TransferCode {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Ok = 0,
                Format = 1,
                Order = 2,
                Range = 3,
                Memory = 4,
                Reserved5 = 5,
                Invalid = 6,
                Timeout = 7,
                Busy = 8,
                Start = 9,
            };
        }
        namespace TransferState {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Idle = 0,
                Receiving = 1,
                Ready = 2,
                Failed = 3,
                Started = 4,
            };
        }
        namespace DebugCode {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Ok = 0,
                Format = 1,
                Order = 2,
                Range = 3,
                Memory = 4,
                Reserved5 = 5,
                Invalid = 6,
                Busy = 7,
                Stale = 8,
                Timeout = 9,
            };
        }
        namespace DebugOperation {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                None = 0,
                Begin = 1,
                Data = 2,
                Commit = 3,
                Query = 4,
                Chunk = 5,
                Clear = 6,
                PointsBegin = 7,
                PointsData = 8,
                PointsCommit = 9,
                Continue = 10,
                Over = 11,
                In = 12,
                Out = 13,
            };
        }
        namespace RemoteCode {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Ok = 0,
                Format = 1,
                Order = 2,
                Range = 3,
                Busy = 4,
                Reserved5 = 5,
                Timeout = 6,
            };
        }
        namespace RemoteOperation {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                None = 0,
                Begin = 1,
                Data = 2,
                Commit = 3,
                Ack = 4,
                End = 5,
            };
        }
        namespace RemoteState {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Unregistered = 0,
                Receiving = 1,
                Configured = 2,
            };
        }
        namespace RemoteKind {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Empty = 0,
                Pending = 1,
                Fault = 2,
            };
        }
        namespace ProvisionOperation {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                Reset = 0,
                Append = 1,
                Commit = 2,
            };
        }
        namespace DeviceKind {
            /**
             * @brief 既存通信の番号。生バイトの値はcodecが保持し、意味は所有者が検査する。
             */
            enum Value : uint8_t {
                IMU6Axis = 0,
                IMU9Axis = 1,
                UltrasonicDistanceSensor = 2,
                Camera = 3,
                ServoMotor = 128,
            };
        }
        namespace ProgramFrameLimits {
            constexpr size_t Payload = 1014; ///< .protoの最大長・件数。
        }
        namespace ProgramBundleLimits {
            constexpr size_t Image = 131072; ///< .protoの最大長・件数。
            constexpr size_t Breakpoints = 4096; ///< .protoの最大長・件数。
            constexpr size_t Points = 65536; ///< .protoの最大長・件数。
        }
        namespace DebugFrameLimits {
            constexpr size_t Payload = 12; ///< .protoの最大長・件数。
        }
        namespace RemoteFrameLimits {
            constexpr size_t Payload = 12; ///< .protoの最大長・件数。
        }
        namespace RegistryLimits {
            constexpr size_t Records = 32; ///< .protoの最大長・件数。
        }
        namespace RemoteDeliveryLimits {
            constexpr size_t TimeoutMs = 5000; ///< .protoの最大長・件数。
            constexpr size_t PollMs = 100; ///< .protoの最大長・件数。
            constexpr size_t Requests = 8; ///< .protoの最大長・件数。
        }
        namespace SnapshotStringLimits {
            constexpr size_t Utf8 = 262144; ///< .protoの最大長・件数。
        }
        namespace SnapshotTransferLimits {
            constexpr size_t MaxBytes = 262144; ///< .protoの最大長・件数。
            constexpr size_t ChunkBytes = 20; ///< .protoの最大長・件数。
        }
        namespace SnapshotBodyLimits {
            constexpr size_t Values = 2048; ///< .protoの最大長・件数。
            constexpr size_t Strings = 2048; ///< .protoの最大長・件数。
        }
        namespace ProvisionBodyLimits {
            constexpr size_t JsonUtf8 = 383; ///< .protoの最大長・件数。
        }
        /**
         * @brief TransferHeaderの既存wire配置。
         */
        struct TransferHeaderLayout {
            static constexpr size_t ByteLength = 10; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t transfer = 2; ///< フィールド位置。
            static constexpr size_t sequence = 4; ///< フィールド位置。
            static constexpr size_t position = 6; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct TransferHeader {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t transfer; ///< wire上の値。
            uint16_t sequence; ///< wire上の値。
            uint32_t position; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 10バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        TransferHeader readTransferHeader(const uint8_t *data);

        /**
         * @brief TransferResultの既存wire配置。
         */
        struct TransferResultLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t code = 1; ///< フィールド位置。
            static constexpr size_t transfer = 2; ///< フィールド位置。
            static constexpr size_t frame = 4; ///< フィールド位置。
            static constexpr size_t op = 6; ///< フィールド位置。
            static constexpr size_t state = 7; ///< フィールド位置。
            static constexpr size_t received = 8; ///< フィールド位置。
            static constexpr size_t revision = 12; ///< フィールド位置。
            static constexpr size_t reserved = 16; ///< フィールド位置。
            static constexpr uint32_t reservedDefault = 0; ///< 宣言した既定値。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct TransferResult {
            uint8_t version; ///< wire上の値。
            uint8_t code; ///< wire上の値。
            uint16_t transfer; ///< wire上の値。
            uint16_t frame; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint8_t state; ///< wire上の値。
            uint32_t received; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
            uint32_t reserved; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 20バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        TransferResult readTransferResult(const uint8_t *data);
        /**
         * @brief 固定長の値を書き込む。
         * @param out 20バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeTransferResult(uint8_t *out, const TransferResult &packet);

        /**
         * @brief BundleHeaderの既存wire配置。
         */
        struct BundleHeaderLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t signature = 0; ///< フィールド位置。
            static constexpr uint32_t signatureDefault = 844255317; ///< 宣言した既定値。
            static constexpr size_t version = 4; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 2; ///< 宣言した既定値。
            static constexpr size_t flags = 6; ///< フィールド位置。
            static constexpr size_t length = 8; ///< フィールド位置。
            static constexpr size_t breakpoints = 12; ///< フィールド位置。
            static constexpr size_t points = 16; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct BundleHeader {
            uint32_t signature; ///< wire上の値。
            uint16_t version; ///< wire上の値。
            uint16_t flags; ///< wire上の値。
            uint32_t length; ///< wire上の値。
            uint32_t breakpoints; ///< wire上の値。
            uint32_t points; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 20バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        BundleHeader readBundleHeader(const uint8_t *data);

        /**
         * @brief DebugHeaderの既存wire配置。
         */
        struct DebugHeaderLayout {
            static constexpr size_t ByteLength = 8; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 2; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t request = 2; ///< フィールド位置。
            static constexpr size_t revision = 4; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DebugHeader {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t request; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 8バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DebugHeader readDebugHeader(const uint8_t *data);

        /**
         * @brief DebugChunkの既存wire配置。
         */
        struct DebugChunkLayout {
            static constexpr size_t ByteLength = 16; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 2; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t request = 2; ///< フィールド位置。
            static constexpr size_t revision = 4; ///< フィールド位置。
            static constexpr size_t stopId = 8; ///< フィールド位置。
            static constexpr size_t offset = 12; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DebugChunk {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t request; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
            uint32_t stopId; ///< wire上の値。
            uint32_t offset; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 16バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DebugChunk readDebugChunk(const uint8_t *data);

        /**
         * @brief DebugExecuteの既存wire配置。
         */
        struct DebugExecuteLayout {
            static constexpr size_t ByteLength = 12; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 2; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t request = 2; ///< フィールド位置。
            static constexpr size_t revision = 4; ///< フィールド位置。
            static constexpr size_t stopId = 8; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DebugExecute {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t request; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
            uint32_t stopId; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 12バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DebugExecute readDebugExecute(const uint8_t *data);

        /**
         * @brief DebugResultの既存wire配置。
         */
        struct DebugResultLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 2; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t request = 2; ///< フィールド位置。
            static constexpr size_t code = 4; ///< フィールド位置。
            static constexpr size_t state = 5; ///< フィールド位置。
            static constexpr uint32_t stateMax = 5; ///< 宣言した範囲・予約値。
            static constexpr size_t reserved = 6; ///< フィールド位置。
            static constexpr uint32_t reservedDefault = 0; ///< 宣言した既定値。
            static constexpr size_t revision = 8; ///< フィールド位置。
            static constexpr size_t value = 12; ///< フィールド位置。
            static constexpr size_t extra = 16; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DebugResult {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t request; ///< wire上の値。
            uint8_t code; ///< wire上の値。
            uint8_t state; ///< wire上の値。
            uint16_t reserved; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
            uint32_t value; ///< wire上の値。
            uint32_t extra; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 20バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeDebugResult(uint8_t *out, const DebugResult &packet);

        /**
         * @brief DebugEventの既存wire配置。
         */
        struct DebugEventLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t state = 1; ///< フィールド位置。
            static constexpr size_t code = 2; ///< フィールド位置。
            static constexpr size_t error = 3; ///< フィールド位置。
            static constexpr size_t stopId = 4; ///< フィールド位置。
            static constexpr size_t revision = 8; ///< フィールド位置。
            static constexpr size_t size = 12; ///< フィールド位置。
            static constexpr size_t pc = 16; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DebugEvent {
            uint8_t version; ///< wire上の値。
            uint8_t state; ///< wire上の値。
            uint8_t code; ///< wire上の値。
            uint8_t error; ///< wire上の値。
            uint32_t stopId; ///< wire上の値。
            uint32_t revision; ///< wire上の値。
            uint32_t size; ///< wire上の値。
            uint32_t pc; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 20バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DebugEvent readDebugEvent(const uint8_t *data);
        /**
         * @brief 固定長の値を書き込む。
         * @param out 20バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeDebugEvent(uint8_t *out, const DebugEvent &packet);

        /**
         * @brief SnapshotHeaderの既存wire配置。
         */
        struct SnapshotHeaderLayout {
            static constexpr size_t ByteLength = 24; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 6; ///< 宣言した既定値。
            static constexpr size_t reason = 1; ///< フィールド位置。
            static constexpr size_t slotBytes = 2; ///< フィールド位置。
            static constexpr size_t pc = 4; ///< フィールド位置。
            static constexpr size_t bp = 8; ///< フィールド位置。
            static constexpr size_t sp = 12; ///< フィールド位置。
            static constexpr size_t globals = 16; ///< フィールド位置。
            static constexpr size_t stack = 20; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct SnapshotHeader {
            uint8_t version; ///< wire上の値。
            uint8_t reason; ///< wire上の値。
            uint16_t slotBytes; ///< wire上の値。
            uint32_t pc; ///< wire上の値。
            uint32_t bp; ///< wire上の値。
            uint32_t sp; ///< wire上の値。
            uint32_t globals; ///< wire上の値。
            uint32_t stack; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 24バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeSnapshotHeader(uint8_t *out, const SnapshotHeader &packet);

        /**
         * @brief SnapshotValueの既存wire配置。
         */
        struct SnapshotValueLayout {
            static constexpr size_t ByteLength = 8; ///< 固定領域の長さ。
            static constexpr size_t tag = 0; ///< フィールド位置。
            static constexpr size_t reserved = 1; ///< フィールド位置。
            static constexpr size_t classId = 2; ///< フィールド位置。
            static constexpr size_t payload = 4; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct SnapshotValue {
            uint8_t tag; ///< wire上の値。
            uint8_t reserved; ///< wire上の値。
            uint16_t classId; ///< wire上の値。
            uint32_t payload; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 8バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeSnapshotValue(uint8_t *out, const SnapshotValue &packet);

        /**
         * @brief StringHeaderの既存wire配置。
         */
        struct StringHeaderLayout {
            static constexpr size_t ByteLength = 8; ///< 固定領域の長さ。
            static constexpr size_t id = 0; ///< フィールド位置。
            static constexpr size_t length = 4; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct StringHeader {
            uint32_t id; ///< wire上の値。
            uint32_t length; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 8バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeStringHeader(uint8_t *out, const StringHeader &packet);

        /**
         * @brief Word32の既存wire配置。
         */
        struct Word32Layout {
            static constexpr size_t ByteLength = 4; ///< 固定領域の長さ。
            static constexpr size_t value = 0; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct Word32 {
            uint32_t value; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 4バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeWord32(uint8_t *out, const Word32 &packet);

        /**
         * @brief Pcの既存wire配置。
         */
        struct PcLayout {
            static constexpr size_t ByteLength = 2; ///< 固定領域の長さ。
            static constexpr size_t value = 0; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct Pc {
            uint16_t value; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 2バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        Pc readPc(const uint8_t *data);

        /**
         * @brief RemoteHeaderの既存wire配置。
         */
        struct RemoteHeaderLayout {
            static constexpr size_t ByteLength = 8; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t sequence = 2; ///< フィールド位置。
            static constexpr size_t nonce = 4; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RemoteHeader {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t sequence; ///< wire上の値。
            uint32_t nonce; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 8バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        RemoteHeader readRemoteHeader(const uint8_t *data);

        /**
         * @brief RemoteAckの既存wire配置。
         */
        struct RemoteAckLayout {
            static constexpr size_t ByteLength = 12; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t sequence = 2; ///< フィールド位置。
            static constexpr size_t nonce = 4; ///< フィールド位置。
            static constexpr size_t id = 8; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RemoteAck {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t sequence; ///< wire上の値。
            uint32_t nonce; ///< wire上の値。
            uint32_t id; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 12バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        RemoteAck readRemoteAck(const uint8_t *data);

        /**
         * @brief RemoteResultの既存wire配置。
         */
        struct RemoteResultLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t op = 1; ///< フィールド位置。
            static constexpr size_t sequence = 2; ///< フィールド位置。
            static constexpr size_t nonce = 4; ///< フィールド位置。
            static constexpr size_t code = 8; ///< フィールド位置。
            static constexpr size_t state = 9; ///< フィールド位置。
            static constexpr size_t received = 10; ///< フィールド位置。
            static constexpr size_t reserved = 12; ///< フィールド位置。
            static constexpr uint32_t reservedDefault = 0; ///< 宣言した既定値。
            static constexpr size_t extra = 16; ///< フィールド位置。
            static constexpr uint32_t extraDefault = 0; ///< 宣言した既定値。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RemoteResult {
            uint8_t version; ///< wire上の値。
            uint8_t op; ///< wire上の値。
            uint16_t sequence; ///< wire上の値。
            uint32_t nonce; ///< wire上の値。
            uint8_t code; ///< wire上の値。
            uint8_t state; ///< wire上の値。
            uint16_t received; ///< wire上の値。
            uint32_t reserved; ///< wire上の値。
            uint32_t extra; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 20バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeRemoteResult(uint8_t *out, const RemoteResult &packet);

        /**
         * @brief RemoteEventの既存wire配置。
         */
        struct RemoteEventLayout {
            static constexpr size_t ByteLength = 20; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t kind = 1; ///< フィールド位置。
            static constexpr size_t nonce = 2; ///< フィールド位置。
            static constexpr size_t id = 6; ///< フィールド位置。
            static constexpr size_t object = 10; ///< フィールド位置。
            static constexpr size_t method = 12; ///< フィールド位置。
            static constexpr size_t argc = 14; ///< フィールド位置。
            static constexpr uint32_t argcMax = 1; ///< 宣言した範囲・予約値。
            static constexpr size_t error = 15; ///< フィールド位置。
            static constexpr size_t value = 16; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RemoteEvent {
            uint8_t version; ///< wire上の値。
            uint8_t kind; ///< wire上の値。
            uint32_t nonce; ///< wire上の値。
            uint32_t id; ///< wire上の値。
            uint16_t object; ///< wire上の値。
            uint16_t method; ///< wire上の値。
            uint8_t argc; ///< wire上の値。
            uint8_t error; ///< wire上の値。
            int32_t value; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 20バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeRemoteEvent(uint8_t *out, const RemoteEvent &packet);

        /**
         * @brief RegistryHeaderの既存wire配置。
         */
        struct RegistryHeaderLayout {
            static constexpr size_t ByteLength = 4; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t count = 1; ///< フィールド位置。
            static constexpr size_t reserved = 2; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RegistryHeader {
            uint8_t version; ///< wire上の値。
            uint8_t count; ///< wire上の値。
            uint16_t reserved; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 4バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        RegistryHeader readRegistryHeader(const uint8_t *data);

        /**
         * @brief RegistryRecordの既存wire配置。
         */
        struct RegistryRecordLayout {
            static constexpr size_t ByteLength = 10; ///< 固定領域の長さ。
            static constexpr size_t native = 0; ///< フィールド位置。
            static constexpr size_t object = 2; ///< フィールド位置。
            static constexpr size_t method = 4; ///< フィールド位置。
            static constexpr size_t classId = 6; ///< フィールド位置。
            static constexpr size_t argc = 8; ///< フィールド位置。
            static constexpr size_t reserved = 9; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct RegistryRecord {
            uint16_t native; ///< wire上の値。
            uint16_t object; ///< wire上の値。
            uint16_t method; ///< wire上の値。
            uint16_t classId; ///< wire上の値。
            uint8_t argc; ///< wire上の値。
            uint8_t reserved; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 10バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        RegistryRecord readRegistryRecord(const uint8_t *data);

        /**
         * @brief ProvisionFrameの既存wire配置。
         */
        struct ProvisionFrameLayout {
            static constexpr size_t ByteLength = 1; ///< 固定領域の長さ。
            static constexpr size_t op = 0; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct ProvisionFrame {
            uint8_t op; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 1バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        ProvisionFrame readProvisionFrame(const uint8_t *data);

        /**
         * @brief DeviceTagの既存wire配置。
         */
        struct DeviceTagLayout {
            static constexpr size_t ByteLength = 1; ///< 固定領域の長さ。
            static constexpr size_t deviceType = 0; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DeviceTag {
            uint8_t deviceType; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 1バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DeviceTag readDeviceTag(const uint8_t *data);

        /**
         * @brief DeviceServoの既存wire配置。
         */
        struct DeviceServoLayout {
            static constexpr size_t ByteLength = 3; ///< 固定領域の長さ。
            static constexpr size_t deviceType = 0; ///< フィールド位置。
            static constexpr size_t channel = 1; ///< フィールド位置。
            static constexpr uint32_t channelMax = 15; ///< 宣言した範囲・予約値。
            static constexpr size_t mode = 2; ///< フィールド位置。
            static constexpr uint32_t modeMax = 1; ///< 宣言した範囲・予約値。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DeviceServo {
            uint8_t deviceType; ///< wire上の値。
            uint8_t channel; ///< wire上の値。
            uint8_t mode; ///< wire上の値。
        };
        /**
         * @brief 検査済み領域を復号する。
         * @param data 3バイト以上の領域。
         * @return bytesはdataと同じ寿命の借用。
         */
        DeviceServo readDeviceServo(const uint8_t *data);

        /**
         * @brief TelemetryHeaderの既存wire配置。
         */
        struct TelemetryHeaderLayout {
            static constexpr size_t ByteLength = 8; ///< 固定領域の長さ。
            static constexpr size_t version = 0; ///< フィールド位置。
            static constexpr uint32_t versionDefault = 3; ///< 宣言した既定値。
            static constexpr size_t flags = 1; ///< フィールド位置。
            static constexpr size_t sequence = 2; ///< フィールド位置。
            static constexpr size_t millis = 4; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct TelemetryHeader {
            uint8_t version; ///< wire上の値。
            uint8_t flags; ///< wire上の値。
            uint16_t sequence; ///< wire上の値。
            uint32_t millis; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 8バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeTelemetryHeader(uint8_t *out, const TelemetryHeader &packet);

        /**
         * @brief ImuRecordの既存wire配置。
         */
        struct ImuRecordLayout {
            static constexpr size_t ByteLength = 13; ///< 固定領域の長さ。
            static constexpr size_t deviceType = 0; ///< フィールド位置。
            static constexpr size_t accX = 1; ///< フィールド位置。
            static constexpr size_t accY = 3; ///< フィールド位置。
            static constexpr size_t accZ = 5; ///< フィールド位置。
            static constexpr size_t gyroX = 7; ///< フィールド位置。
            static constexpr size_t gyroY = 9; ///< フィールド位置。
            static constexpr size_t gyroZ = 11; ///< フィールド位置。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct ImuRecord {
            uint8_t deviceType; ///< wire上の値。
            int16_t accX; ///< wire上の値。
            int16_t accY; ///< wire上の値。
            int16_t accZ; ///< wire上の値。
            int16_t gyroX; ///< wire上の値。
            int16_t gyroY; ///< wire上の値。
            int16_t gyroZ; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 13バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeImuRecord(uint8_t *out, const ImuRecord &packet);

        /**
         * @brief DistanceRecordの既存wire配置。
         */
        struct DistanceRecordLayout {
            static constexpr size_t ByteLength = 3; ///< 固定領域の長さ。
            static constexpr size_t deviceType = 0; ///< フィールド位置。
            static constexpr size_t distanceMm = 1; ///< フィールド位置。
            static constexpr uint32_t distanceMmMin = 20; ///< 宣言した範囲・予約値。
            static constexpr uint32_t distanceMmMax = 4000; ///< 宣言した範囲・予約値。
            static constexpr uint32_t distanceMmSentinel = 65535; ///< 宣言した範囲・予約値。
        };
        /**
         * @brief 復号値。bytesは受信バッファーを借用し、直接構造体を送らない。
         */
        struct DistanceRecord {
            uint8_t deviceType; ///< wire上の値。
            uint16_t distanceMm; ///< wire上の値。
        };
        /**
         * @brief 固定長の値を書き込む。
         * @param out 3バイト以上の出力領域。
         * @param packet 幅とbytesの寿命を保証した値。
         */
        void writeDistanceRecord(uint8_t *out, const DistanceRecord &packet);

    }
}
namespace uroa {
    namespace wire {
        /**
         * @brief 生成元の固定値・範囲・予約値を検査する。
         * @param packet 復号した値。
         * @return wire上の値が有効ならtrue。
         */
        bool validDebugResult(const DebugResult &packet);
        /**
         * @brief 生成元の固定値・範囲・予約値を検査する。
         * @param packet 復号した値。
         * @return wire上の値が有効ならtrue。
         */
        bool validRemoteEvent(const RemoteEvent &packet);
        /**
         * @brief 生成元の固定値・範囲・予約値を検査する。
         * @param packet 復号した値。
         * @return wire上の値が有効ならtrue。
         */
        bool validDeviceServo(const DeviceServo &packet);
        /**
         * @brief 生成元の固定値・範囲・予約値を検査する。
         * @param packet 復号した値。
         * @return wire上の値が有効ならtrue。
         */
        bool validTelemetryHeader(const TelemetryHeader &packet);
        /**
         * @brief 生成元の固定値・範囲・予約値を検査する。
         * @param packet 復号した値。
         * @return wire上の値が有効ならtrue。
         */
        bool validDistanceRecord(const DistanceRecord &packet);
        namespace DeviceInfoRecordsLimits {
            constexpr size_t MaxRecords = 20; ///< 教材の登録件数上限。
            constexpr size_t MaxBytes = 20; ///< 教材の列全体の上限。
        }
        /**
         * @brief 種別からレコード長を求める。
         * @param kind 種別。
         * @return 不明な種別なら0。
         */
        size_t DeviceInfoRecordsRecordLength(uint8_t kind);
        /**
         * @brief 全レコード共通の登録値。存在しないフィールドは宣言した既定値または0。
         */
        struct DeviceInfoRecordsEntry {
            uint8_t deviceType; ///< 復号した登録値。
            uint8_t channel; ///< 復号した登録値。
            uint8_t mode; ///< 復号した登録値。
        };
        /**
         * @brief 登録列を復号・検証する。失敗時の途中出力は採用しない。
         * @param data 入力。空の列はnullptrも可。
         * @param length 入力長。
         * @param out 所有者の一時出力領域。
         * @param capacity 出力件数の上限。
         * @param outCount 成功した場合だけ全件数を設定する。
         * @return 全件が有効ならtrue。空の列も成功。
         */
        bool readDeviceInfoRecords(const uint8_t *data, size_t length, DeviceInfoRecordsEntry *out, size_t capacity, size_t &outCount);
        namespace TelemetryRecordsLimits {
            constexpr size_t MaxRecords = 20; ///< 教材の登録件数上限。
            constexpr size_t MaxBytes = 268; ///< 教材の列全体の上限。
        }
        /**
         * @brief 種別からレコード長を求める。
         * @param kind 種別。
         * @return 不明な種別なら0。
         */
        size_t TelemetryRecordsRecordLength(uint8_t kind);
        /**
         * @brief 同種別の物理サンプルを共有する列の値。呼出し中だけ借用する。
         */
        struct TelemetryRecordsValues {
            const ImuRecord &imuRecord; ///< 計測済みの値。
            const DistanceRecord &distanceRecord; ///< 計測済みの値。
        };
        /**
         * @brief 種別列から必要長を求める。
         * @param kinds 種別列。
         * @param count 件数。
         * @return 不明・オーバーフローなら0。
         */
        size_t TelemetryRecordsLength(const uint8_t *kinds, size_t count);
        /**
         * @brief 全件検証後にヘッダーとレコード列を書く。
         * @param out 出力。
         * @param capacity 容量。
         * @param header ヘッダー。
         * @param kinds 登録順の種別。
         * @param count 件数。
         * @param values 計測済みの値。
         * @return 不正なら0で出力を変えない。
         */
        size_t writeTelemetryRecords(uint8_t *out, size_t capacity, const TelemetryHeader &header, const uint8_t *kinds, size_t count, const TelemetryRecordsValues &values);
    }
}
namespace uroa {
    namespace wire {
        /**
         * @brief 共通転送の操作・領域・位置単位。値は.protoから生成する。
         */
        struct UploadLayout {
            uint8_t begin; ///< beginの宣言値。
            uint8_t data; ///< dataの宣言値。
            uint8_t commit; ///< commitの宣言値。
            uint8_t abort; ///< abortの宣言値。
            uint8_t headerLength; ///< headerLengthの宣言値。
            uint8_t beginLength; ///< beginLengthの宣言値。
            uint8_t dataLength; ///< dataLengthの宣言値。
            uint8_t sizeOffset; ///< sizeOffsetの宣言値。
            uint8_t offsetOffset; ///< offsetOffsetの宣言値。
            uint8_t sizeBytes; ///< sizeBytesの宣言値。
            uint8_t offsetBytes; ///< offsetBytesの宣言値。
            uint8_t unitBytes; ///< unitBytesの宣言値。
            bool acknowledgeEach; ///< acknowledgeEachの宣言値。
            uint32_t receiveTimeoutMs; ///< receiveTimeoutMsの宣言値。
            uint32_t replyTimeoutMs; ///< replyTimeoutMsの宣言値。
            uint32_t pollIntervalMs; ///< pollIntervalMsの宣言値。
        };
        constexpr UploadLayout ProgramUpload{1, 2, 3, 4, 10, 10, 10, 6, 6, 4, 4, 1, false, 15000, 10000, 20}; ///< Programの段階転送。
        constexpr UploadLayout BreakpointsUpload{1, 2, 3, 6, 8, 12, 12, 8, 8, 4, 4, 2, true, 5000, 2500, 8}; ///< Breakpointsの段階転送。
        constexpr UploadLayout PointsUpload{7, 8, 9, 6, 8, 12, 12, 8, 8, 4, 4, 2, true, 5000, 2500, 8}; ///< Pointsの段階転送。
        constexpr UploadLayout RemoteUpload{1, 2, 3, 5, 8, 10, 10, 8, 8, 2, 2, 1, true, 2500, 2500, 10}; ///< Remoteの段階転送。
    }
}
namespace uroa {
    namespace wire {
        /**
         * @brief TransferResultの返信を作る。版・予約領域は生成定義で埋め、未開始の値は省略時0。
         * @param code 機能側が確定した値。
         * @param transfer 機能側が確定した値。
         * @param frame 機能側が確定した値。
         * @param op 機能側が確定した値。
         * @param state 機能側が確定した値。
         * @param received 機能側が確定した値。
         * @param revision 機能側が確定した値。
         * @return 符号化する返信。
         */
        TransferResult makeTransferResult(uint8_t code = 0, uint16_t transfer = 0, uint16_t frame = 0, uint8_t op = 0, uint8_t state = 0, uint32_t received = 0, uint32_t revision = 0);
        /**
         * @brief DebugResultの返信を作る。版・予約領域は生成定義で埋め、未開始の値は省略時0。
         * @param op 機能側が確定した値。
         * @param request 機能側が確定した値。
         * @param code 機能側が確定した値。
         * @param state 機能側が確定した値。
         * @param revision 機能側が確定した値。
         * @param value 機能側が確定した値。
         * @param extra 機能側が確定した値。
         * @return 符号化する返信。
         */
        DebugResult makeDebugResult(uint8_t op = 0, uint16_t request = 0, uint8_t code = 0, uint8_t state = 0, uint32_t revision = 0, uint32_t value = 0, uint32_t extra = 0);
        /**
         * @brief RemoteResultの返信を作る。版・予約領域は生成定義で埋め、未開始の値は省略時0。
         * @param op 機能側が確定した値。
         * @param sequence 機能側が確定した値。
         * @param nonce 機能側が確定した値。
         * @param code 機能側が確定した値。
         * @param state 機能側が確定した値。
         * @param received 機能側が確定した値。
         * @return 符号化する返信。
         */
        RemoteResult makeRemoteResult(uint8_t op = 0, uint16_t sequence = 0, uint32_t nonce = 0, uint8_t code = 0, uint8_t state = 0, uint16_t received = 0);
        /**
         * @brief RemoteEventの返信を作る。版・予約領域は生成定義で埋め、未開始の値は省略時0。
         * @param kind 機能側が確定した値。
         * @param nonce 機能側が確定した値。
         * @param id 機能側が確定した値。
         * @param object 機能側が確定した値。
         * @param method 機能側が確定した値。
         * @param argc 機能側が確定した値。
         * @param error 機能側が確定した値。
         * @param value 機能側が確定した値。
         * @return 符号化する返信。
         */
        RemoteEvent makeRemoteEvent(uint8_t kind = 0, uint32_t nonce = 0, uint32_t id = 0, uint16_t object = 0, uint16_t method = 0, uint8_t argc = 0, uint8_t error = 0, int32_t value = 0);
    }
}
