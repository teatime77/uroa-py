/**
 * @file program_service.cpp
 * @brief 完成したバンドルの意味検証と所有権の受け取り。
 */
#include "program_service.h"
#include <cstring>
#include <new>
using BytecodeFormat::Opcode;

namespace {
    using namespace uroa::wire::TransferCode;
    using namespace uroa::wire::TransferOperation;
    using namespace uroa::wire::TransferState;

    /**
     * @brief 長さ付きバイト列がUnicodeスカラー値のUTF-8表現か検証する。
     * @param data 文字列の先頭。NUL終端は要求しない。
     * @param length バイト長。0も許可する。
     * @return 過長表現・不正継続・サロゲート・範囲外がなければtrue。
     */
    bool validUtf8(const uint8_t *data, size_t length) {
        size_t position = 0;
        while (position < length) {
            const uint8_t first = data[position++];
            if (first <= 0x7F) {
                continue;
            }
            size_t continuation = 0;
            uint32_t codePoint = 0;
            uint32_t minimum = 0;
            if (first >= 0xC2 && first <= 0xDF) {
                continuation = 1;
                codePoint = first & 0x1F;
                minimum = 0x80;
            }
            else if (first >= 0xE0 && first <= 0xEF) {
                continuation = 2;
                codePoint = first & 0x0F;
                minimum = 0x800;
            }
            else if (first >= 0xF0 && first <= 0xF4) {
                continuation = 3;
                codePoint = first & 0x07;
                minimum = 0x10000;
            }
            else {
                return false;
            }
            if (continuation > length - position) {
                return false;
            }
            for (size_t index = 0; index < continuation; ++index) {
                const uint8_t next = data[position++];
                if ((next & 0xC0) != 0x80) {
                    return false;
                }
                codePoint = (codePoint << 6) | (next & 0x3F);
            }
            if (codePoint < minimum || codePoint > 0x10FFFF || (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
                return false;
            }
        }
        return true;
    }

    /**
     * @brief 非整列のlittle endian値を読む。
     * @param p 2バイトの先頭。
     * @return uint16値。
     */
    uint16_t read16(const uint8_t *p) {
        return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
    }

    /**
     * @brief 非整列のlittle endian値を読む。
     * @param p 4バイトの先頭。
     * @return uint32値。
     */
    uint32_t read32(const uint8_t *p) {
        return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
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
ProgramService::Code ProgramService::adopt(uroa::RpcOwnedBytes &&body) {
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
    const Code valid = validate(p + uroa::wire::BundleHeaderLayout::ByteLength, length);
    if (valid != Ok || !validatePcs(p + uroa::wire::BundleHeaderLayout::ByteLength, length, p + pcOffset, bpCount) ||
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

/**
 * @copydoc ProgramService::validate
 */
ProgramService::Code ProgramService::validate(const uint8_t *data, size_t length) {
    BytecodeFormat::Image view;
    if (!BytecodeFormat::parseImage(data, length, view)) {
        return Invalid;
    }
    const uint16_t globals = view.globalCount;
    const uint16_t functions = view.functionCount;
    const uint32_t codeLength = view.codeLength;
    const uint16_t strings = view.stringCount;
    const uint32_t dataLength = view.stringDataLength;
    uint32_t expectedOffset = 0;
    for (size_t index = 0; index < strings; ++index) {
        const uint8_t *record = view.strings + index * BytecodeFormat::StringRecordLength;
        const uint32_t offset = read32(record);
        const uint32_t size = read32(record + 4);
        if (offset != expectedOffset || offset > dataLength || size > dataLength - offset ||
            !validUtf8(view.stringData + offset, size)) {
            return Invalid;
        }
        expectedOffset += size;
    }
    if (expectedOffset != dataLength) {
        return Invalid;
    }
    auto function = [&](size_t index) {
        return view.functions + index * BytecodeFormat::FunctionRecordLength;
    };
    uint32_t previousEnd = 0;
    for (size_t index = 0; index < functions; ++index) {
        const uint8_t *record = function(index);
        const uint32_t start = read16(record);
        const uint32_t end = start + read16(record + 2);
        if (start == 0 || end <= start || end > codeLength || (index > 0 && start != previousEnd) ||
            uint32_t(read16(record + 4)) + read16(record + 6) + 2 > 65536 ||
            (read16(record + 8) == 0 || read16(record + 10) < read16(record + 4) ||
                read16(record + 10) > uint32_t(read16(record + 4)) + read16(record + 6))) {
            return Invalid;
        }
        previousEnd = end;
    }
    if (functions > 0 && previousEnd != codeLength) {
        return Invalid;
    }
    std::unique_ptr<uint8_t[]> boundaries(new (std::nothrow) uint8_t[(codeLength + 7) / 8]());
    if (!boundaries) {
        return Memory;
    }
    const uint8_t *code = view.code;
    // 1周目で命令先頭を記録し、2周目で前方への分岐も命令先頭か調べる。
    for (int pass = 0; pass < 2; ++pass) {
        int owner = -1;
        uint32_t pc = 0;
        while (pc < codeLength) {
            if (owner + 1 < functions && pc == read16(function(owner + 1))) {
                ++owner;
            }
            const uint32_t base = owner < 0 ? 0 : read16(function(owner));
            const uint32_t end =
                owner < 0 ? (functions > 0 ? read16(function(0)) : codeLength) : base + read16(function(owner) + 2);
            const uint8_t opcode = code[pc];
            const uint32_t size = BytecodeFormat::instructionLength(opcode);
            if (size == 0 || pc >= end || size > end - pc ||
                (pc + size == end && opcode != (owner < 0 ? Opcode::HALT : Opcode::RET))) {
                return Invalid;
            }
            boundaries[pc / 8] |= uint8_t(1U << (pc % 8));
            const uint16_t value = size == 3 ? read16(code + pc + 1) : 0;
            if (opcode == Opcode::GC_LOOP && value != base) {
                return Invalid;
            }
            if ((opcode == Opcode::PUSH_STRING || opcode == Opcode::FORMAT_VALUE) && value >= strings) {
                return Invalid;
            }
            if (opcode == Opcode::CALL_NATIVE && value == 0) {
                return Invalid;
            }
            if (opcode == Opcode::NEW_OBJECT || opcode == Opcode::CALL_NUMPY) {
                const uint8_t *type = BytecodeFormat::findType(view.types, view.typeCount, value);
                if (!type || (opcode == Opcode::NEW_OBJECT ? type[8] != 0 : type[8] == 0)) {
                    return Invalid;
                }
            }
            if (((opcode == Opcode::GET_ITEM || opcode == Opcode::SET_ITEM) && (value < 1 || value > 4)) ||
                (opcode == Opcode::ARRAY_ATTR && value > 4)) {
                return Invalid;
            }
            if (opcode == Opcode::CHECK_REF && value == 0) {
                return Invalid;
            }
            if ((opcode == Opcode::LOAD_G || opcode == Opcode::STORE_G) && value >= globals) {
                return Invalid;
            }
            if (opcode == Opcode::LOAD_L || opcode == Opcode::STORE_L) {
                if (owner < 0 || value < 2 ||
                    value >= uint32_t(read16(function(owner) + 4)) + read16(function(owner) + 6) + 2) {
                    return Invalid;
                }
            }
            if (opcode >= Opcode::JUMP && opcode <= Opcode::JUMP_IF_TRUE) {
                const uint32_t target = base + value;
                if (target >= end || (pass == 1 && (boundaries[target / 8] & (1U << (target % 8))) == 0)) {
                    return Invalid;
                }
            }
            if (opcode == Opcode::CALL) {
                size_t low = 0;
                size_t high = functions;
                while (low < high) {
                    const size_t middle = (low + high) / 2;
                    if (read16(function(middle)) < value) {
                        low = middle + 1;
                    }
                    else {
                        high = middle;
                    }
                }
                if (low == functions || read16(function(low)) != value) {
                    return Invalid;
                }
            }
            if ((opcode == Opcode::RET && owner < 0) || (opcode == Opcode::HALT && owner >= 0) ||
                (opcode == Opcode::PUSH_FLOAT && (read32(code + pc + 1) & 0x7F800000) == 0x7F800000)) {
                return Invalid;
            }
            pc += size;
        }
    }
    return Ok;
}
