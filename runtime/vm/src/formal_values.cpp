/**
 * @file formal_values.cpp
 * @brief 共通VMが所有するFormal値、検査付き演算、コンテナと単一所有部分木の解放。
 */
#include "formal_values.h"
#include "formal_borrows.h"
#include <cmath>
#include <cstring>
#include <limits>
#include <new>

namespace FormalValues {
    /**
     * @brief VMが一意に所有する本体。一覧はstop時の全解放にだけ使い、GC探索は行わない。
     */
    struct Body {
        Type type{}; ///< 不変の型。要素・フィールド型表は呼出し元のプログラムが所有する。
        BytecodeVM *vm = nullptr; ///< 確保を所有するVM。
        Body *next = nullptr; ///< VMの確保一覧。
        Body *previous = nullptr; ///< 一覧から定数時間で除去するための前の本体。
        Body *parent = nullptr; ///< 所有する親。根ではnullptr。借用や弱参照は含めない。
        BytecodeVM::Value *values = nullptr; ///< Object/List/Optionが所有する子スロット。
        uint8_t *data = nullptr; ///< String/BytesのUTF-8/生バイト列。
        size_t length = 0; ///< 初期化済みの子スロット数またはバイト数。
        size_t capacity = 0; ///< 子スロットまたはバイト列の確保長。
        size_t charge = 0; ///< ヘッダーを含む現在の確保量。
        uint32_t height = 1; ///< この本体以下の所有木の高さ。
    };

    namespace {
        using Value = BytecodeVM::Value;
        using Tag = BytecodeVM::Type;
        constexpr uint32_t MaximumDepth = 64; ///< 再帰的なcloneのスタックを制限する絶対上限。

        /**
         * @brief エラーを設定する。
         * @param error 出力。
         * @param reason 理由。
         * @return false。
         */
        bool fail(Error &error, Error reason) {
            error = reason;
            return false;
        }

        /**
         * @brief 空の出力スロットかを調べる。
         * @param value 出力先。
         * @return 未初期化または移動済みならtrue。
         */
        bool empty(const Value &value) {
            return value.type == Tag::Uninitialized || value.type == Tag::Moved;
        }

        /**
         * @brief Formal値の型種別を取得する。通常VMの値を混ぜない。
         * @param value 値。
         * @param result 成功時の型種別。
         * @return Formal値ならtrue。
         */
        bool kind(const Value &value, Kind &result) {
            if (value.type == Tag::FormalScalar) {
                result = static_cast<Kind>(value.classId);
                return true;
            }
            if (value.type == Tag::FormalOwned && value.owned) {
                result = value.owned->type.kind;
                return true;
            }
            return false;
        }

        /**
         * @brief Formalのスカラー値を構築する。
         * @param type 型種別。
         * @return 空のペイロードを持つ値。
         */
        Value scalar(Kind type) {
            Value value{};
            value.type = Tag::FormalScalar;
            value.classId = static_cast<uint16_t>(type);
            value.unsignedInteger = 0;
            return value;
        }

        /**
         * @brief 整数型のビット幅を取得する。
         * @param type 型。
         * @return 整数の幅。その他は0。
         */
        unsigned width(Kind type) {
            switch (type) {
                case Kind::Uint8:
                    return 8;
                case Kind::Int32:
                case Kind::Uint32:
                    return 32;
                case Kind::Int64:
                case Kind::Uint64:
                    return 64;
                default:
                    return 0;
            }
        }

        /**
         * @brief 符号付き整数型か調べる。
         * @param type 型。
         * @return 符号付き整数ならtrue。
         */
        bool signedKind(Kind type) {
            return type == Kind::Int32 || type == Kind::Int64;
        }

        /**
         * @brief 使用するビットだけが立つマスクを作る。
         * @param bits 1〜64。
         * @return マスク。
         */
        uint64_t mask(unsigned bits) {
            return bits == 64 ? UINT64_MAX : (uint64_t(1) << bits) - 1;
        }

        /**
         * @brief 2の補数ビット列を実装依存の符号変換なしにint64へ変換する。
         * @param bits 64bitのビット列。
         * @return 符号付き値。
         */
        int64_t signedBits(uint64_t bits) {
            return bits <= uint64_t(INT64_MAX) ? int64_t(bits) : INT64_MIN + int64_t(bits - (uint64_t(1) << 63));
        }

        /**
         * @brief 型の一致を検査する。クラスのフィールド表の再走査はしない。
         * @param left 左の型。
         * @param right 右の型。
         * @return 同じ型ならtrue。
         */
        bool sameType(const Type &left, const Type &right) {
            if (left.kind != right.kind || (left.kind == Kind::Object && left.classId != right.classId)) {
                return false;
            }
            if (left.kind == Kind::List || left.kind == Kind::Option || left.kind == Kind::WeakRef
                || left.kind == Kind::ObjectID) {
                return left.element && right.element && sameType(*left.element, *right.element);
            }
            return true;
        }

        /**
         * @brief 値が指定の型に一致するか検査する。
         * @param type 対象の型。
         * @param value 値。
         * @return 一致すればtrue。
         */
        bool matches(const Type &type, const Value &value) {
            Kind actual;
            return kind(value, actual) && actual == type.kind
                && (value.type != Tag::FormalOwned || sameType(type, value.owned->type));
        }

        /**
         * @brief Optionを含め、独立にコピーできる型かを調べる。
         * @param type 検証済みの型。
         * @return 所有する可変本体を含まなければtrue。
         */
        bool copyable(const Type &type) {
            if (type.kind == Kind::Option) {
                return type.element && copyable(*type.element);
            }
            return type.kind == Kind::None || type.kind == Kind::Bool || width(type.kind) != 0
                || type.kind == Kind::Float32 || type.kind == Kind::Float64 || type.kind == Kind::WeakRef
                || type.kind == Kind::ObjectID;
        }

        /**
         * @brief 同期呼出しで扱う本体を取得する。
         * @param value 値。
         * @param type 要求する型。
         * @return 一致する本体。その他はnullptr。
         */
        Body *body(const Value &value, Kind type) {
            return value.type == Tag::FormalOwned && value.owned && value.owned->type.kind == type
                ? value.owned : nullptr;
        }

        /**
         * @brief 本体一個の領域を解放し、確保一覧と使用量を更新する。子は呼出し側が先に処理する。
         * @param value 本体。
         * @param head 確保一覧。
         * @param used 確保量。
         */
        void release(Body *value, Body *&head, size_t &used) {
            if (value->previous) {
                value->previous->next = value->next;
            }
            else {
                head = value->next;
            }
            if (value->next) {
                value->next->previous = value->previous;
            }
            used -= value->charge;
            delete[] value->values;
            delete[] value->data;
            delete value;
        }

        /**
         * @brief 親リンクを使い、破棄中に確保も再帰呼出しもせず所有部分木を解放する。
         * @param root 切り離した部分木の根。
         * @param head 確保一覧。
         * @param used 確保量。
         */
        void destroy(Body *root, Body *&head, size_t &used) {
            root->parent = nullptr;
            Body *current = root;
            while (current) {
                if (current->values && current->length != 0) {
                    Value &last = current->values[--current->length];
                    if (last.type == Tag::FormalOwned) {
                        Body *child = last.owned;
                        last = Value{};
                        child->parent = current;
                        current = child;
                    }
                }
                else {
                    Body *parent = current->parent;
                    release(current, head, used);
                    current = parent;
                }
            }
        }

