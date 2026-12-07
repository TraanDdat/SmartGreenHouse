#pragma once
#include <Arduino.h>
#include <Chirale_TensorFlowLite.h>
#include "tensorflow/lite/micro/all_ops_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "../../communication/model_data.h"

struct AiInferenceResult {
    int stateCode;         // 0: Normal, 1: Need_Water, 2: Heat_Stress
    const char* stateText; // Nhãn văn bản
    float confidence;      // Độ tin cậy (%)
};

class TinyMlEngine {
private:
    const tflite::Model* model = nullptr;
    tflite::MicroInterpreter* interpreter = nullptr;
    TfLiteTensor* input = nullptr;
    TfLiteTensor* output = nullptr;

    static constexpr int kTensorArenaSize = 8 * 1024;
    alignas(16) uint8_t tensor_arena[kTensorArenaSize];

public:
    bool begin() {
        model = tflite::GetModel(g_ai_model);
        if (model->version() != TFLITE_SCHEMA_VERSION) {
            Serial.println("[TinyML] Sai phien ban TFLite Schema!");
            return false;
        }

        static tflite::AllOpsResolver resolver;
        static tflite::MicroInterpreter static_interpreter(
            model, resolver, tensor_arena, kTensorArenaSize);
        interpreter = &static_interpreter;

        if (interpreter->AllocateTensors() != kTfLiteOk) {
            Serial.println("[TinyML] Loi cap phat Tensor Arena!");
            return false;
        }

        input = interpreter->input(0);
        output = interpreter->output(0);
        Serial.println("[TinyML] Khoi tao mo hinh AI thanh cong!");
        return true;
    }

    AiInferenceResult predict(float temp, float hum, float soil) {
        AiInferenceResult res = {0, "NORMAL", 0.0f};
        if (!interpreter) return res;

        // Chuẩn hóa giống hệt lúc huấn luyện
        input->data.f[0] = constrain((temp - 15.0f) / 35.0f, 0.0f, 1.0f);
        input->data.f[1] = constrain(hum / 100.0f, 0.0f, 1.0f);
        input->data.f[2] = constrain(soil / 100.0f, 0.0f, 1.0f);

        if (interpreter->Invoke() != kTfLiteOk) {
            Serial.println("[TinyML] Loi thuc thi suy luan!");
            return res;
        }

        // Tìm lớp có xác suất cao nhất (Argmax)
        int bestIdx = 0;
        float maxProb = output->data.f[0];
        for (int i = 1; i < 3; i++) {
            if (output->data.f[i] > maxProb) {
                maxProb = output->data.f[i];
                bestIdx = i;
            }
        }

        const char* labels[] = {"NORMAL", "NEED_WATER", "HEAT_STRESS"};
        res.stateCode  = bestIdx;
        res.stateText  = labels[bestIdx];
        res.confidence = round(maxProb * 1000.0f) / 10.0f;
        return res;
    }
};