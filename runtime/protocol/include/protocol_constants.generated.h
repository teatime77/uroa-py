/**
 * @file protocol_constants.generated.h
 * @brief protocol.protoと参照先から自動生成。編集は生成元で行う。
 */
#pragma once
#include <stdint.h>

namespace uroa {
    /**
     * @brief CommandOpcodeの番号。
     */
    enum class CommandOpcode : uint8_t {
        COMMAND_UNSPECIFIED = 0, ///< COMMAND_UNSPECIFIED。
        ARM = 1, ///< ARM。
        MOVE = 2, ///< MOVE。
        STOP = 3, ///< STOP。
        STREAM = 4, ///< STREAM。
        PING = 5, ///< PING。
        INFO = 6, ///< INFO。
        DISABLE = 7, ///< DISABLE。
        ARM_SPEED = 8, ///< ARM_SPEED。
        SET_SPEED = 9, ///< SET_SPEED。
        VM_START = 10, ///< VM_START。
        VM_STOP = 11, ///< VM_STOP。
    };

    /**
     * @brief RemoteOperationの番号。
     */
    enum class RemoteOperation : uint8_t {
        None = 0, ///< None。
        Begin = 1, ///< Begin。
        Data = 2, ///< Data。
        Commit = 3, ///< Commit。
        Acknowledge = 4, ///< Acknowledge。
        End = 5, ///< End。
        ResultBegin = 6, ///< ResultBegin。
        ResultData = 7, ///< ResultData。
        ResultCommit = 8, ///< ResultCommit。
        Select = 9, ///< Select。
    };

    /**
     * @brief RpcCodeの番号。
     */
    enum class RpcCode : uint8_t {
        Ok = 0, ///< Ok。
        Cancelled = 1, ///< Cancelled。
        DeadlineExceeded = 2, ///< DeadlineExceeded。
        Unavailable = 3, ///< Unavailable。
        Unsupported = 4, ///< Unsupported。
        InvalidArgument = 5, ///< InvalidArgument。
        Busy = 6, ///< Busy。
        Device = 7, ///< Device。
        Internal = 8, ///< Internal。
    };

    /**
     * @brief RemoteKindの番号。
     */
    enum class RemoteKind : uint8_t {
        Empty = 0, ///< Empty。
        Request = 1, ///< Request。
        Fault = 2, ///< Fault。
    };

    /**
     * @brief DataTypeの番号。
     */
    enum class DataType : uint8_t {
        None = 0, ///< None。
        Uint8 = 1, ///< Uint8。
        Float32 = 2, ///< Float32。
    };

    /**
     * @brief ValueTagの番号。
     */
    enum class ValueTag : uint8_t {
        None = 0, ///< None。
        Integer = 1, ///< Integer。
        Float = 2, ///< Float。
        String = 3, ///< String。
        Array = 4, ///< Array。
    };

    /**
     * @brief TransferPhaseの番号。
     */
    enum class TransferPhase : uint8_t {
        None = 0, ///< None。
        Begin = 1, ///< Begin。
        Data = 2, ///< Data。
        Commit = 3, ///< Commit。
        Abort = 4, ///< Abort。
    };

    /**
     * @brief TransferGroupの番号。
     */
    enum class TransferGroup : uint8_t {
        None = 0, ///< None。
        Program = 1, ///< Program。
        Breakpoints = 2, ///< Breakpoints。
        Points = 3, ///< Points。
        Registry = 4, ///< Registry。
        RemoteResult = 5, ///< RemoteResult。
        Wifi = 6, ///< Wifi。
    };

    /**
     * @brief Callの番号。
     */
    enum class Call : uint8_t {
        Unspecified = 0, ///< Unspecified。
        Register = 1, ///< Register。
        Upload = 2, ///< Upload。
        Breakpoints = 3, ///< Breakpoints。
        Observe = 4, ///< Observe。
        Execute = 5, ///< Execute。
        WifiInfo = 6, ///< WifiInfo。
        WifiScan = 7, ///< WifiScan。
        WifiConfigure = 8, ///< WifiConfigure。
        WifiForget = 9, ///< WifiForget。
        Registry = 10, ///< Registry。
        Acknowledge = 11, ///< Acknowledge。
        End = 12, ///< End。
    };

