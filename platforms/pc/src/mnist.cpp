/**
 * @file mnist.cpp
 * @brief MNISTのデータ転送・SGD・評価を、VM所有の配列と自動生成カーネルへ接続する。
 */
#include "mnist.h"
#include "mnist_compute.h"
#include "bytecode_format.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>

namespace uroa::pc {
    namespace {
        constexpr uint32_t ImageMagic = 2051; ///< uint8の3次元IDX画像。
        constexpr uint32_t LabelMagic = 2049; ///< uint8の1次元IDXラベル。
        constexpr uint32_t ImagePixels = 28 * 28; ///< 1画像の画素数。
        constexpr uint32_t Classes = 10; ///< 数字0～9の分類数。
        constexpr uint32_t TickBudget = 128; ///< 初期化用VMの1回の命令割当量。

        /**
         * @brief IDX全体をuint8のまま保持する。先頭のヘッダーはデータ転送時に読み飛ばす。
         */
        struct MnistData {
            std::vector<uint8_t> images; ///< 16バイトのヘッダーと画素列。
            std::vector<uint8_t> labels; ///< 8バイトのヘッダーと正解ラベル。
            uint32_t count; ///< 同じ件数の画像とラベル。
        };

        /**
         * @brief VMが停止・GCされるまで借用する、固定長のfloat32配列。
         */
        struct FloatArray {
            float *values; ///< VMが所有する読書き可能な要素列。
            uint32_t elements; ///< 平坦化した要素数。
        };

        /**
         * @brief 実ファイルの長さを制限してから内容を読み込む。
         * @param path 読み込むファイル。
         * @param maximumLength 許す最大バイト数。
         * @return ファイル全体。長さ不正・読込み失敗は例外。
         */
        std::vector<uint8_t> readBytes(const std::filesystem::path &path, size_t maximumLength) {
            std::ifstream input(path, std::ios::binary | std::ios::ate);
            const auto length = input.tellg();
            if (!input || length < 0 || length > std::streamoff(maximumLength)) {
                throw std::runtime_error("Invalid file length: " + path.u8string());
            }
            std::vector<uint8_t> result(static_cast<size_t>(length));
            input.seekg(0);
            input.read(reinterpret_cast<char *>(result.data()), std::streamsize(result.size()));
            if (!input) {
                throw std::runtime_error("Cannot read file: " + path.u8string());
            }
            return result;
        }

        /**
         * @brief ヘッダー長を確認済みのIDXからbig endianのuint32を読む。
         * @param bytes IDX全体。
         * @param offset ヘッダー内の4バイトの先頭。
         * @return 復号した値。
         */
        uint32_t readBigEndian(const std::vector<uint8_t> &bytes, size_t offset) {
            return uint32_t(bytes[offset]) << 24 | uint32_t(bytes[offset + 1]) << 16 |
                uint32_t(bytes[offset + 2]) << 8 | uint32_t(bytes[offset + 3]);
        }

        /**
         * @brief 学習用またはテスト用の画像とラベルを読み、外部ファイルの形式を検査する。
         * @param directory 展開済みIDXの保存先。
         * @param prefix 学習用はtrain、テスト用はt10k。
         * @param maximumCount 許す最大件数。
         * @return ヘッダー・形状・件数・ラベルを検査したデータ。
         */
        MnistData readData(const std::string &directory, const std::string &prefix, uint32_t maximumCount) {
            const auto path = std::filesystem::u8path(directory);
            MnistData result;
            result.images = readBytes(path / (prefix + "-images-idx3-ubyte"), 16 + size_t(maximumCount) * ImagePixels);
            result.labels = readBytes(path / (prefix + "-labels-idx1-ubyte"), 8 + maximumCount);
            if (result.images.size() < 16 || result.labels.size() < 8 ||
                readBigEndian(result.images, 0) != ImageMagic || readBigEndian(result.labels, 0) != LabelMagic) {
                throw std::runtime_error("Invalid MNIST IDX header");
            }
            result.count = readBigEndian(result.images, 4);
            if (result.count == 0 || result.count > maximumCount || readBigEndian(result.labels, 4) != result.count ||
                readBigEndian(result.images, 8) != 28 || readBigEndian(result.images, 12) != 28 ||
                result.images.size() != 16 + size_t(result.count) * ImagePixels ||
                result.labels.size() != 8 + result.count) {
                throw std::runtime_error("MNIST image/label shape or length mismatch");
            }
            for (size_t index = 8; index < result.labels.size(); ++index) {
                if (result.labels[index] >= Classes) {
                    throw std::runtime_error("MNIST label is outside 0..9");
                }
            }
            return result;
        }

