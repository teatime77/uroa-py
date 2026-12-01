/**
 * @file program_service.cpp
 * @brief 完成したバンドルの意味検証と所有権の受け取り。
 */
#include "program_service.h"
#include "bytecode_validation.h"
#include <cstring>
#include <new>
using BytecodeFormat::Opcode;

namespace {
    using namespace uroa::wire::TransferCode;

    /**
     * @brief 非整列のlittle endian値を読む。
     * @param p 2バイトの先頭。
     * @return uint16値。
     */
    uint16_t read16(const uint8_t *p) {
        return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
    }
}

/**
 * @copydoc ProgramService::validatePcs
 */
bool ProgramService::validatePcs(const uint8_t *image, size_t imageLength, const uint8_t *pcs, uint32_t count) {
    BytecodeFormat::Image view;
    if (!BytecodeFormat::parseImage(image, imageLength, view)) {
        return false;
    }
    const uint32_t length = view.codeLength;
    uint32_t selected = 0;
    for (uint32_t pc = 0; pc < length;) {
        if (selected < count && read16(pcs + selected * 2) < pc) {
            return false;
        }
        if (selected < count && read16(pcs + selected * 2) == pc) {
            if (selected && read16(pcs + selected * 2) <= read16(pcs + (selected - 1) * 2)) {
                return false;
            }
            ++selected;
        }
        const uint32_t size = BytecodeFormat::instructionLength(view.code[pc]);
        if (size == 0 || size > length - pc) {
            return false;
        }
        pc += size;
    }
    return selected == count;
}

/**
 * @copydoc ProgramService::adopt
 */
uroa::wire::TransferCode::Value ProgramService::adopt(uroa::RpcOwnedBytes &&body) {
    if (body.length < uroa::wire::BundleHeaderLayout::ByteLength || !body.data) {
        return Format;
    }
    const uint8_t *p = body.data.get();
    // BEGINでヘッダーを収める全長を確認し、全バイト受信後にだけ呼ぶ。
    const auto header = uroa::wire::readBundleHeader(p);
    const uint32_t length = header.length;
    const uint32_t bpCount = header.breakpoints;
    const uint32_t pointsCount = header.points;
    const size_t pcOffset = uroa::wire::BundleHeaderLayout::ByteLength + size_t(length) + length % 2;
    if (header.signature != uroa::wire::BundleHeaderLayout::signatureDefault ||
        header.version != uroa::wire::BundleHeaderLayout::versionDefault || header.flags > 1 || length < 16 ||
        length > MaxLength || bpCount > uroa::wire::ProgramBundleLimits::Breakpoints ||
        pointsCount > uroa::wire::ProgramBundleLimits::Points ||
        uint64_t(pcOffset) + uint64_t(bpCount + pointsCount) * 2 != body.length) {
        return Format;
    }
    const auto valid = BytecodeFormat::validateImage(p + uroa::wire::BundleHeaderLayout::ByteLength, length);
    if (valid != BytecodeFormat::Validation::Ok ||
        !validatePcs(p + uroa::wire::BundleHeaderLayout::ByteLength, length, p + pcOffset, bpCount) ||
        !validatePcs(p + uroa::wire::BundleHeaderLayout::ByteLength, length, p + pcOffset + bpCount * 2, pointsCount)) {
        return Invalid;
    }
    if (programRevision == UINT32_MAX) {
        return Start;
    }
    startRequested = (header.flags & 1) != 0;
    programLength = length;
    breakpointCount = bpCount;
    stepCount = pointsCount;
    // ESP32はlittle endian。new[]先頭+偶数offsetのPC列はuint16_tとして整列する。
    program = std::move(body.data);
    image = program.get() + uroa::wire::BundleHeaderLayout::ByteLength;
    body.length = 0;
    breakpoints = reinterpret_cast<const uint16_t *>(program.get() + pcOffset);
    stepPoints = breakpoints + bpCount;
    ++programRevision;
    return Ok;
}