    /**
     * @brief Channelの番号。
     */
    enum class ProtocolChannelId : uint8_t {
        Unspecified = 0, ///< Unspecified。
        Command = 1, ///< Command。
        Telemetry = 2, ///< Telemetry。
        Status = 3, ///< Status。
        WifiConfig = 4, ///< WifiConfig。
        WifiResult = 5, ///< WifiResult。
        DeviceInfo = 6, ///< DeviceInfo。
        Program = 7, ///< Program。
        ProgramResult = 8, ///< ProgramResult。
        DebugControl = 9, ///< DebugControl。
        DebugResult = 10, ///< DebugResult。
        DebugEvent = 11, ///< DebugEvent。
        DebugData = 12, ///< DebugData。
        RemoteControl = 13, ///< RemoteControl。
        RemoteResult = 14, ///< RemoteResult。
        RemoteEvent = 15, ///< RemoteEvent。
        RemoteData = 16, ///< RemoteData。
    };

    /**
     * @brief StatusCodeの番号。
     */
    enum class StatusCode : uint8_t {
        CODE_OK = 0, ///< CODE_OK。
        CODE_FORMAT = 1, ///< CODE_FORMAT。
        CODE_RANGE = 2, ///< CODE_RANGE。
        CODE_NOT_ARMED = 3, ///< CODE_NOT_ARMED。
        CODE_HARDWARE = 4, ///< CODE_HARDWARE。
        CODE_BUSY = 5, ///< CODE_BUSY。
        CODE_IO_ERROR = 6, ///< CODE_IO_ERROR。
        CODE_MODE = 7, ///< CODE_MODE。
    };

    /**
     * @brief TransferOperationの番号。
     */
    enum class TransferOperation : uint8_t {
        None = 0, ///< None。
        Begin = 1, ///< Begin。
        Data = 2, ///< Data。
        Commit = 3, ///< Commit。
        Abort = 4, ///< Abort。
    };

    /**
     * @brief TransferCodeの番号。
     */
    enum class TransferCode : uint8_t {
        Ok = 0, ///< Ok。
        Format = 1, ///< Format。
        Order = 2, ///< Order。
        Range = 3, ///< Range。
        Memory = 4, ///< Memory。
        Reserved5 = 5, ///< Reserved5。
        Invalid = 6, ///< Invalid。
        Timeout = 7, ///< Timeout。
        Busy = 8, ///< Busy。
        Start = 9, ///< Start。
    };

    /**
     * @brief TransferStateの番号。
     */
    enum class TransferState : uint8_t {
        Idle = 0, ///< Idle。
        Receiving = 1, ///< Receiving。
        Ready = 2, ///< Ready。
        Failed = 3, ///< Failed。
        Started = 4, ///< Started。
    };

    /**
     * @brief DebugCodeの番号。
     */
    enum class DebugCode : uint8_t {
        Ok = 0, ///< Ok。
        Format = 1, ///< Format。
        Order = 2, ///< Order。
        Range = 3, ///< Range。
        Memory = 4, ///< Memory。
        Reserved5 = 5, ///< Reserved5。
        Invalid = 6, ///< Invalid。
        Busy = 7, ///< Busy。
        Stale = 8, ///< Stale。
        Timeout = 9, ///< Timeout。
    };

    /**
     * @brief DebugOperationの番号。
     */
    enum class DebugOperation : uint8_t {
        None = 0, ///< None。
        Begin = 1, ///< Begin。
        Data = 2, ///< Data。
        Commit = 3, ///< Commit。
        Query = 4, ///< Query。
        Chunk = 5, ///< Chunk。
        Clear = 6, ///< Clear。
        PointsBegin = 7, ///< PointsBegin。
        PointsData = 8, ///< PointsData。
        PointsCommit = 9, ///< PointsCommit。
        Continue = 10, ///< Continue。
        Over = 11, ///< Over。
        In = 12, ///< In。
        Out = 13, ///< Out。
    };

