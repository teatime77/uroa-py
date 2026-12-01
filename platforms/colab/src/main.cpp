/**
 * @file main.cpp
 * @brief Colabの子プロセスで共有C++ VMを実行し、標準出力と終了時の値を返す。
 */
#include "bytecode_vm.h"
#include "bytecode_format.h"
#include "bytecode_validation.h"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {
    constexpr uint32_t TickBudget = 128; ///< 1回のtickへ割り当てる命令数。実時間の上限はrunner.pyが所有する。
    constexpr uint32_t DisplayElements = 200; ///< 終了結果へコピーする数値配列の最大要素数。

    /**
     * @brief UTF-8を保持し、JSONの引用符・制御文字だけをエスケープする。
     * @param output 結果ファイル。
     * @param text 長さ付き文字列。
     * @param length バイト数。
     */
    void writeString(std::ostream &output, const char *text, size_t length) {
        output << '"';
        for (size_t index = 0; index < length; ++index) {
            const auto value = static_cast<unsigned char>(text[index]);
            if (value == '"' || value == '\\') {
                output << '\\' << char(value);
            }
            else if (value < 0x20) {
                output << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << unsigned(value) << std::dec;
            }
            else {
                output << char(value);
            }
        }
        output << '"';
    }

    /**
     * @brief VMの借用文字列を同期的に出力し、Noneを返す。
     * @param call 解析済みAPIのprint引数と結果領域。ポインターは呼出し中だけ借用する。
     * @return 引数・文字列の検査結果と出力の成否。
     */
    BytecodeVM::Error print(BytecodeVM::NativeCall &call) {
        if (call.argumentSlots != 1 || call.resultSlots != 1) {
            return BytecodeVM::Error::Operand;
        }
        const char *text = nullptr;
        size_t length = 0;
        if (!call.vm.stringBytes(call.arguments[0], text, length)) {
            return BytecodeVM::Error::Type;
        }
        std::cout.write(text, std::streamsize(length));
        std::cout << '\n' << std::flush;
        call.results[0].type = BytecodeVM::Type::None;
        return std::cout ? BytecodeVM::Error::None : BytecodeVM::Error::NativeFailure;
    }

    /**
     * @brief ABI指紋の16進数1文字を復号する。
     * @param value 小文字の16進文字。
     * @return 0〜15。不正文字は-1。
     */
    int hexDigit(char value) {
        if (value >= '0' && value <= '9') {
            return value - '0';
        }
        if (value >= 'a' && value <= 'f') {
            return value - 'a' + 10;
        }
        return -1;
    }

    /**
     * @brief stop前の大域値をJSONへコピーする。オブジェクト参照は外部へ渡さない。
     * @param output 結果ファイル。
     * @param vm 実行を終え、まだstopしていないVM。
     * @param value 表示する値。
     */
    void writeValue(std::ostream &output, const BytecodeVM &vm, const BytecodeVM::Value &value) {
        using Type = BytecodeVM::Type;
        if (value.type == Type::Integer) {
            output << value.integer;
        }
        else if (value.type == Type::Float && std::isfinite(value.real)) {
            output << std::setprecision(9) << value.real;
        }
        else if (value.type == Type::String) {
            const char *text = nullptr;
            size_t length = 0;
            if (vm.stringBytes(value, text, length)) {
                writeString(output, text, length);
            }
            else {
                output << "null";
            }
        }
        else if (value.type == Type::HeapReference) {
            const BytecodeVM::Array *array = nullptr;
            if (!vm.arrayData(value, array) || array->dtype == BytecodeVM::Array::Object) {
                output << "\"<object>\"";
                return;
            }
            output << '[';
            const auto *bytes = reinterpret_cast<const uint8_t *>(array + 1);
            const auto *floats = reinterpret_cast<const float *>(array + 1);
            for (uint32_t index = 0; index < array->elements && index < DisplayElements; ++index) {
                if (index != 0) {
                    output << ',';
                }
                if (array->dtype == BytecodeVM::Array::UInt8) {
                    output << unsigned(bytes[index]);
                }
                else if (std::isfinite(floats[index])) {
                    output << std::setprecision(9) << floats[index];
                }
                else {
                    output << "null";
                }
            }
            output << ']';
        }
        else {
            output << "null";
        }
    }

    /**
     * @brief 終了状態と大域値をファイルへ保存する。標準出力は教材のprint専用にする。
     * @param vm 終了したVM。数値・文字列・配列のコピーが終わるまでstopしない。
     * @param path runner.pyがこの実行専用に作った結果ファイルのパス。
     * @param reason ホストの失敗理由。空ならVMの状態を使う。
     * @return 保存できればtrue。
     */
    bool writeResult(const BytecodeVM &vm, const char *path, const std::string &reason) {
        std::ofstream output(path, std::ios::binary);
        const bool halted = vm.state == BytecodeVM::State::Halted && reason.empty();
        const auto error =
            !reason.empty() && vm.error == BytecodeVM::Error::None ? BytecodeVM::Error::Format : vm.error;
        output << "{\"state\":\"" << (halted ? "Halted" : "Error") << "\",\"error\":" << unsigned(error)
               << ",\"pc\":" << vm.errorPc << ",\"instructions\":" << vm.instructions << ",\"reason\":";
        writeString(output, reason.data(), reason.size());
        output << ",\"globals\":[";
        if (halted) {
            for (uint32_t index = 0; index < vm.globalCount; ++index) {
                if (index != 0) {
                    output << ',';
                }
                writeValue(output, vm, vm.globals[index]);
            }
        }
        output << "]}";
        output.close();
        return bool(output);
    }
}

