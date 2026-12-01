/**
 * @file program_service.h
 * @brief 完成したPythonバンドルを検証してVMへ貸す。
 * @details 分割受信・期限・応答の照合はRpcが担当する。このクラスは命令とPCの意味だけを検証する。
 * 全体の所有領域を移し、imageはバンドル内を指す。コード全体の移動コピーを行わない。
 * 呼出元はadopt前にVMを停止する。失敗時は以前のコードを保持する。
 */
#pragma once
#include <uroa_wire.generated.h>
#include <protocol_types.h>
#include <bytecode_format.h>

/**
 * @brief 制御ループだけが更新する確定プログラム。
 */
class ProgramService {
    public:
    static constexpr size_t MaxLength = BytecodeFormat::MaxLength; ///< バイトコード上限。
    std::unique_ptr<uint8_t[]> program; ///< バンドル全体の所有領域。
    uint8_t *image = nullptr; ///< VMへ貸すバンドル内のコード先頭。
    size_t programLength = 0; ///< コードの長さ。
    uint32_t programRevision = 0; ///< 採用に成功するごとに更新する世代。
    bool startRequested = false; ///< バンドルの開始指定。
    uint32_t breakpointCount = 0; ///< 行PC数。
    uint32_t stepCount = 0; ///< ステップPC数。
    const uint16_t *breakpoints = nullptr; ///< 所有領域内の行PC。
    const uint16_t *stepPoints = nullptr; ///< 所有領域内のステップPC。
    /**
     * @brief 全件検証に成功した場合だけ所有を受け取る。
     * @param body Rpcが完成させたバンドル。
     * @return バンドル・命令の検証結果。
     */
    uroa::wire::TransferCode::Value adopt(uroa::RpcOwnedBytes &&body);

    private:
    using Code = uroa::wire::TransferCode::Value; ///< 命令検証の詳細結果。
    /**
     * @brief コードの形式・命令・参照先を検証する。
     * @param data コード。
     * @param length 長さ。
     * @return 検証結果。
     */
    Code validate(const uint8_t *data, size_t length);
    /**
     * @brief PC列の昇順と命令境界を検証する。
     * @param image コード。
     * @param imageLength 長さ。
     * @param pcs PC列。
     * @param count 個数。
     * @return 全件が有効ならtrue。
     */
    bool validatePcs(const uint8_t *image, size_t imageLength, const uint8_t *pcs, uint32_t count);
};