        /**
         * @brief 初期化済みVMを保持し、GCを伴わないCPUカーネル呼出しだけを繰り返す。
         * @details モデルは大域値に根を持つ。Halted後にVM命令やGCを実行しないため、
         * 借用したフィールド・数値領域はセッション終了まで有効。破棄前に停止・登録解除する。
         */
        class MnistSession {
            public:
            BytecodeVM vm; ///< モデル配列とその大域の根を所有する。
            tensor::VmTensorRuntime runtime; ///< vmへの借用接続。先に登録解除してから破棄する。
            const BytecodeVM::Value *fields = nullptr; ///< モデル本体の借用列。
            uint32_t fieldCount = 0; ///< fieldsの検査済み要素数。

            /**
             * @brief 生成集合を借用してCPU呼出し用の領域を確保する。
             * @param kernels セッションより長く生存する生成集合。
             */
            explicit MnistSession(const tensor::VmTensorKernelSet &kernels) : runtime(vm, kernels) {
            }

            /**
             * @brief 正常終了・例外の両方でVMを停止し、CPU接続を解除する。
             */
            ~MnistSession() {
                vm.stop();
                vm.bindTensorRuntime(nullptr);
            }

            /**
             * @brief VMでモデルだけを確保し、終了後のモデル本体を借用する。
             * @param image セッション終了まで不変のversion 8の初期化コード。
             * @param api 同じ解析のAPI登録表。
             * @param layout 同じ解析で解決したモデルの位置。
             */
            void start(const std::vector<uint8_t> &image, const BytecodeVM::NativeApi &api,
                const MnistModelLayout &layout) {
                if (!vm.bindNativeApi(&api) || !vm.bindTensorRuntime(&runtime) ||
                    !vm.startTensor(image.data(), image.size())) {
                    throw std::runtime_error("MNIST VM start failed: " + std::to_string(unsigned(vm.error)));
                }
                while (vm.state == BytecodeVM::State::Running) {
                    vm.tick(TickBudget);
                }
                if (vm.state != BytecodeVM::State::Halted) {
                    throw std::runtime_error("MNIST VM initialization failed: " + std::to_string(unsigned(vm.error)) +
                        " at " + std::to_string(vm.errorPc));
                }
                if (layout.modelGlobalSlot >= vm.globalCount || !vm.heapFields(vm.globals[layout.modelGlobalSlot],
                    layout.modelClassId, layout.modelFieldCount, fields)) {
                    throw std::runtime_error("MNIST model layout mismatch");
                }
                fieldCount = layout.modelFieldCount;
            }

            /**
             * @brief モデル内のfloat32配列を論理形状と照合して借用する。
             * @param binding 生成元が指定するフィールド位置と論理形状。
             * @return 次のVM停止まで有効な要素列。
             */
            FloatArray array(const TensorResultField &binding) const {
                uint64_t elements = 1;
                for (const uint32_t extent : binding.shape) {
                    if (extent == 0 || elements > uint64_t(INT32_MAX) / extent) {
                        throw std::runtime_error("Invalid MNIST tensor shape");
                    }
                    elements *= extent;
                }
                const BytecodeVM::Array *array = nullptr;
                if (binding.fieldIndex >= fieldCount || !vm.arrayData(fields[binding.fieldIndex], array) ||
                    array->dtype != BytecodeVM::Array::Float32 || array->rank != 1 || array->elements != elements) {
                    throw std::runtime_error("MNIST tensor field mismatch: " + binding.name);
                }
                return {const_cast<float *>(reinterpret_cast<const float *>(array + 1)), array->elements};
            }