        /**
         * @brief 容量と積を検査して本体を確保する。登録は全ての確保に成功してから行う。
         * @param vm 所有者。
         * @param head 確保一覧。
         * @param used 使用量。
         * @param limits 上限。
         * @param type 型。
         * @param count 子またはバイト数。
         * @param children Value列を確保するか。
         * @param error 失敗理由。
         * @return 本体。失敗時はnullptr。
         */
        Body *allocate(BytecodeVM &vm, Body *&head, size_t &used, const Limits &limits,
            const Type &type, size_t count, bool children, Error &error) {
            const size_t unit = children ? sizeof(Value) : sizeof(uint8_t);
            if (limits.maxOwnedDepth == 0 || limits.maxOwnedDepth > MaximumDepth || count > limits.maxContainerLength
                || used > limits.maxOwnedBytes || limits.maxOwnedBytes - used < sizeof(Body)
                || count > (limits.maxOwnedBytes - used - sizeof(Body)) / unit) {
                fail(error, Error::Capacity);
                return nullptr;
            }
            Body *result = new (std::nothrow) Body{};
            if (!result) {
                fail(error, Error::Memory);
                return nullptr;
            }
            if (count != 0) {
                if (children) {
                    result->values = new (std::nothrow) Value[count]{};
                }
                else {
                    result->data = new (std::nothrow) uint8_t[count]{};
                }
                if (children ? !result->values : !result->data) {
                    delete result;
                    fail(error, Error::Memory);
                    return nullptr;
                }
            }
            result->type = type;
            result->vm = &vm;
            result->capacity = count;
            result->length = count;
            result->charge = sizeof(Body) + count * unit;
            result->next = head;
            if (head) {
                head->previous = result;
            }
            head = result;
            used += result->charge;
            error = Error::None;
            return result;
        }

        /**
         * @brief 本体を所有する根の値を作る。
         * @param value 本体。
         * @return 単一所有値。
         */
        Value owned(Body *value) {
            Value result{};
            result.type = Tag::FormalOwned;
            result.owned = value;
            return result;
        }

        /**
         * @brief 親と子の所有辺を加えてよいか、変更前に検査する。
         * @param parent 新しい親。
         * @param child 移す値。
         * @param maximum 深さの上限。
         * @return 一意な根で、循環・深さ超過がなければtrue。
         */
        bool canAttach(Body *parent, const Value &child, uint32_t maximum) {
            if (child.type != Tag::FormalOwned) {
                return child.type == Tag::FormalScalar;
            }
            Body *value = child.owned;
            if (value->parent || value->vm != parent->vm) {
                return false;
            }
            uint32_t depth = 0;
            for (Body *ancestor = parent; ancestor; ancestor = ancestor->parent) {
                if (ancestor == value) {
                    return false;
                }
                ++depth;
            }
            return depth <= maximum && value->height <= maximum - depth;
        }

        /**
         * @brief 更新した本体から根までの高さを再計算する。
         * @param value 更新した本体。
         */
        void updateHeight(Body *value) {
            for (; value; value = value->parent) {
                uint32_t height = 1;
                for (size_t index = 0; value->values && index < value->length; ++index) {
                    const Value &child = value->values[index];
                    if (child.type == Tag::FormalOwned && height <= child.owned->height) {
                        height = child.owned->height + 1;
                    }
                }
                value->height = height;
            }
        }

        /**
         * @brief UTF-8を検証し、Unicodeスカラー値数を数える。過長・サロゲート・範囲外も拒否する。
         * @param data 入力。
         * @param size バイト数。
         * @param count 成功時の文字数。
         * @return 正しいUTF-8ならtrue。
         */
        bool utf8(const uint8_t *data, size_t size, size_t &count) {
            count = 0;
            for (size_t index = 0; index < size; ++count) {
                const uint8_t first = data[index++];
                if (first < 0x80) {
                    continue;
                }
                unsigned more = first >= 0xC2 && first <= 0xDF ? 1 : first <= 0xEF && first >= 0xE0 ? 2
                    : first >= 0xF0 && first <= 0xF4 ? 3 : 0;
                if (more == 0 || more > size - index) {
                    return false;
                }
                uint32_t code = first & (more == 1 ? 0x1F : more == 2 ? 0x0F : 0x07);
                const unsigned length = more;
                while (more-- != 0) {
                    const uint8_t next = data[index++];
                    if ((next & 0xC0) != 0x80) {
                        return false;
                    }
                    code = (code << 6) | (next & 0x3F);
                }
                if ((length == 1 && code < 0x80) || (length == 2 && code < 0x800)
                    || (length == 3 && code < 0x10000) || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
                    return false;
                }
            }
            return true;
        }

        /**
         * @brief 数値を変換時の比較用のlong doubleへ拡張する。整数同士の演算・比較には使わない。
         * @param value 数値。
         * @param result 成功時の値。
         * @return bool以外の数値ならtrue。
         */
        bool number(const Value &value, long double &result) {
            Kind type;
            if (!kind(value, type) || value.type != Tag::FormalScalar) {
                return false;
            }
            if (signedKind(type)) {
                result = value.signedInteger;
            }
            else if (width(type) != 0) {
                result = value.unsignedInteger;
            }
            else if (type == Kind::Float32 || type == Kind::Float64) {
                result = value.doubleReal;
            }
            else {
                return false;
            }
            return true;
        }

        /**
         * @brief 整数の乗算を符号付きオーバーフローなしに計算する。
         * @param a 左辺。
         * @param b 右辺。
         * @param result 成功時の積。
         * @return int64の範囲内ならtrue。
         */
        bool multiply(int64_t a, int64_t b, int64_t &result) {
            const bool negative = (a < 0) != (b < 0);
            const uint64_t x = a < 0 ? uint64_t(0) - uint64_t(a) : uint64_t(a);
            const uint64_t y = b < 0 ? uint64_t(0) - uint64_t(b) : uint64_t(b);
            const uint64_t limit = negative ? uint64_t(1) << 63 : uint64_t(INT64_MAX);
            if (y != 0 && x > limit / y) {
                return false;
            }
            const uint64_t product = x * y;
            result = negative ? product == (uint64_t(1) << 63) ? INT64_MIN : -int64_t(product) : int64_t(product);
            return true;
        }
    }

    /**
     * @brief VMを借りて操作する。VMはこのオブジェクトより長く生存する。
     * @param vm 所有する本体とValueを管理する共通VM。
     * @param requested ホストが検証した容量・長さ・深さの上限。
     */
    Operations::Operations(BytecodeVM &vm, const Limits &requested) : limits(requested), vm_(vm) {
    }

    /**
     * @brief boolを構築する。
     * @param input 真偽値。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeBool(bool input, Value &result, Error &error) {
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        result = scalar(Kind::Bool);
        result.unsignedInteger = input ? 1 : 0;
        error = Error::None;
        return true;
    }

    /**
     * @brief 符号付き整数を幅と範囲を検査して構築する。Numberを経由しない値を受け取る。
     * @param type 対象の整数型。
     * @param input 構築する整数。
     * @param result 空の出力スロット。
     * @param error 型・範囲等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeSigned(const Type &type, int64_t input, Value &result, Error &error) {
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        const unsigned bits = width(type.kind);
        if (bits == 0) {
            return fail(error, Error::Type);
        }
        if (!signedKind(type.kind)) {
            if (input < 0) {
                return fail(error, Error::Range);
            }
            return makeUnsigned(type, uint64_t(input), result, error);
        }
        if (bits == 32 && (input < INT32_MIN || input > INT32_MAX)) {
            return fail(error, Error::Range);
        }
        result = scalar(type.kind);
        result.signedInteger = input;
        error = Error::None;
        return true;
    }

    /**
     * @brief uint64の上限まで正確に受け取り、幅と符号の範囲を検査する。
     * @param type 対象の整数型。
     * @param input 構築する整数。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeUnsigned(const Type &type, uint64_t input, Value &result, Error &error) {
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        const unsigned bits = width(type.kind);
        if (bits == 0) {
            return fail(error, Error::Type);
        }
        if (signedKind(type.kind)) {
            if (input > uint64_t(INT64_MAX)) {
                return fail(error, Error::Range);
            }
            return makeSigned(type, int64_t(input), result, error);
        }
        if (input > mask(bits)) {
            return fail(error, Error::Range);
        }
        result = scalar(type.kind);
        result.unsignedInteger = input;
        error = Error::None;
        return true;
    }

    /**
     * @brief 指定幅の浮動小数点値を構築し、変換結果のNaN・Infを拒否する。
     * @param type Float32またはFloat64。
     * @param input 入力値。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeFloat(const Type &type, double input, Value &result, Error &error) {
        if (type.kind != Kind::Float32 && type.kind != Kind::Float64) {
            return fail(error, Error::Type);
        }
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        if (!std::isfinite(input)
            || (type.kind == Kind::Float32 && std::fabs(input) > std::numeric_limits<float>::max())) {
            return fail(error, Error::NonFinite);
        }
        const double rounded = type.kind == Kind::Float32 ? double(float(input)) : input;
        if (!std::isfinite(rounded)) {
            return fail(error, Error::NonFinite);
        }
        result = scalar(type.kind);
        result.doubleReal = rounded;
        error = Error::None;
        return true;
    }

    /**
     * @brief 数値の明示変換。幅・符号・有限性を検査し、暗黙の危険な変換に使わない。
     * @param type 変換先の数値型。
     * @param source 元の数値。変更しない。
     * @param result 空の出力スロット。
     * @param error 失敗理由。整数化は小数部を拒否し、float32化は丸めて有限性を検査する。
     * @return 成功ならtrue。
     */
    bool Operations::convert(const Type &type, const Value &source, Value &result, Error &error) {
        Kind from;
        if (!kind(source, from) || source.type != Tag::FormalScalar) {
            return fail(error, Error::Type);
        }
        if (type.kind == Kind::Bool) {
            return from == Kind::Bool ? makeBool(source.unsignedInteger != 0, result, error) : fail(error, Error::Type);
        }
        long double value;
        if (!number(source, value)) {
            return fail(error, Error::Type);
        }
        if (type.kind == Kind::Float32 || type.kind == Kind::Float64) {
            return makeFloat(type, double(value), result, error);
        }
        if (width(type.kind) == 0) {
            return fail(error, Error::Type);
        }
        if (signedKind(from)) {
            return makeSigned(type, source.signedInteger, result, error);
        }
        if (width(from) != 0) {
            return makeUnsigned(type, source.unsignedInteger, result, error);
        }
        // 小数部は切り捨てず拒否する。境界は2^Nの排他的上限で比較し、MSVCのdouble精度でも範囲外キャストを防ぐ。
        const unsigned bits = width(type.kind);
        const long double upper = std::ldexp(static_cast<long double>(1), signedKind(type.kind) ? bits - 1 : bits);
        const long double lower = signedKind(type.kind) ? -upper : 0;
        if (!std::isfinite(value) || std::trunc(value) != value || value < lower || value >= upper) {
            return fail(error, Error::Range);
        }
        return signedKind(type.kind) ? makeSigned(type, int64_t(value), result, error)
            : makeUnsigned(type, uint64_t(value), result, error);
    }

