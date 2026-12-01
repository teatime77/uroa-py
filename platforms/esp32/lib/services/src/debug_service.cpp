/**
 * @file debug_service.cpp
 * @brief VM状態・命令停止点・不変Snapshotを機能として管理する。
 * @details 固定要求は生成したDebugServer、分割受信・応答待ちと配送はRpcが担当する。
 * 本ファイルは命令境界・コード世代・停止IDを検査し、Dataを選択してからACKを公開する。
 */
#include <uroa_wire.generated.h>
#include <Arduino.h>
#include "debug_service.h"
#include "bytecode_format.h"
#include <algorithm>
#include <cstring>
#include <new>

namespace {
    using namespace uroa::wire::DebugCode;
    using namespace uroa::wire::DebugOperation;

}

/**
 * @brief 稼働中の依存先を保持する。
 * @param receiver 受信器。
 * @param vm VM。
 * @param transport 通信共通窓口。
 */
DebugService::DebugService(ProgramService &receiver, BytecodeVM &vm, ControlTransport &transport, uroa::Rpc &rpc)
    : receiver_(receiver), vm_(vm), rpc_(rpc), transport_(transport) {
}

/**
 * @brief 検証済みの現イメージから命令列を取得する。
 * @param length 命令長。
 * @return 命令列。
 */
uint8_t *DebugService::code(uint32_t &length) {
    BytecodeFormat::Image view;
    if (!BytecodeFormat::parseImage(receiver_.image, receiver_.programLength, view)) {
        return nullptr;
    }
    length = view.codeLength;
    return receiver_.image + (view.code - receiver_.image);
}

/**
 * @brief 同じイメージの命令先頭だけを元へ戻す。
 */
void DebugService::clearFlags() {
    if (revision_ != receiver_.programRevision) {
        return;
    }
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    for (uint32_t pc = 0; bytes && pc < length;) {
        const uint8_t opcode = bytes[pc] & BytecodeFormat::OpcodeMask;
        const uint32_t size = BytecodeFormat::instructionLength(opcode);
        if (size == 0 || size > length - pc) {
            return;
        }
        bytes[pc] = opcode;
        pc += size;
    }
}

/**
 * @brief Snapshotの寿命を終了させる。Stop後は古いデータを返さない。
 */
void DebugService::invalidateSnapshot() {
    snapshot_.reset();
    snapshotLength_ = 0;
    snapshotAttempted_ = false;
    snapshotError_ = Ok;
}

/**
 * @brief 接続変更・期限・要求をloop()で処理する。
 * @param enabled 現接続で処理可能。
 * @param session 受信元と接続世代。
 * @details 切断・Wi-Fi切替では命令フラグとステップ用停止点を失効させる。
 */
void DebugService::process(bool enabled, ControlSession session) {
    const bool changed =
        enabled != enabled_ || session.source != session_.source || session.generation != session_.generation;
    if (changed || revision_ != receiver_.programRevision) {
        clearFlags();
        vm_.clearDebugPoints();
        invalidateSnapshot();
        enabled_ = enabled;
        session_ = session;
        revision_ = receiver_.programRevision;
        std::memset(event_, 0, sizeof event_);
    }
}

/**
 * @brief 全PCの順序・命令境界を確認した後だけフラグを全置換する。
 * @return 成功時true。
 * @details
 * 対象コードはprogramRevisionで識別する。変更するのは検証済み命令先頭のbit7だけで、
 * プログラム世代は変えない。ステップ用の転送ではVMの独立した停止点表へ設定する。
 */