            /**
             * @brief 生成時の配列引数順から、既存runtimeへ渡すValue列を1回だけ作る。
             * @param call カーネルIDとフィールド番号の順序。
             * @return 先頭のn=1と、モデルに根を持つ配列参照。
             */
            std::vector<BytecodeVM::Value> arguments(const MnistKernelCall &call) const {
                std::vector<BytecodeVM::Value> values(call.fields.size() + 1);
                values[0].type = BytecodeVM::Type::Integer;
                values[0].integer = 1;
                for (size_t index = 0; index < call.fields.size(); ++index) {
                    if (call.fields[index] >= fieldCount) {
                        throw std::runtime_error("Invalid MNIST kernel field");
                    }
                    values[index + 1] = fields[call.fields[index]];
                }
                return values;
            }

            /**
             * @brief 生成済みの式を、VM所有の配列に対して同期実行する。
             * @param call 同じ集合のカーネルID。
             * @param values argumentsで準備した配列参照。
             */
            void invoke(const MnistKernelCall &call, const std::vector<BytecodeVM::Value> &values) {
                const auto error = runtime.invoke(call.id, values.data(), uint16_t(values.size()));
                if (error != BytecodeVM::Error::None) {
                    throw std::runtime_error("MNIST kernel failed: " + std::to_string(unsigned(error)));
                }
            }
        };

        /**
         * @brief 画像を0～1へ正規化し、one-hot教師値と末尾バッチの損失係数を設定する。
         * @param data 同じ分割の画像とラベル。
         * @param order この分割内だけの画像番号。
         * @param begin バッチ先頭の順序番号。
         * @param batchSize 生成時の固定件数。
         * @param input VMの入力配列。
         * @param target VMの教師値配列。
         * @param weights VMのサンプル別損失係数。
         * @return 実際に詰めた画像数。空き行の係数は0、有効行はB/N。
         */
        uint32_t setBatch(const MnistData &data, const std::vector<uint32_t> &order, size_t begin,
            uint32_t batchSize, const FloatArray &input, const FloatArray &target, const FloatArray &weights) {
            const auto count = uint32_t(std::min(size_t(batchSize), order.size() - begin));
            std::fill(input.values, input.values + input.elements, 0.0f);
            std::fill(target.values, target.values + target.elements, 0.0f);
            std::fill(weights.values, weights.values + weights.elements, 0.0f);
            for (uint32_t row = 0; row < count; ++row) {
                const uint32_t index = order[begin + row];
                const uint8_t *pixels = data.images.data() + 16 + size_t(index) * ImagePixels;
                for (uint32_t pixel = 0; pixel < ImagePixels; ++pixel) {
                    input.values[row * ImagePixels + pixel] = float(pixels[pixel]) / 255.0f;
                }
                target.values[row * Classes + data.labels[8 + index]] = 1.0f;
                weights.values[row] = float(batchSize) / float(count);
            }
            return count;
        }

        /**
         * @brief 有限な予測値10個の中から最大値の数字を選ぶ。
         * @param output バッチの予測値。
         * @param row バッチ内の画像番号。
         * @return 最大値の数字。同値なら小さい数字。
         */
        uint8_t prediction(const FloatArray &output, uint32_t row) {
            uint8_t best = 0;
            const float *values = output.values + row * Classes;
            for (uint8_t digit = 0; digit < Classes; ++digit) {
                if (!std::isfinite(values[digit])) {
                    throw std::runtime_error("Non-finite MNIST prediction");
                }
                if (values[digit] > values[best]) {
                    best = digit;
                }
            }
            return best;
        }
    }

