/**
 * @file control_context.h
 * @brief 生成した指令配送へ渡す制御ループの状態。
 */
#pragma once
#include <transport_types.h>

/**
 * @brief 同じ周回で停止後の開始を防ぐ機能コンテキスト。
 */
struct ControlRpcContext {
    const ControlSession &session; ///< 呼出し中だけ借用する接続。
    bool allowVmStart; ///< この周回で停止を扱っていなければtrue。
};