bool DebugService::applyPcs(uroa::RpcByteView body, bool points) {
    if (body.length % uroa::wire::PcLayout::ByteLength != 0) {
        return false;
    }
    const uint32_t count = body.length / uroa::wire::PcLayout::ByteLength;
    // ESP32はlittle endian。new[]の領域はuint16_tにも整列し、生成codecのPC列をそのまま借用する。
    const auto *pcs = reinterpret_cast<const uint16_t *>(body.data);
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    if (!bytes) {
        return false;
    }
    uint32_t selected = 0;
    for (uint32_t pc = 0; pc < length;) {
        const uint8_t opcode = bytes[pc] & BytecodeFormat::OpcodeMask;
        const uint32_t size = BytecodeFormat::instructionLength(opcode);
        if (size == 0 || size > length - pc || (selected < count && pcs[selected] < pc)) {
            return false;
        }
        if (selected < count && pcs[selected] == pc) {
            ++selected;
        }
        pc += size;
    }
    if (selected != count || !transport_.isCurrent(session_)) {
        return false;
    }
    if (points) {
        return vm_.configureDebugPoints(pcs, count, bytes, length);
    }
    clearFlags();
    for (uint32_t index = 0; index < count; ++index) {
        bytes[pcs[index]] |= BytecodeFormat::BreakpointFlag;
    }
    return true;
}

/**
 * @brief 受信器が全件検証した行PCとステップPCを開始前に設定する。
 * @return 設定成功。
 */
bool DebugService::installDeployment() {
    uint32_t length = 0;
    uint8_t *bytes = code(length);
    if (!bytes || !transport_.isCurrent(session_) ||
        !vm_.configureDebugPoints(receiver_.stepPoints, receiver_.stepCount, bytes, length)) {
        return false;
    }
    clearFlags();
    for (uint32_t index = 0; index < receiver_.breakpointCount; ++index) {
        bytes[receiver_.breakpoints[index]] |= BytecodeFormat::BreakpointFlag;
    }
    return true;
}

/**
 * @brief 要求ACKをReadへ公開する。
 * @details 版・予約領域は生成したmakeDebugResultで埋め、操作の結果値とVM状態だけを渡す。
 * @param code 結果。
 * @param value 操作別値。
 * @param extra 操作別値。
 */
void DebugService::reply(Code code, uint32_t value, uint32_t extra) {
    const auto packet = uroa::wire::makeDebugResult(operation_, requestId_, static_cast<uint8_t>(code),
        static_cast<uint8_t>(vm_.state), receiver_.programRevision, value, extra);
    uint8_t result[uroa::wire::DebugResultLayout::ByteLength];
    uroa::wire::writeDebugResult(result, packet);
    rpc_.publish(static_cast<uint16_t>(uroa::ProtocolChannelId::DebugResult), uroa::RpcByteView(result, sizeof result),
        session_);
}

/**
 * @copydoc DebugService::begin
 */
bool DebugService::begin(const uroa::wire::DebugHeader &header) {
    requestId_ = header.request;
    operation_ = header.op;
    return true;
}

/**
 * @copydoc DebugService::currentProgram
 */
bool DebugService::currentProgram(uint32_t revision) {
    if (!receiver_.program || revision != receiver_.programRevision) {
        reply(Stale);
        return false;
    }
    return true;
}

/**
 * @copydoc DebugService::query
 */
void DebugService::query() {
    reply(Ok, 0, receiver_.programLength);
}

/**
 * @copydoc DebugService::clear
 */
void DebugService::clear() {
    reply(Ok);
}

/**
 * @copydoc DebugService::chunk
 */
void DebugService::chunk(uint32_t stopId, uint32_t offset) {
    if (vm_.state != BytecodeVM::State::Paused || !snapshot_ || stopId != stopId_) {
        reply(Stale);
    }
    else if (offset >= snapshotLength_) {
        reply(Range);
    }
    else {
        const uint32_t size =
            std::min<uint32_t>(snapshotLength_ - offset, uroa::wire::SnapshotTransferLimits::ChunkBytes);
        rpc_.publish(static_cast<uint16_t>(uroa::ProtocolChannelId::DebugData),
            uroa::RpcByteView(snapshot_.get() + offset, size), session_);
        reply(Ok, offset, size);
    }
}