    /**
     * @brief 学習専用データで重みを更新し、独立したテストデータで予測を作る。
     * @param api 解析に一致するABI指紋。
     * @param kernels 数式から自動生成したCPUカーネル集合。
     * @param layout 同じ解析から得たモデルの配置。
     * @param options IDX保存先、学習率、epoch、乱数種、使用件数。
     * @param createCompute 初期化したVMへ接続する計算処理。空なら既存CPU経路。
     * @return 結果保存まで成功すれば0、失敗は診断を表示して1。
     */
    int runMnistTraining(const BytecodeVM::NativeApi &api, const tensor::VmTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options, const MnistComputeFactory &createCompute) {
        try {
            std::filesystem::remove("result.json");
            if (options.epochs == 0 || layout.batchSize == 0 || !std::isfinite(options.learningRate) ||
                options.learningRate <= 0.0f) {
                throw std::runtime_error("Invalid MNIST training options");
            }
            const auto training = readData(options.dataDirectory, "train", 60000);
            const auto test = readData(options.dataDirectory, "t10k", 10000);
            const uint32_t trainingCount = options.trainingLimit ? options.trainingLimit : training.count;
            const uint32_t testCount = options.testLimit ? options.testLimit : test.count;
            if (trainingCount > training.count || testCount > test.count) {
                throw std::runtime_error("MNIST limit exceeds the dataset size");
            }
            const auto image = readBytes("program.bin", BytecodeFormat::MaxLength);
            MnistSession session(kernels);
            session.start(image, api, layout);
            const auto input = session.array(layout.input);
            const auto output = session.array(layout.output);
            const auto target = session.array(layout.target);
            const auto weights = session.array(layout.sampleWeights);
            const auto loss = session.array(layout.loss);
            if (input.elements != uint64_t(layout.batchSize) * ImagePixels ||
                output.elements != uint64_t(layout.batchSize) * Classes || target.elements != output.elements ||
                weights.elements != layout.batchSize || loss.elements != 1) {
                throw std::runtime_error("MNIST requires input [B,784], output [B,10], weights [B], scalar loss");
            }
            const auto forwardArgs = session.arguments(layout.forward);
            const auto lossArgs = session.arguments(layout.lossCall);
            const auto backwardArgs = session.arguments(layout.backward);
            std::mt19937 random(options.seed);
            std::vector<FloatArray> parameters;
            std::vector<FloatArray> gradients;
            for (const auto &binding : layout.parameters) {
                const auto value = session.array(binding.value);
                const auto gradient = session.array(binding.gradient);
                if (value.elements != gradient.elements) {
                    throw std::runtime_error("MNIST parameter/gradient shape mismatch");
                }
                if (binding.value.shape.size() == 2) {
                    const float limit = std::sqrt(6.0f / float(binding.value.shape[0] + binding.value.shape[1]));
                    std::uniform_real_distribution<float> distribution(-limit, limit);
                    for (uint32_t index = 0; index < value.elements; ++index) {
                        value.values[index] = distribution(random);
                    }
                }
                else {
                    std::fill(value.values, value.values + value.elements, 0.0f);
                }
                parameters.push_back(value);
                gradients.push_back(gradient);
            }
            // 先に初期化したVMの重みを計算側へ渡し、VMの停止前に計算側を破棄する。
            auto compute = createCompute ? createCompute(session.vm, layout) : nullptr;
            std::vector<uint32_t> order(trainingCount);
            std::iota(order.begin(), order.end(), 0);
            std::vector<double> epochLosses;
            for (uint32_t epoch = 0; epoch < options.epochs; ++epoch) {
                std::shuffle(order.begin(), order.end(), random);
                double totalLoss = 0.0;
                for (size_t begin = 0; begin < order.size(); begin += layout.batchSize) {
                    const uint32_t count = setBatch(training, order, begin, layout.batchSize, input, target, weights);
                    if (compute) {
                        const float batchLoss = compute->trainBatch(options.learningRate);
                        if (!std::isfinite(batchLoss)) {
                            throw std::runtime_error("Non-finite MNIST training loss");
                        }
                        totalLoss += double(batchLoss) * count;
                        continue;
                    }
                    session.invoke(layout.forward, forwardArgs);
                    session.invoke(layout.lossCall, lossArgs);
                    session.invoke(layout.backward, backwardArgs);
                    if (!std::isfinite(loss.values[0])) {
                        throw std::runtime_error("Non-finite MNIST training loss");
                    }
                    totalLoss += double(loss.values[0]) * count;
                    for (size_t parameter = 0; parameter < parameters.size(); ++parameter) {
                        for (uint32_t index = 0; index < parameters[parameter].elements; ++index) {
                            const float gradient = gradients[parameter].values[index];
                            const float value = parameters[parameter].values[index] - options.learningRate * gradient;
                            if (!std::isfinite(gradient) || !std::isfinite(value)) {
                                throw std::runtime_error("Non-finite MNIST SGD update");
                            }
                            parameters[parameter].values[index] = value;
                        }
                    }
                }
                epochLosses.push_back(totalLoss / trainingCount);
                std::cerr << "epoch " << epoch + 1 << "/" << options.epochs << " loss=" << epochLosses.back() << '\n';
            }
            std::vector<uint32_t> testOrder(testCount);
            std::iota(testOrder.begin(), testOrder.end(), 0);
            std::vector<uint8_t> predictions(testCount);
            uint32_t correct = 0;
            for (size_t begin = 0; begin < testOrder.size(); begin += layout.batchSize) {
                const uint32_t count = setBatch(test, testOrder, begin, layout.batchSize, input, target, weights);
                // 推論では逆伝播・損失計算・SGDを呼ばない。学習済みの重みをそのまま使う。
                if (compute) {
                    compute->predictBatch();
                }
                else {
                    session.invoke(layout.forward, forwardArgs);
                }
                for (uint32_t row = 0; row < count; ++row) {
                    const uint8_t digit = prediction(output, row);
                    predictions[begin + row] = digit;
                    if (digit == test.labels[8 + begin + row]) {
                        ++correct;
                    }
                }
            }
            const double accuracy = double(correct) / testCount;
            std::ofstream result("result.json", std::ios::binary);
            result << std::setprecision(std::numeric_limits<double>::max_digits10);
            result << "{\"trainingCount\":" << trainingCount << ",\"testCount\":" << testCount;
            result << ",\"epochs\":" << options.epochs << ",\"batchSize\":" << layout.batchSize;
            result << ",\"learningRate\":" << options.learningRate << ",\"seed\":" << options.seed;
            result << ",\"epochLosses\":[";
            for (size_t index = 0; index < epochLosses.size(); ++index) {
                if (index != 0) {
                    result << ',';
                }
                result << epochLosses[index];
            }
            result << "],\"correct\":" << correct << ",\"accuracy\":" << accuracy << ",\"predictions\":[";
            for (uint32_t index = 0; index < testCount; ++index) {
                if (index != 0) {
                    result << ',';
                }
                result << "{\"index\":" << index << ",\"label\":" << unsigned(test.labels[8 + index]);
                result << ",\"prediction\":" << unsigned(predictions[index]) << '}';
            }
            result << "]}\n";
            result.close();
            if (!result) {
                throw std::runtime_error("Cannot write MNIST result.json");
            }
            std::cerr << "test accuracy=" << accuracy << " (" << correct << "/" << testCount << ")\n";
            return 0;
        }
        catch (const std::exception &error) {
            std::cerr << "MNIST error: " << error.what() << '\n';
            return 1;
        }
    }

    /**
     * @brief 計算オブジェクトの仮想デストラクター。
     */
    MnistBatchCompute::~MnistBatchCompute() = default;

    /**
     * @brief 既存のCPUカーネルで共通の学習・評価ループを実行する。
     * @param api 初期化コードに一致するAPI。
     * @param kernels CPU生成集合。
     * @param layout モデル配置。
     * @param options データと学習条件。
     * @return 正常終了は0、失敗は1。
     */
    int runMnistProgram(const BytecodeVM::NativeApi &api, const tensor::VmTensorKernelSet &kernels,
        const MnistModelLayout &layout, const MnistTrainingOptions &options) {
        return runMnistTraining(api, kernels, layout, options, {});
    }
}