/**
 * @brief 生のversion 7を検証・実行する。VM・API表・イメージは同じプロセスが単独で所有する。
 * @param argc 5を要求する。
 * @param argv image.bin、result.json、printのnative ID、ABI指紋の順。runner.py以外からも呼べる。
 * @return 正常終了は0、入力・VMエラーは1、使用方法・保存失敗は2。
 * @details 開始ごとに新しいプロセスを作り、終了後の数値配列は先頭200要素だけ表示する。
 * 非対応native APIはVMのNativeUnavailableで失敗する。時刻・機器・Remote・カーネルは提供しない。
 * 実時間・出力量・取消はrunner.pyがプロセス全体へ適用する。無限ループでPythonコールバックを占有しない。
 */
int main(int argc, char **argv) {
    if (argc != 5) {
        std::cerr << "Usage: uroa-vm image.bin result.json print-id abi-hash\n";
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary | std::ios::ate);
    const auto length = input.tellg();
    if (!input || length < 0 || length > std::streamoff(BytecodeFormat::MaxLength)) {
        std::cerr << "Invalid bytecode file length\n";
        return 1;
    }
    std::vector<uint8_t> image(static_cast<size_t>(length));
    input.seekg(0);
    input.read(reinterpret_cast<char *>(image.data()), std::streamsize(image.size()));
    uint8_t hash[32]{};
    const std::string encodedHash(argv[4]);
    if (!input || encodedHash.size() != sizeof(hash) * 2) {
        return 1;
    }
    for (size_t index = 0; index < sizeof(hash); ++index) {
        const int high = hexDigit(encodedHash[index * 2]);
        const int low = hexDigit(encodedHash[index * 2 + 1]);
        if (high < 0 || low < 0) {
            return 1;
        }
        hash[index] = uint8_t(high * 16 + low);
    }
    char *end = nullptr;
    const auto id = std::strtoul(argv[3], &end, 10);
    if (*argv[3] == '\0' || *end != '\0' || id == 0 || id > UINT16_MAX) {
        return 1;
    }
    const BytecodeVM::NativeEntry entry{uint16_t(id), 1, 1, print};
    const BytecodeVM::NativeApi api{hash, &entry, 1, nullptr, nullptr};
    BytecodeVM vm;
    std::string reason;
    if (BytecodeFormat::validateImage(image.data(), image.size()) != BytecodeFormat::Validation::Ok) {
        reason = "Invalid version 7 bytecode image";
    }
    else if (!vm.bindNativeApi(&api) || !vm.start(image.data(), image.size())) {
        reason = "VM start failed";
    }
    else {
        while (vm.state == BytecodeVM::State::Running) {
            vm.tick(TickBudget);
        }
    }
    const bool success = vm.state == BytecodeVM::State::Halted && reason.empty();
    const bool saved = writeResult(vm, argv[2], reason);
    vm.stop();
    return !saved ? 2 : success ? 0 : 1;
}