/**
 * @copydoc DebugService::execute
 */
void DebugService::execute(uint8_t action, uint32_t stopId) {
    if (vm_.state != BytecodeVM::State::Paused || !snapshot_ || stopId != stopId_) {
        reply(Stale);
        return;
    }
    if (!vm_.resumeDebug(static_cast<BytecodeVM::DebugAction>(action))) {
        reply(Invalid);
        return;
    }
    invalidateSnapshot();
    reply(Ok, stopId);
    // 同じ周回で再停止しても新しいstopIdを発行し、旧Snapshotと区別する。
    publishState();
}

/**
 * @brief 状態変化とRunningの進捗を通知する。Event v3の契約はWebのdebug-protocol.ts先頭を参照する。
 * @details
 * PausedはVMだけを止め、既存の出力・補間は維持する。既存Stop・切断・通信期限の停止は優先する。
 * 停止値は一度だけコピーして保持し、再開時はinvalidateSnapshot()で失効させる。
 */
void DebugService::publishState() {
    if (!enabled_) {
        return;
    }
    const uint32_t now = millis();
    const auto previous = uroa::wire::readDebugEvent(event_);
    if (vm_.state == BytecodeVM::State::Running && previous.version == uroa::wire::DebugEventLayout::versionDefault &&
        previous.state == uint8_t(vm_.state) && previous.revision == receiver_.programRevision &&
        uint32_t(now - lastProgressMs_) < 1000) {
        return;
    }
    if (vm_.state != BytecodeVM::State::Paused) {
        invalidateSnapshot();
    }
    else if (!snapshotAttempted_) {
        snapshotAttempted_ = true;
        if (stopId_ == UINT32_MAX) {
            snapshotError_ = Range;
        }
        else {
            ++stopId_;
            snapshotLength_ = vm_.debugSnapshotLength();
            if (snapshotLength_ != 0) {
                snapshot_.reset(new (std::nothrow) uint8_t[snapshotLength_]);
            }
            if (snapshotLength_ == 0) {
                snapshotError_ = Invalid;
            }
            else if (!snapshot_) {
                snapshotLength_ = 0;
                snapshotError_ = Memory;
            }
            else if (!vm_.copyDebugSnapshot(snapshot_.get(), snapshotLength_)) {
                snapshot_.reset();
                snapshotLength_ = 0;
                snapshotError_ = Invalid;
            }
        }
    }
    const bool paused = vm_.state == BytecodeVM::State::Paused;
    const uroa::wire::DebugEvent packet{uroa::wire::DebugEventLayout::versionDefault, static_cast<uint8_t>(vm_.state),
        static_cast<uint8_t>(snapshotError_),
        static_cast<uint8_t>(vm_.state == BytecodeVM::State::Error ? uint8_t(vm_.error) : 0),
        paused                                      ? stopId_
            : vm_.state == BytecodeVM::State::Error ? vm_.errorPc
                                                    : 0,
        receiver_.programRevision, paused ? snapshotLength_ : vm_.instructions, paused ? 0 : vm_.pc};
    uint8_t event[uroa::wire::DebugEventLayout::ByteLength];
    uroa::wire::writeDebugEvent(event, packet);
    if (std::memcmp(event_, event, sizeof event_) != 0) {
        std::memcpy(event_, event, sizeof event_);
        lastProgressMs_ = now;
        rpc_.publish(static_cast<uint16_t>(uroa::ProtocolChannelId::DebugEvent),
            uroa::RpcByteView(event_, sizeof event_), session_);
    }
}

/**
 * @copydoc DebugService::accept
 */
void DebugService::accept(const uroa::RpcContext &request, uroa::RpcByteView bytes) {
    session_ = ControlSession(request.source, request.generation);
    uroa::wire::DebugServer::dispatch(bytes.data, bytes.length, *this);
}
