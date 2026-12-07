import numpy as np
import tensorflow as tf

# 1. Tạo tập dữ liệu mẫu (Nhiệt độ °C, Độ ẩm không khí %, Độ ẩm đất %)
# Nhãn: 0 = Bình thường, 1 = Cần tưới (đất khô), 2 = Cảnh báo khô nóng
np.random.seed(42)
X, y = [], []

for _ in range(1500):
    t = np.random.uniform(18.0, 42.0)
    h = np.random.uniform(30.0, 95.0)
    s = np.random.uniform(10.0, 90.0)

    if s < 35.0 and t > 33.0:
        label = 2  # Khô nóng nguy hiểm
    elif s < 45.0:
        label = 1  # Đất khô, cần tưới
    else:
        label = 0  # Điều kiện tối ưu

    # Chuẩn hóa đầu vào về khoảng [0, 1]
    X.append([(t - 15.0) / 35.0, h / 100.0, s / 100.0])
    y.append(label)

X = np.array(X, dtype=np.float32)
y = np.array(y, dtype=np.int32)

# 2. Xây dựng mô hình MLP tối ưu cho vi điều khiển
model = tf.keras.Sequential([
    tf.keras.layers.Input(shape=(3,)),
    tf.keras.layers.Dense(12, activation='relu'),
    tf.keras.layers.Dense(8, activation='relu'),
    tf.keras.layers.Dense(3, activation='softmax')
])

model.compile(optimizer='adam', loss='sparse_categorical_crossentropy', metrics=['accuracy'])
model.fit(X, y, epochs=25, batch_size=32, verbose=0)

# 3. Chuyển đổi sang TensorFlow Lite
converter = tf.lite.TFLiteConverter.from_keras_model(model)
converter.optimizations = [tf.lite.Optimize.DEFAULT]
tflite_model = converter.convert()

# 4. Xuất thành mảng byte C++ (model_data.h)
with open("model_data.h", "w") as f:
    f.write("#pragma once\n#include <stdint.h>\n\n")
    f.write(f"const unsigned int g_ai_model_len = {len(tflite_model)};\n")
    f.write("alignas(8) const unsigned char g_ai_model[] = {\n  ")
    hex_bytes = [f"0x{b:02x}" for b in tflite_model]
    for i in range(0, len(hex_bytes), 12):
        f.write(", ".join(hex_bytes[i:i+12]) + ",\n  ")
    f.write("\n};\n")

print(f"Da xuat model_data.h thanh cong ({len(tflite_model)} bytes)!")