    /**
     * @brief 二項演算を型・範囲・ゼロ除算を検査して行う。文字列の比較も扱う。
     * @param operation 演算の種類。
     * @param left 左の値。
     * @param right 右の値。
     * @param result 空の出力スロット。
     * @param error 失敗理由。負数の床除算・剰余はPythonサブセットの規則に従う。
     * @return 成功ならtrue。
     */
    bool Operations::binary(BinaryOperation operation, const Value &left, const Value &right,
        Value &result, Error &error) {
        Kind type;
        Kind other;
        if (!kind(left, type) || !kind(right, other)) {
            return fail(error, Error::Type);
        }
        if ((type == Kind::Option && other == Kind::None) || (type == Kind::None && other == Kind::Option)) {
            if (operation != BinaryOperation::Equal && operation != BinaryOperation::NotEqual) {
                return fail(error, Error::Type);
            }
            const Body *option = type == Kind::Option ? left.owned : right.owned;
            return makeBool(operation == BinaryOperation::Equal ? option->length == 0 : option->length != 0,
                result, error);
        }
        if (type != other) {
            return fail(error, Error::Type);
        }
        const bool comparison = operation >= BinaryOperation::Equal;
        if (comparison) {
            int order = 0;
            if (type == Kind::String) {
                Body *a = left.owned;
                Body *b = right.owned;
                const size_t count = a->length < b->length ? a->length : b->length;
                order = count == 0 ? 0 : std::memcmp(a->data, b->data, count);
                if (order == 0) {
                    order = a->length < b->length ? -1 : a->length > b->length ? 1 : 0;
                }
            }
            else if (type == Kind::Bool || width(type) != 0) {
                if (signedKind(type)) {
                    order = left.signedInteger < right.signedInteger ? -1
                        : left.signedInteger > right.signedInteger ? 1 : 0;
                }
                else {
                    order = left.unsignedInteger < right.unsignedInteger ? -1
                        : left.unsignedInteger > right.unsignedInteger ? 1 : 0;
                }
            }
            else if (type == Kind::Float32 || type == Kind::Float64) {
                order = left.doubleReal < right.doubleReal ? -1 : left.doubleReal > right.doubleReal ? 1 : 0;
            }
            else if (type != Kind::None
                || (operation != BinaryOperation::Equal && operation != BinaryOperation::NotEqual)) {
                return fail(error, Error::Type);
            }
            const bool value = operation == BinaryOperation::Equal ? order == 0
                : operation == BinaryOperation::NotEqual ? order != 0
                : operation == BinaryOperation::Less ? order < 0 : operation == BinaryOperation::LessEqual ? order <= 0
                : operation == BinaryOperation::Greater ? order > 0 : order >= 0;
            return makeBool(value, result, error);
        }
        if (type == Kind::String && operation == BinaryOperation::Add) {
            return concatText(left, right, result, error);
        }
        long double a;
        long double b;
        if (!number(left, a) || !number(right, b)) {
            return fail(error, Error::Type);
        }
        if (operation == BinaryOperation::Divide || type == Kind::Float32 || type == Kind::Float64) {
            if ((operation == BinaryOperation::Divide || operation == BinaryOperation::FloorDivide
                || operation == BinaryOperation::Remainder) && b == 0) {
                return fail(error, Error::DivisionByZero);
            }
            long double value;
            switch (operation) {
                case BinaryOperation::Add:
                    value = a + b;
                    break;
                case BinaryOperation::Subtract:
                    value = a - b;
                    break;
                case BinaryOperation::Multiply:
                    value = a * b;
                    break;
                case BinaryOperation::Divide:
                    value = a / b;
                    break;
                case BinaryOperation::FloorDivide:
                    value = std::floor(a / b);
                    break;
                case BinaryOperation::Remainder: {
                    value = std::fmod(a, b);
                    if (value != 0 && (value < 0) != (b < 0)) {
                        value += b;
                    }
                    break;
                }
                case BinaryOperation::Power:
                    value = std::pow(a, b);
                    break;
                default:
                    return fail(error, Error::Type);
            }
            return makeFloat(Type{type == Kind::Float64 ? Kind::Float64 : Kind::Float32, nullptr, 0},
                double(value), result, error);
        }
        const unsigned bits = width(type);
        uint64_t raw = 0;
        if (operation == BinaryOperation::ShiftLeft || operation == BinaryOperation::ShiftRight
            || operation == BinaryOperation::BitAnd || operation == BinaryOperation::BitOr
            || operation == BinaryOperation::BitXor) {
            const uint64_t x = signedKind(type) ? uint64_t(left.signedInteger) : left.unsignedInteger;
            const uint64_t y = signedKind(type) ? uint64_t(right.signedInteger) : right.unsignedInteger;
            if ((operation == BinaryOperation::ShiftLeft || operation == BinaryOperation::ShiftRight) && y >= bits) {
                return fail(error, Error::Range);
            }
            if (operation == BinaryOperation::ShiftLeft) {
                if (signedKind(type)) {
                    const int64_t input = left.signedInteger;
                    const uint64_t magnitude = input < 0 ? uint64_t(0) - uint64_t(input) : uint64_t(input);
                    const uint64_t limit = input < 0 ? uint64_t(1) << (bits - 1) : (uint64_t(1) << (bits - 1)) - 1;
                    if (magnitude > (limit >> y)) {
                        return fail(error, Error::Overflow);
                    }
                    raw = x << y;
                }
                else {
                    if (x > (mask(bits) >> y)) {
                        return fail(error, Error::Overflow);
                    }
                    raw = x << y;
                }
            }
            else if (operation == BinaryOperation::ShiftRight) {
                raw = x >> y;
                if (signedKind(type) && left.signedInteger < 0 && y != 0) {
                    raw |= UINT64_MAX << (64 - y);
                }
            }
            else {
                raw = operation == BinaryOperation::BitAnd ? x & y
                    : operation == BinaryOperation::BitOr ? x | y : x ^ y;
            }
            return signedKind(type) ? makeSigned(Type{type, nullptr, 0}, signedBits(raw), result, error)
                : makeUnsigned(Type{type, nullptr, 0}, raw & mask(bits), result, error);
        }
        if (signedKind(type)) {
            const int64_t x = left.signedInteger;
            const int64_t y = right.signedInteger;
            int64_t value = 0;
            switch (operation) {
                case BinaryOperation::Add:
                    if ((y > 0 && x > INT64_MAX - y) || (y < 0 && x < INT64_MIN - y)) {
                        return fail(error, Error::Overflow);
                    }
                    value = x + y;
                    break;
                case BinaryOperation::Subtract:
                    if ((y < 0 && x > INT64_MAX + y) || (y > 0 && x < INT64_MIN + y)) {
                        return fail(error, Error::Overflow);
                    }
                    value = x - y;
                    break;
                case BinaryOperation::Multiply:
                    if (!multiply(x, y, value)) {
                        return fail(error, Error::Overflow);
                    }
                    break;
                case BinaryOperation::FloorDivide:
                case BinaryOperation::Remainder: {
                    if (y == 0) {
                        return fail(error, Error::DivisionByZero);
                    }
                    if (x == INT64_MIN && y == -1) {
                        return operation == BinaryOperation::Remainder
                            ? makeSigned(Type{type, nullptr, 0}, 0, result, error)
                            : fail(error, Error::Overflow);
                    }
                    int64_t quotient = x / y;
                    int64_t remainder = x % y;
                    if (remainder != 0 && (remainder < 0) != (y < 0)) {
                        --quotient;
                        remainder += y;
                    }
                    value = operation == BinaryOperation::FloorDivide ? quotient : remainder;
                    break;
                }
                case BinaryOperation::Power: {
                    if (y < 0) {
                        return fail(error, Error::Range);
                    }
                    int64_t base = x;
                    uint64_t exponent = uint64_t(y);
                    value = 1;
                    while (exponent != 0) {
                        if ((exponent & 1) && !multiply(value, base, value)) {
                            return fail(error, Error::Overflow);
                        }
                        exponent >>= 1;
                        if (exponent != 0 && !multiply(base, base, base)) {
                            return fail(error, Error::Overflow);
                        }
                    }
                    break;
                }
                default:
                    return fail(error, Error::Type);
            }
            return makeSigned(Type{type, nullptr, 0}, value, result, error);
        }
        const uint64_t x = left.unsignedInteger;
        const uint64_t y = right.unsignedInteger;
        uint64_t value = 0;
        switch (operation) {
            case BinaryOperation::Add:
                if (x > UINT64_MAX - y) {
                    return fail(error, Error::Overflow);
                }
                value = x + y;
                break;
            case BinaryOperation::Subtract:
                if (x < y) {
                    return fail(error, Error::Overflow);
                }
                value = x - y;
                break;
            case BinaryOperation::Multiply:
                if (y != 0 && x > UINT64_MAX / y) {
                    return fail(error, Error::Overflow);
                }
                value = x * y;
                break;
            case BinaryOperation::FloorDivide:
            case BinaryOperation::Remainder:
                if (y == 0) {
                    return fail(error, Error::DivisionByZero);
                }
                value = operation == BinaryOperation::FloorDivide ? x / y : x % y;
                break;
            case BinaryOperation::Power: {
                uint64_t base = x;
                uint64_t exponent = y;
                value = 1;
                while (exponent != 0) {
                    if ((exponent & 1) && base != 0 && value > UINT64_MAX / base) {
                        return fail(error, Error::Overflow);
                    }
                    if (exponent & 1) {
                        value *= base;
                    }
                    exponent >>= 1;
                    if (exponent != 0) {
                        if (base != 0 && base > UINT64_MAX / base) {
                            return fail(error, Error::Overflow);
                        }
                        base *= base;
                    }
                }
                break;
            }
            default:
                return fail(error, Error::Type);
        }
        return makeUnsigned(Type{type, nullptr, 0}, value, result, error);
    }