    /**
     * @brief ProvisionOperationの番号。
     */
    enum class ProvisionOperation : uint8_t {
        Reset = 0, ///< Reset。
        Append = 1, ///< Append。
        Commit = 2, ///< Commit。
    };

    /**
     * @brief DeviceKindの番号。
     */
    enum class DeviceKind : uint8_t {
        IMU6Axis = 0, ///< IMU6Axis。
        IMU9Axis = 1, ///< IMU9Axis。
        UltrasonicDistanceSensor = 2, ///< UltrasonicDistanceSensor。
        Camera = 3, ///< Camera。
        ServoMotor = 128, ///< ServoMotor。
    };

    /**
     * @brief 共通の期限と容量。型別・経路別に期限を増やさない。
     */
    struct RpcLimits {
        static constexpr uint32_t ResultTimeoutMs = 10000; ///< resultTimeoutMs。
        static constexpr uint32_t TransferIdleTimeoutMs = 5000; ///< transferIdleTimeoutMs。
        static constexpr uint32_t PendingCalls = 32; ///< pendingCalls。
        static constexpr uint32_t RemoteRequests = 8; ///< remoteRequests。
        static constexpr uint32_t RemoteBindings = 32; ///< remoteBindings。
        static constexpr uint32_t Arguments = 32; ///< arguments。
        static constexpr uint32_t StringBytes = 1024; ///< stringBytes。
        static constexpr uint32_t RemoteBodyBytes = 8192; ///< remoteBodyBytes。
        static constexpr uint32_t CodeImageBytes = 131072; ///< codeImageBytes。
        static constexpr uint32_t SnapshotBytes = 262144; ///< snapshotBytes。
        static constexpr uint32_t PollMs = 100; ///< pollMs。
    };
    /**
     * @brief 生成したGATTサービスのUUID。
     */
    constexpr char ProtocolServiceUuid[] = "f3641400-00b0-4240-ba50-05ca45bf8abc";

    /**
     * @brief 生成窓口の最大長と配列の上限。
     */
    struct ProtocolChannelLimits {
        static constexpr uint32_t Command = 10; ///< Commandの最大バイト数。
        static constexpr uint32_t Telemetry = 268; ///< Telemetryの最大バイト数。
        static constexpr uint32_t Status = 12; ///< Statusの最大バイト数。
        static constexpr uint32_t WifiConfig = 20; ///< WifiConfigの最大バイト数。
        static constexpr uint32_t WifiResult = 512; ///< WifiResultの最大バイト数。
        static constexpr uint32_t DeviceInfo = 20; ///< DeviceInfoの最大バイト数。
        static constexpr uint32_t Program = 1024; ///< Programの最大バイト数。
        static constexpr uint32_t ProgramResult = 20; ///< ProgramResultの最大バイト数。
        static constexpr uint32_t DebugControl = 20; ///< DebugControlの最大バイト数。
        static constexpr uint32_t DebugResult = 20; ///< DebugResultの最大バイト数。
        static constexpr uint32_t DebugEvent = 20; ///< DebugEventの最大バイト数。
        static constexpr uint32_t DebugData = 20; ///< DebugDataの最大バイト数。
        static constexpr uint32_t RemoteControl = 1024; ///< RemoteControlの最大バイト数。
        static constexpr uint32_t RemoteResult = 20; ///< RemoteResultの最大バイト数。
        static constexpr uint32_t RemoteEvent = 20; ///< RemoteEventの最大バイト数。
        static constexpr uint32_t RemoteData = 1024; ///< RemoteDataの最大バイト数。
        static constexpr uint16_t Count = 17; ///< 0を含む配列の要素数。
        static constexpr uint32_t MaximumFrame = 1024; ///< 全窓口の最大フレーム。
        static constexpr uint32_t EventMaximum = 268; ///< イベントフレームの最大長。
    };
}