    /**
     * @brief 単項演算を範囲検査付きで行う。
     * @param operation 演算の種類。
     * @param source 入力値。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::unary(UnaryOperation operation, const Value &source, Value &result, Error &error) {
        Kind type;
        if (!kind(source, type)) {
            return fail(error, Error::Type);
        }
        if (operation == UnaryOperation::LogicalNot) {
            return type == Kind::Bool ? makeBool(source.unsignedInteger == 0, result, error) : fail(error, Error::Type);
        }
        if (operation == UnaryOperation::Positive) {
            long double ignored;
            return number(source, ignored) ? copy(source, result, error) : fail(error, Error::Type);
        }
        if (operation == UnaryOperation::Negative) {
            if (signedKind(type)) {
                if (source.signedInteger == INT64_MIN) {
                    return fail(error, Error::Overflow);
                }
                return makeSigned(Type{type, nullptr, 0}, -source.signedInteger, result, error);
            }
            if (type == Kind::Float32 || type == Kind::Float64) {
                return makeFloat(Type{type, nullptr, 0}, -source.doubleReal, result, error);
            }
            return width(type) != 0 && source.unsignedInteger == 0
                ? makeUnsigned(Type{type, nullptr, 0}, 0, result, error)
                : fail(error, Error::Range);
        }
        if (width(type) == 0) {
            return fail(error, Error::Type);
        }
        return signedKind(type)
            ? makeSigned(Type{type, nullptr, 0}, signedBits(~uint64_t(source.signedInteger)), result, error)
            : makeUnsigned(Type{type, nullptr, 0}, ~source.unsignedInteger & mask(width(type)), result, error);
    }

    /**
     * @brief Noneまたは空のOptionを構築する。
     * @param type NoneまたはOption型。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeNone(const Type &type, Value &result, Error &error) {
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        if (type.kind == Kind::None) {
            result = scalar(Kind::None);
            error = Error::None;
            return true;
        }
        if (type.kind != Kind::Option || !type.element) {
            return fail(error, Error::Type);
        }
        Body *value = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits, type, 1, true, error);
        if (!value) {
            return false;
        }
        value->length = 0;
        result = owned(value);
        return true;
    }

    /**
     * @brief 型の一致する所有値をSomeへ移す。失敗時はsourceの所有権を維持する。
     * @param type Option型。
     * @param source 移す値。成功時は使用不可になる。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeSome(const Type &type, Value &source, Value &result, Error &error) {
        if (&source == &result || !empty(result) || type.kind != Kind::Option || !type.element
            || !matches(*type.element, source)) {
            return fail(error, Error::Type);
        }
        Value option{};
        if (!makeNone(type, option, error)) {
            return false;
        }
        Body *value = option.owned;
        if (!canAttach(value, source, limits.maxOwnedDepth)) {
            drop(option);
            return fail(error, Error::Ownership);
        }
        value->values[0] = source;
        if (source.type == Tag::FormalOwned) {
            source.owned->parent = value;
        }
        source = Value{};
        source.type = Tag::Moved;
        value->length = 1;
        updateHeight(value);
        result = option;
        return true;
    }

    /**
     * @brief ゼロ初期化したbytesまたは空のlistを確保する。
     * @param type BytesまたはList型。
     * @param length bytesのバイト数。listの初期長は0だけを許す。
     * @param result 空の出力スロット。
     * @param error 容量・サイズ計算・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeBuffer(const Type &type, size_t length, Value &result, Error &error) {
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        if ((type.kind != Kind::Bytes && type.kind != Kind::List)
            || (type.kind == Kind::List && (length != 0 || !type.element))) {
            return fail(error, Error::Type);
        }
        Body *value = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits, type, length,
            type.kind == Kind::List, error);
        if (!value) {
            return false;
        }
        result = owned(value);
        return true;
    }

    /**
     * @brief 固定フィールドを未初期化として持つ、構築中の所有オブジェクトを確保する。
     * @param type Object型。フィールド配置は検証済みのクラス型表から取得する。
     * @param result 空の出力スロット。成功後は__init__の処理だけへ渡す。
     * @param error 型・容量・深さ・確保等の失敗理由。
     * @return 成功ならtrue。構築途中のselfは外へ公開しない。
     */
    bool Operations::makeObject(const Type &type, Value &result, Error &error) {
        if (!empty(result) || type.kind != Kind::Object || (type.fieldCount != 0 && !type.fields)) {
            return fail(error, Error::Type);
        }
        Body *value = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits, type, type.fieldCount, true, error);
        if (!value) {
            return false;
        }
        result = owned(value);
        return true;
    }

    /**
     * @brief 構築中の空のフィールドを初期化する。既存フィールドの上書きはreplaceElementを使う。
     * @param object 構築中の所有オブジェクト。
     * @param field 初期化する固定フィールド番号。
     * @param value 型の一致する新しい所有値。成功時にフィールドへ移す。
     * @param error 型・深さ等の失敗理由。失敗時は全ての入力を維持する。
     * @return 成功ならtrue。構築失敗時は初期化済みの子だけをdropの対象にする。
     */
    bool Operations::initializeField(Value &object, uint32_t field, Value &value, Error &error) {
        Body *target = body(object, Kind::Object);
        if (!target || field >= target->length || !empty(target->values[field])
            || !matches(target->type.fields[field], value)) {
            return fail(error, Error::Type);
        }
        if (&object == &value || !canAttach(target, value, limits.maxOwnedDepth)) {
            return fail(error, Error::Ownership);
        }
        target->values[field] = value;
        if (value.type == Tag::FormalOwned) {
            value.owned->parent = target;
        }
        value = Value{};
        value.type = Tag::Moved;
        updateHeight(target);
        error = Error::None;
        return true;
    }

    /**
     * @brief UTF-8を検証して所有するstrを構築する。不正な入力を置換して受理しない。
     * @param data 同期呼出し中だけ借りる入力。
     * @param size 入力バイト数。
     * @param result 空の出力スロット。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::makeText(const uint8_t *data, size_t size, Value &result, Error &error) {
        size_t count;
        if ((!data && size != 0) || !utf8(data, size, count)) {
            return fail(error, Error::InvalidUtf8);
        }
        if (!empty(result)) {
            return fail(error, Error::Ownership);
        }
        Body *value = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits,
            Type{Kind::String, nullptr, 0}, size, false, error);
        if (!value) {
            return false;
        }
        if (size != 0) {
            std::memcpy(value->data, data, size);
        }
        result = owned(value);
        return true;
    }

    /**
     * @brief strを連結し、独立した所有バッファを生成する。
     * @param left 左のstr。
     * @param right 右のstr。
     * @param result 空の出力スロット。
     * @param error サイズ計算・容量・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::concatText(const Value &left, const Value &right, Value &result, Error &error) {
        Body *a = body(left, Kind::String);
        Body *b = body(right, Kind::String);
        if (!a || !b) {
            return fail(error, Error::Type);
        }
        if (!empty(result) || a->length > limits.maxContainerLength
            || b->length > limits.maxContainerLength - a->length) {
            return fail(error, Error::Capacity);
        }
        Body *value = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits, a->type,
            a->length + b->length, false, error);
        if (!value) {
            return false;
        }
        if (a->length != 0) {
            std::memcpy(value->data, a->data, a->length);
        }
        if (b->length != 0) {
            std::memcpy(value->data + a->length, b->data, b->length);
        }
        result = owned(value);
        return true;
    }

    /**
     * @brief strとUTF-8のbytesを相互変換する。結果のバッファは独立して所有する。
     * @param source strまたはbytes。
     * @param result 空の出力スロット。strならbytesへ、bytesならstrへ変換する。
     * @param error 型・不正UTF-8・容量・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::convertUtf8(const Value &source, Value &result, Error &error) {
        Body *value = body(source, Kind::Bytes);
        if (value) {
            return makeText(value->data, value->length, result, error);
        }
        value = body(source, Kind::String);
        if (!value) {
            return fail(error, Error::Type);
        }
        Value converted{};
        if (!empty(result) || !makeBuffer(Type{Kind::Bytes, nullptr, 0}, value->length, converted, error)) {
            return empty(result) ? false : fail(error, Error::Ownership);
        }
        if (value->length != 0) {
            std::memcpy(converted.owned->data, value->data, value->length);
        }
        result = converted;
        return true;
    }

    /**
     * @brief lenを求める。strはUnicodeスカラー値数、bytes/listは要素数。
     * @param source 対象値。
     * @param count 成功時の長さ。失敗時は変更しない。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::length(const Value &source, size_t &count, Error &error) {
        Kind type;
        if (!kind(source, type) || (type != Kind::String && type != Kind::Bytes && type != Kind::List)) {
            return fail(error, Error::Type);
        }
        size_t value = source.owned->length;
        if (type == Kind::String && !utf8(source.owned->data, source.owned->length, value)) {
            return fail(error, Error::InvalidUtf8);
        }
        count = value;
        error = Error::None;
        return true;
    }

    /**
     * @brief str/bytesのバイト数を求める。文字数とは区別する。
     * @param source 対象値。
     * @param count 成功時のバイト数。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::byteLength(const Value &source, size_t &count, Error &error) {
        if (!body(source, Kind::String) && !body(source, Kind::Bytes)) {
            return fail(error, Error::Type);
        }
        count = source.owned->length;
        error = Error::None;
        return true;
    }

    /**
     * @brief コピー可能な値だけをコピーする。所有するクラス・バッファを共有しない。
     * @param source 入力値。
     * @param result 空の出力スロット。
     * @param error 所有型等の失敗理由。識別子のコピーは対象の寿命を延長しない。
     * @return 成功ならtrue。
     */
    bool Operations::copy(const Value &source, Value &result, Error &error) {
        if (!empty(result) || &source == &result) {
            return fail(error, Error::Ownership);
        }
        if (source.type == Tag::FormalScalar) {
            result = source;
            error = Error::None;
            return true;
        }
        Body *option = body(source, Kind::Option);
        if (option && copyable(option->type)) {
            return clone(source, result, error);
        }
        return fail(error, Error::Type);
    }

    /**
     * @brief 本体を複製せずに所有スロットを移す。失敗時は両スロットを維持する。
     * @param source 成功時に使用不可にする移動元。
     * @param result 空の移動先。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::move(Value &source, Value &result, Error &error) {
        if (&source == &result || !empty(result)
            || (source.type != Tag::FormalScalar && source.type != Tag::FormalOwned)) {
            return fail(error, Error::Ownership);
        }
        if (source.type == Tag::FormalOwned && (source.owned->parent || source.owned->vm != &vm_)) {
            return fail(error, Error::Ownership);
        }
        result = source;
        source = Value{};
        source.type = Tag::Moved;
        error = Error::None;
        return true;
    }

    /**
     * @brief 所有部分木を独立して複製する。WeakRef/ObjectIDは識別子としてコピーする。
     * @param source 変更しない元の値。弱参照の参照先を複製・自動張り替えしない。
     * @param result 空の出力スロット。失敗時は部分構築した本体も破棄して空のまま。
     * @param error 型・深さ・容量・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::clone(const Value &source, Value &result, Error &error) {
        if (!empty(result) || &source == &result) {
            return fail(error, Error::Ownership);
        }
        if (source.type == Tag::FormalScalar) {
            return copy(source, result, error);
        }
        if (source.type != Tag::FormalOwned || source.owned->vm != &vm_) {
            return fail(error, Error::Type);
        }
        Body *original = source.owned;
        if (original->height > limits.maxOwnedDepth) {
            return fail(error, Error::Capacity);
        }
        Body *duplicate = allocate(vm_, vm_.formalBodies_, vm_.formalBytes_, limits, original->type,
            original->values ? original->capacity : original->length, original->values != nullptr, error);
        if (!duplicate) {
            return false;
        }
        duplicate->length = original->length;
        if (original->data && original->length != 0) {
            std::memcpy(duplicate->data, original->data, original->length);
        }
        for (size_t index = 0; original->values && index < original->length; ++index) {
            const Value &child = original->values[index];
            if (empty(child) || !clone(child, duplicate->values[index], error)) {
                destroy(duplicate, vm_.formalBodies_, vm_.formalBytes_);
                return empty(child) ? fail(error, Error::Uninitialized) : false;
            }
            if (duplicate->values[index].type == Tag::FormalOwned) {
                duplicate->values[index].owned->parent = duplicate;
            }
        }
        duplicate->height = original->height;
        result = owned(duplicate);
        error = Error::None;
        return true;
    }

    /**
     * @brief 所有部分木を解放し、valueを使用不可にする。GCを待って論理的な生存を延長しない。
     * @param value 有効な借用がない所有スロット。未初期化スロットを無条件に渡さない。
     */
    void Operations::drop(Value &value) {
        if (value.type == Tag::FormalOwned) {
            Body *root = value.owned;
            Body *parent = root->parent;
            value = Value{};
            value.type = Tag::Moved;
            destroy(root, vm_.formalBodies_, vm_.formalBytes_);
            if (parent) {
                updateHeight(parent);
            }
        }
        value = Value{};
        value.type = Tag::Moved;
    }

    /**
     * @brief 所有値を置換し、親を未初期化にせず古い値をpreviousへ移す。
     * @param target 置換先。
     * @param replacement 成功時に移す新しい値。
     * @param previous 空のスロット。成功時に古い値を所有する。
     * @param error 型・深さ等の失敗理由。失敗時は三つとも変更しない。
     * @return 成功ならtrue。
     */
    bool Operations::replace(Value &target, Value &replacement, Value &previous, Error &error) {
        if (&target == &replacement || &target == &previous || &replacement == &previous || !empty(previous)
            || (target.type == Tag::FormalOwned && replacement.type == Tag::FormalOwned
                && target.owned == replacement.owned)) {
            return fail(error, Error::Ownership);
        }
        Kind type;
        if (!kind(target, type) || (target.type == Tag::FormalOwned ? !matches(target.owned->type, replacement)
            : replacement.type != Tag::FormalScalar || replacement.classId != target.classId)) {
            return fail(error, Error::Type);
        }
        Body *parent = target.type == Tag::FormalOwned ? target.owned->parent : nullptr;
        if ((parent && !canAttach(parent, replacement, limits.maxOwnedDepth))
            || (!parent && replacement.type == Tag::FormalOwned && replacement.owned->parent)) {
            return fail(error, Error::Ownership);
        }
        previous = target;
        if (previous.type == Tag::FormalOwned) {
            previous.owned->parent = nullptr;
        }
        target = replacement;
        if (target.type == Tag::FormalOwned) {
            target.owned->parent = parent;
        }
        replacement = Value{};
        replacement.type = Tag::Moved;
        if (parent) {
            updateHeight(parent);
        }
        error = Error::None;
        return true;
    }

    /**
     * @brief クラスのフィールドまたはlist/bytesの要素をコピーする。所有型の要素は拒否する。
     * @param source 対象のコンテナ。
     * @param index フィールド番号または要素添字。負の添字の補正はlist/bytesだけ。
     * @param result 空の出力スロット。
     * @param error 型・境界等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::copyElement(const Value &source, int64_t index, Value &result, Error &error) {
        if (source.type != Tag::FormalOwned) {
            return fail(error, Error::Type);
        }
        Body *container = source.owned;
        if (container->type.kind != Kind::List && container->type.kind != Kind::Object
            && container->type.kind != Kind::Bytes && container->type.kind != Kind::Option) {
            return fail(error, Error::Type);
        }
        if (index < 0 && (container->type.kind == Kind::List || container->type.kind == Kind::Bytes)
            && container->length <= size_t(INT64_MAX)) {
            index += int64_t(container->length);
        }
        if (index < 0 || uint64_t(index) >= container->length) {
            return fail(error, Error::Range);
        }
        return container->type.kind == Kind::Bytes
            ? makeUnsigned(Type{Kind::Uint8, nullptr, 0}, container->data[index], result, error)
            : copy(container->values[index], result, error);
    }

    /**
     * @brief フィールドまたは要素の所有値を置換し、古い値を所有して返す。
     * @param target 更新するコンテナ。
     * @param index フィールド番号または要素添字。
     * @param replacement 移す値。失敗時は維持する。
     * @param previous 古い値を受け取る空のスロット。
     * @param error 型・境界・深さ等の失敗理由。失敗時はコンテナも変更しない。
     * @return 成功ならtrue。
     */
    bool Operations::replaceElement(Value &target, int64_t index, Value &replacement, Value &previous, Error &error) {
        if (target.type != Tag::FormalOwned || &target == &replacement || &target == &previous || !empty(previous)) {
            return fail(error, Error::Ownership);
        }
        Body *container = target.owned;
        if (container->type.kind != Kind::List && container->type.kind != Kind::Object
            && container->type.kind != Kind::Bytes && container->type.kind != Kind::Option) {
            return fail(error, Error::Type);
        }
        if (index < 0 && (container->type.kind == Kind::List || container->type.kind == Kind::Bytes)
            && container->length <= size_t(INT64_MAX)) {
            index += int64_t(container->length);
        }
        if (index < 0 || uint64_t(index) >= container->length) {
            return fail(error, Error::Range);
        }
        if (container->type.kind == Kind::Bytes) {
            if (replacement.type != Tag::FormalScalar || replacement.classId != static_cast<uint16_t>(Kind::Uint8)
                || &replacement == &previous) {
                return fail(error, Error::Type);
            }
            Value old = scalar(Kind::Uint8);
            old.unsignedInteger = container->data[index];
            container->data[index] = uint8_t(replacement.unsignedInteger);
            replacement = Value{};
            replacement.type = Tag::Moved;
            previous = old;
            error = Error::None;
            return true;
        }
        // スカラーを含む子スロットでも、親を明示して深さと循環を検査する。
        if (!canAttach(container, replacement, limits.maxOwnedDepth)) {
            return fail(error, Error::Ownership);
        }
        if (!replace(container->values[index], replacement, previous, error)) {
            return false;
        }
        if (container->values[index].type == Tag::FormalOwned) {
            container->values[index].owned->parent = container;
        }
        updateHeight(container);
        return true;
    }

    /**
     * @brief listへ値を所有して追加する。確保失敗時はlistとvalueを維持する。
     * @param list 対象のlist。
     * @param value 移す値。成功時は使用不可。
     * @param error 型・容量・深さ・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::append(Value &list, Value &value, Error &error) {
        Body *container = body(list, Kind::List);
        if (!container || !matches(*container->type.element, value)) {
            return fail(error, Error::Type);
        }
        if (&list == &value || !canAttach(container, value, limits.maxOwnedDepth)) {
            return fail(error, Error::Ownership);
        }
        if (container->length >= limits.maxContainerLength) {
            return fail(error, Error::Capacity);
        }
        if (container->length == container->capacity) {
            const size_t remaining = limits.maxContainerLength - container->capacity;
            const size_t growth = container->capacity == 0 ? 1
                : container->capacity < remaining ? container->capacity : remaining;
            const size_t capacity = container->capacity + growth;
            if (vm_.formalBytes_ > limits.maxOwnedBytes
                || capacity > (limits.maxOwnedBytes - vm_.formalBytes_) / sizeof(Value)) {
                return fail(error, Error::Capacity);
            }
            Value *values = new (std::nothrow) Value[capacity]{};
            if (!values) {
                return fail(error, Error::Memory);
            }
            for (size_t index = 0; index < container->length; ++index) {
                values[index] = container->values[index];
            }
            delete[] container->values;
            const size_t extra = (capacity - container->capacity) * sizeof(Value);
            container->values = values;
            container->capacity = capacity;
            container->charge += extra;
            vm_.formalBytes_ += extra;
        }
        container->values[container->length++] = value;
        if (value.type == Tag::FormalOwned) {
            value.owned->parent = container;
        }
        value = Value{};
        value.type = Tag::Moved;
        updateHeight(container);
        error = Error::None;
        return true;
    }

    /**
     * @brief listの末尾から所有値を取り出す。
     * @param list 対象のlist。
     * @param result 空の出力スロット。
     * @param error 空のlist等の失敗理由。失敗時はlistを維持する。
     * @return 成功ならtrue。
     */
    bool Operations::pop(Value &list, Value &result, Error &error) {
        Body *container = body(list, Kind::List);
        if (!container || !empty(result) || &list == &result) {
            return fail(error, Error::Type);
        }
        if (container->length == 0) {
            return fail(error, Error::EmptyList);
        }
        Value &last = container->values[container->length - 1];
        result = last;
        last = Value{};
        --container->length;
        if (result.type == Tag::FormalOwned) {
            result.owned->parent = nullptr;
        }
        updateHeight(container);
        error = Error::None;
        return true;
    }

    /**
     * @brief Optionの内容の有無を調べる。所有権を移さない。
     * @param option 対象のOption。
     * @param result 成功時の真偽値。
     * @param error 型等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::isSome(const Value &option, bool &result, Error &error) {
        Body *container = body(option, Kind::Option);
        if (!container) {
            return fail(error, Error::Type);
        }
        result = container->length != 0;
        error = Error::None;
        return true;
    }

    /**
     * @brief Option全体を移して返し、元をNoneにする。元がNoneならNoneを返す。
     * @param option 元のOption。
     * @param result 空の出力スロット。元と同じOption型。
     * @param error 失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::takeOption(Value &option, Value &result, Error &error) {
        Body *container = body(option, Kind::Option);
        if (!container || !empty(result) || &option == &result) {
            return fail(error, Error::Type);
        }
        Value previous{};
        if (!makeNone(container->type, previous, error)) {
            return false;
        }
        Body *output = previous.owned;
        output->length = container->length;
        if (container->length != 0) {
            output->values[0] = container->values[0];
            if (output->values[0].type == Tag::FormalOwned) {
                output->values[0].owned->parent = output;
            }
            container->values[0] = Value{};
        }
        container->length = 0;
        updateHeight(container);
        updateHeight(output);
        result = previous;
        return true;
    }

    /**
     * @brief Someの内容Tを移して返し、元をNoneにする。未検査の内容の直接読取りに使わない。
     * @param option Someであることを検査したOption。
     * @param result 空の出力スロット。結果はT。
     * @param error None等の失敗理由。失敗時は元を維持する。
     * @return 成功ならtrue。
     */
    bool Operations::takeSome(Value &option, Value &result, Error &error) {
        Body *container = body(option, Kind::Option);
        if (!container || !empty(result) || &option == &result) {
            return fail(error, Error::Type);
        }
        if (container->length == 0) {
            return fail(error, Error::EmptyOption);
        }
        result = container->values[0];
        container->values[0] = Value{};
        container->length = 0;
        if (result.type == Tag::FormalOwned) {
            result.owned->parent = nullptr;
        }
        updateHeight(container);
        error = Error::None;
        return true;
    }

    /**
     * @brief bytesの長さを変更する。増えた部分はゼロ初期化する。
     * @param bytes 対象のbytes。有効な要素借用がないことを要求する。
     * @param count 新しいバイト数。
     * @param error 失敗理由。失敗時は長さ・内容を維持する。
     * @return 成功ならtrue。
     */
    bool Operations::resizeBytes(Value &bytes, size_t count, Error &error) {
        Body *container = body(bytes, Kind::Bytes);
        if (!container) {
            return fail(error, Error::Type);
        }
        if (count > limits.maxContainerLength) {
            return fail(error, Error::Capacity);
        }
        if (count <= container->capacity) {
            if (count > container->length) {
                std::memset(container->data + container->length, 0, count - container->length);
            }
            container->length = count;
            error = Error::None;
            return true;
        }
        if (vm_.formalBytes_ > limits.maxOwnedBytes || count > limits.maxOwnedBytes - vm_.formalBytes_) {
            return fail(error, Error::Capacity);
        }
        uint8_t *data = new (std::nothrow) uint8_t[count]{};
        if (!data) {
            return fail(error, Error::Memory);
        }
        if (container->length != 0) {
            std::memcpy(data, container->data, container->length);
        }
        delete[] container->data;
        const size_t extra = count - container->capacity;
        vm_.formalBytes_ += extra;
        container->charge += extra;
        container->data = data;
        container->length = count;
        container->capacity = count;
        error = Error::None;
        return true;
    }

    /**
     * @brief bytesの範囲をコピーする。全境界を先に検査し、同一本体の重なりも扱う。
     * @param source コピー元。
     * @param sourceOffset 元のバイト位置。
     * @param target コピー先。
     * @param targetOffset 先のバイト位置。
     * @param count コピーするバイト数。
     * @param error 失敗理由。失敗時は内容を変更しない。
     * @return 成功ならtrue。
     */
    bool Operations::copyBytes(const Value &source, size_t sourceOffset, Value &target,
        size_t targetOffset, size_t count, Error &error) {
        Body *input = body(source, Kind::Bytes);
        Body *output = body(target, Kind::Bytes);
        if (!input || !output) {
            return fail(error, Error::Type);
        }
        if (sourceOffset > input->length || count > input->length - sourceOffset
            || targetOffset > output->length || count > output->length - targetOffset) {
            return fail(error, Error::Range);
        }
        if (count != 0) {
            std::memmove(output->data + targetOffset, input->data + sourceOffset, count);
        }
        error = Error::None;
        return true;
    }

    /**
     * @brief bytesから固定長整数を読む。C++の本体表現を直接復元しない。
     * @param bytes コピー元。
     * @param offset バイト位置。
     * @param type 整数の幅と符号。
     * @param order 明示したバイト順。
     * @param result 空の出力スロット。
     * @param error 型・境界等の失敗理由。
     * @return 成功ならtrue。
     */
    bool Operations::readInteger(const Value &bytes, size_t offset, const Type &type, ByteOrder order,
        Value &result, Error &error) {
        Body *input = body(bytes, Kind::Bytes);
        const unsigned bits = width(type.kind);
        if (!input || bits == 0) {
            return fail(error, Error::Type);
        }
        const size_t count = bits / 8;
        if (offset > input->length || count > input->length - offset) {
            return fail(error, Error::Range);
        }
        uint64_t raw = 0;
        for (size_t index = 0; index < count; ++index) {
            const size_t position = order == ByteOrder::LittleEndian ? index : count - index - 1;
            raw |= uint64_t(input->data[offset + position]) << (index * 8);
        }
        if (signedKind(type.kind)) {
            if (bits < 64 && (raw & (uint64_t(1) << (bits - 1))) != 0) {
                raw |= ~mask(bits);
            }
            return makeSigned(type, signedBits(raw), result, error);
        }
        return makeUnsigned(type, raw, result, error);
    }

    /**
     * @brief 固定長整数をbytesへ書く。全範囲・値域を先に検査する。
     * @param bytes 更新するbytes。
     * @param offset バイト位置。
     * @param type 書き込む幅と符号。
     * @param order 明示したバイト順。
     * @param value 書き込む整数。暗黙の幅の切捨てをしない。
     * @param error 型・値域・境界等の失敗理由。失敗時は内容を変更しない。
     * @return 成功ならtrue。
     */
    bool Operations::writeInteger(Value &bytes, size_t offset, const Type &type, ByteOrder order,
        const Value &value, Error &error) {
        Body *output = body(bytes, Kind::Bytes);
        const unsigned bits = width(type.kind);
        if (!output || bits == 0 || !matches(type, value)) {
            return fail(error, Error::Type);
        }
        const size_t count = bits / 8;
        if (offset > output->length || count > output->length - offset) {
            return fail(error, Error::Range);
        }
        const uint64_t raw = signedKind(type.kind) ? uint64_t(value.signedInteger) : value.unsignedInteger;
        for (size_t index = 0; index < count; ++index) {
            const size_t position = order == ByteOrder::LittleEndian ? index : count - index - 1;
            output->data[offset + position] = uint8_t(raw >> (index * 8));
        }
        error = Error::None;
        return true;
    }

    /**
     * @brief 未開始のビューを作る。所有本体は確保しない。
     */
    BorrowView::BorrowView() : kind_(BorrowKind::Shared), value_(nullptr), byte_(nullptr) {
    }

    /**
     * @brief 同じ共通VMの値操作を借りる。
     * @param values このオブジェクトと全てのビューより長く生存する1-Bの値操作。
     */
    BorrowOperations::BorrowOperations(Operations &values) : values_(values) {
    }

    /**
     * @brief 所有スロットから読取りまたは可変の借用を開始する。
     * @param source 生存・初期化済みのVMスロット。所有権は移さない。
     * @param requested コンパイラーが検査した権限。
     * @param result 未開始のビュー。
     * @param error 型・未初期化・移動済み等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::beginBorrow(Value &source, BorrowKind requested, BorrowView &result, Error &error) {
        if (result.value_ || result.byte_) {
            return fail(error, Error::Ownership);
        }
        if (source.type == Tag::Moved || source.type == Tag::Uninitialized) {
            return fail(error, source.type == Tag::Moved ? Error::Moved : Error::Uninitialized);
        }
        Kind type;
        if (!kind(source, type)) {
            return fail(error, Error::Type);
        }
        if (source.type == Tag::FormalOwned && source.owned->vm != &values_.vm_) {
            return fail(error, Error::Ownership);
        }
        result.value_ = &source;
        result.byte_ = nullptr;
        result.kind_ = requested;
        error = Error::None;
        return true;
    }

    /**
     * @brief 同じ対象へ、親の寿命と権限を越えない短い再借用を作る。
     * @param parent 有効な借用元。
     * @param requested 子の権限。SharedからMutableへの昇格は禁止。
     * @param result 未開始の子ビュー。
     * @param error 権限・未開始等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::reborrow(BorrowView &parent, BorrowKind requested, BorrowView &result, Error &error) {
        if (&parent == &result || result.value_ || result.byte_) {
            return fail(error, Error::Ownership);
        }
        if (!parent.value_ && !parent.byte_) {
            return fail(error, Error::Uninitialized);
        }
        if (requested == BorrowKind::Mutable && parent.kind_ != BorrowKind::Mutable) {
            return fail(error, Error::Ownership);
        }
        result.value_ = parent.value_;
        result.byte_ = parent.byte_;
        result.kind_ = requested;
        error = Error::None;
        return true;
    }

    /**
     * @brief 固定フィールド・list/bytes要素・Someの内容への短い再借用を作る。
     * @param parent 対象コンテナの有効な借用。
     * @param index Objectはフィールド番号、Optionは0、list/bytesは添字。負数補正はlist/bytesだけ。
     * @param requested 親を越えない子の権限。
     * @param result 未開始の子ビュー。
     * @param error 型・境界・None・権限等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::borrowElement(BorrowView &parent, int64_t index, BorrowKind requested,
        BorrowView &result, Error &error) {
        if (&parent == &result || result.value_ || result.byte_) {
            return fail(error, Error::Ownership);
        }
        if (requested == BorrowKind::Mutable && parent.kind_ != BorrowKind::Mutable) {
            return fail(error, Error::Ownership);
        }
        if (!parent.value_ || parent.value_->type != Tag::FormalOwned) {
            return fail(error, Error::Type);
        }
        Body *container = parent.value_->owned;
        const Kind type = container->type.kind;
        if (type != Kind::Object && type != Kind::List && type != Kind::Bytes && type != Kind::Option) {
            return fail(error, Error::Type);
        }
        if (type == Kind::Option && container->length == 0) {
            return fail(error, Error::EmptyOption);
        }
        if (index < 0 && (type == Kind::List || type == Kind::Bytes)
            && container->length <= size_t(INT64_MAX)) {
            index += int64_t(container->length);
        }
        if (index < 0 || uint64_t(index) >= container->length) {
            return fail(error, Error::Range);
        }
        if (type != Kind::Bytes) {
            return beginBorrow(container->values[index], requested, result, error);
        }
        result.value_ = nullptr;
        result.byte_ = &container->data[index];
        result.kind_ = requested;
        error = Error::None;
        return true;
    }

    /**
     * @brief ビューを失効させる。所有者・対象部分木・ガードは解放しない。
     * @param view 有効な借用。終了済みも許し、分岐・失敗時の条件付き終了に使える。
     */
    void BorrowOperations::endBorrow(BorrowView &view) {
        view.value_ = nullptr;
        view.byte_ = nullptr;
        view.kind_ = BorrowKind::Shared;
    }

    /**
     * @brief 借用先のCopyな値を独立した出力へコピーする。
     * @param source 有効で、停止されていない借用。
     * @param result 空の所有スロット。bytesの要素ならuint8を返す。
     * @param error 型・失効・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::copy(const BorrowView &source, Value &result, Error &error) {
        if (source.byte_) {
            return values_.makeUnsigned(Type{Kind::Uint8, nullptr, 0}, *source.byte_, result, error);
        }
        if (!source.value_) {
            return fail(error, Error::Uninitialized);
        }
        return values_.copy(*source.value_, result, error);
    }

    /**
     * @brief 借用先の所有部分木を明示的に複製する。
     * @param source 有効な読取りまたは可変の借用。
     * @param result 空の所有スロット。
     * @param error 型・深さ・容量・確保等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::clone(const BorrowView &source, Value &result, Error &error) {
        if (source.byte_) {
            return values_.makeUnsigned(Type{Kind::Uint8, nullptr, 0}, *source.byte_, result, error);
        }
        if (!source.value_) {
            return fail(error, Error::Uninitialized);
        }
        return values_.clone(*source.value_, result, error);
    }

    /**
     * @brief 可変借用先を置換し、古い値を所有して返す。
     * @param destination 有効な可変借用。子の借用がないことを事前に検査する。
     * @param replacement 型の一致する、新しい所有値またはCopy値。成功時に移す。
     * @param previous 空の所有スロット。成功時に古い値を受け取る。
     * @param error 権限・型・所有権・深さ等の失敗理由。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::replace(BorrowView &destination, Value &replacement, Value &previous, Error &error) {
        if (destination.kind_ != BorrowKind::Mutable) {
            return fail(error, Error::Ownership);
        }
        if (destination.value_) {
            return values_.replace(*destination.value_, replacement, previous, error);
        }
        if (!destination.byte_) {
            return fail(error, Error::Uninitialized);
        }
        if (&replacement == &previous || !empty(previous)) {
            return fail(error, Error::Ownership);
        }
        if (replacement.type != Tag::FormalScalar || replacement.classId != static_cast<uint16_t>(Kind::Uint8)) {
            return fail(error, Error::Type);
        }
        Value old = scalar(Kind::Uint8);
        old.unsignedInteger = *destination.byte_;
        *destination.byte_ = uint8_t(replacement.unsignedInteger);
        replacement = Value{};
        replacement.type = Tag::Moved;
        previous = old;
        error = Error::None;
        return true;
    }

    /**
     * @brief 既存のOperationsへ渡す読取り参照を同期処理中だけ取得する。
     * @param source 有効で、停止されていない値スロットのビュー。
     * @param result 成功時のC++内部参照。Pythonへ返さず、同期操作を越えて保持しない。
     * @param error 失効等の失敗理由。bytes要素は値スロットを持たないためType。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::readValue(const BorrowView &source, const Value *&result, Error &error) {
        if (!source.value_) {
            return fail(error, source.byte_ ? Error::Type : Error::Uninitialized);
        }
        result = source.value_;
        error = Error::None;
        return true;
    }

    /**
     * @brief 既存のコンテナ操作へ渡す可変参照を同期処理中だけ取得する。
     * @param destination 有効で、停止されていない可変の値スロットのビュー。
     * @param result 成功時のC++内部参照。Pythonへ公開せず、同期操作を越えて保持しない。
     * @param error 権限・失効等の失敗理由。bytes要素はType。
     * @return 成功ならtrue。
     */
    bool BorrowOperations::writeValue(BorrowView &destination, Value *&result, Error &error) {
        if (destination.kind_ != BorrowKind::Mutable) {
            return fail(error, Error::Ownership);
        }
        if (!destination.value_) {
            return fail(error, destination.byte_ ? Error::Type : Error::Uninitialized);
        }
        result = destination.value_;
        error = Error::None;
        return true;
    }
}

/**
 * @brief 外部の型表を読まず、Formal本体を全て解放する。親子は一覧に一回ずつ存在する。
 */
void BytecodeVM::clearFormalValues() {
    while (formalBodies_) {
        FormalValues::Body *value = formalBodies_;
        formalBodies_ = value->next;
        delete[] value->values;
        delete[] value->data;
        delete value;
    }
    formalBytes_ = 0;
}

/**
 * @brief Formal用の残った所有本体も解放する。既存native APIのresetはstopの契約に従う。
 */
BytecodeVM::~BytecodeVM() {
    clearFormalValues();
}
