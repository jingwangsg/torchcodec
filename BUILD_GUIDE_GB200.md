# TorchCodec GB200 编译指南

> 在 NVIDIA GB200 (ARM64) 上编译 TorchCodec 0.7.0 完整教程

## 📋 目录

- [概述](#概述)
- [环境要求](#环境要求)
- [问题诊断](#问题诊断)
- [解决方案](#解决方案)
- [编译流程](#编译流程)
- [验证测试](#验证测试)
- [性能测试](#性能测试)
- [常见问题](#常见问题)
- [参考资料](#参考资料)

---

## 概述

### 背景

在 NVIDIA GB200 GPU（ARM64 架构）上编译 TorchCodec 时，会遇到两个主要问题：

1. **FFmpeg 版本兼容性问题**：系统安装的 FFmpeg 7.1（libavcodec 62）不被 TorchCodec 的 CMakeLists.txt 支持
2. **API 废弃警告**：FFmpeg 7.1 中某些 API 被标记为废弃，而编译器默认将警告视为错误

### 目标

本指南将帮助你：
- ✅ 修改 CMakeLists.txt 支持 FFmpeg 7.1+
- ✅ 禁用废弃 API 警告即错误
- ✅ 成功编译出支持 GB200（sm_100）的 wheel
- ✅ 验证 CPU 和 CUDA 解码功能
- ✅ 测试性能并确认 GPU 加速效果

### 适用场景

- 硬件：NVIDIA GB200 GPU
- 架构：ARM64 (aarch64)
- 系统：Ubuntu/Linux
- FFmpeg：7.x (libavcodec >= 61)

---

## 环境要求

### 硬件要求

- **GPU**: NVIDIA GB200（支持 sm_100 架构）
- **CPU**: ARM64 架构
- **内存**: 建议 32GB+

### 软件依赖

检查你的环境是否满足以下要求：

```bash
# 1. Python 版本
python --version
# 需要: Python 3.8+（推荐 3.12）

# 2. PyTorch 版本和 CUDA 支持
python -c "import torch; print(f'PyTorch: {torch.__version__}'); print(f'CUDA: {torch.cuda.is_available()}')"
# 需要: PyTorch 2.8.0+cu129 或兼容版本

# 3. CUDA 版本
nvcc --version
# 需要: CUDA 12.9 或兼容版本

# 4. FFmpeg 版本
pkg-config --modversion libavcodec libavformat libavutil
# 我的环境: 62.13.101, 62.4.101, 60.10.100 (FFmpeg 7.1)

# 5. 检查 GPU
nvidia-smi
# 应该能看到 NVIDIA GB200

# 6. 确认 PyTorch 支持的 CUDA 架构
python -c "import torch; print(torch.cuda.get_arch_list())"
# 应该包含: 'sm_100' (GB200 架构)
```

### 环境变量示例

```bash
# 确认当前环境
echo "Python: $(python --version)"
echo "Architecture: $(uname -m)"
echo "CUDA Path: $(which nvcc)"
echo "PKG_CONFIG_PATH: $PKG_CONFIG_PATH"
```

**我的测试环境：**
```
Python: 3.12.3
PyTorch: 2.8.0+cu129
CUDA: 12.9
Architecture: aarch64
GPU: NVIDIA GB200
FFmpeg: libavcodec 62.13.101 (FFmpeg 7.1)
```

---

## 问题诊断

### 问题 1: FFmpeg 版本不支持

**错误信息：**
```
CMake Error at src/torchcodec/_core/CMakeLists.txt:278 (message):
  Unsupported libavcodec version: 62
```

**原因分析：**

查看 `src/torchcodec/_core/CMakeLists.txt` 第 269-282 行的原始代码：

```cmake
if (${libavcodec_major_version} STREQUAL "58")
    set(ffmpeg_major_version "4")
elseif (${libavcodec_major_version} STREQUAL "59")
    set(ffmpeg_major_version "5")
elseif (${libavcodec_major_version} STREQUAL "60")
    set(ffmpeg_major_version "6")
elseif (${libavcodec_major_version} STREQUAL "61")
    set(ffmpeg_major_version "7")
else()
    message(
        FATAL_ERROR
        "Unsupported libavcodec version: ${libavcodec_major_version}"
    )
endif()
```

**问题根源：**
- TorchCodec 只硬编码支持 libavcodec 版本 58-61
- FFmpeg 7.1 使用 libavcodec 62，不在支持列表中
- CMake 配置阶段直接报错退出

### 问题 2: 废弃 API 警告

**错误信息：**
```
error: 'AVCodec::ch_layouts' is deprecated [-Werror=deprecated-declarations]
cc1plus: all warnings being treated as errors
```

**原因分析：**
- FFmpeg 7.1 将 `AVCodec::ch_layouts` 标记为废弃
- TorchCodec 的 `src/torchcodec/_core/FFMPEGCommon.cpp` 仍在使用这个 API
- CMakeLists.txt 默认设置 `-Werror`，将所有警告视为错误

---

## 解决方案

### 方案 1: 修改 CMakeLists.txt 支持新版 FFmpeg

我们需要修改 `src/torchcodec/_core/CMakeLists.txt`，让它支持 libavcodec >= 61 的所有版本。

**修改位置：** `src/torchcodec/_core/CMakeLists.txt` 第 269-282 行

**原始代码：**
```cmake
if (${libavcodec_major_version} STREQUAL "58")
    set(ffmpeg_major_version "4")
elseif (${libavcodec_major_version} STREQUAL "59")
    set(ffmpeg_major_version "5")
elseif (${libavcodec_major_version} STREQUAL "60")
    set(ffmpeg_major_version "6")
elseif (${libavcodec_major_version} STREQUAL "61")
    set(ffmpeg_major_version "7")
else()
    message(
        FATAL_ERROR
        "Unsupported libavcodec version: ${libavcodec_major_version}"
    )
endif()
```

**修改后代码：**
```cmake
if (${libavcodec_major_version} LESS 58)
    message(
        FATAL_ERROR
        "Unsupported libavcodec version: ${libavcodec_major_version}. Minimum required version is 58 (FFmpeg 4)."
    )
elseif (${libavcodec_major_version} STREQUAL "58")
    set(ffmpeg_major_version "4")
elseif (${libavcodec_major_version} STREQUAL "59")
    set(ffmpeg_major_version "5")
elseif (${libavcodec_major_version} STREQUAL "60")
    set(ffmpeg_major_version "6")
else()
    # For libavcodec >= 61 (FFmpeg 7+), use FFmpeg 7 libraries
    set(ffmpeg_major_version "7")
    message(STATUS "Using FFmpeg 7 libraries for libavcodec version ${libavcodec_major_version}")
endif()
```

**改动说明：**

1. **添加最小版本检查**：`if (${libavcodec_major_version} LESS 58)` 确保不支持太旧的版本
2. **改为范围匹配**：将最后的 `else()` 改为接受所有 >= 61 的版本
3. **使用 FFmpeg 7 库**：对于 libavcodec 61, 62, 63... 都使用 FFmpeg 7 的库文件
4. **添加提示信息**：输出当前使用的 FFmpeg 版本

**为什么这样修改安全？**
- FFmpeg 7.x 系列的 API 基本保持向后兼容
- libavcodec 61, 62 等属于同一个大版本（FFmpeg 7）
- TorchCodec 链接的是 FFmpeg 7 的库，可以支持这些小版本

### 方案 2: 禁用编译警告即错误

通过环境变量禁用 `-Werror` 标志，允许废弃 API 警告但不中断编译。

**设置方法：**
```bash
export TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1
```

**原理：**

查看 `src/torchcodec/_core/CMakeLists.txt` 第 11-20 行：

```cmake
if(DEFINED TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR AND TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR)
    set(TORCHCODEC_WERROR_OPTION "")
else()
    if (WIN32)
        # TODO set warnings as errors on Windows as well.
        # set(TORCHCODEC_WERROR_OPTION "/WX")
    else()
        set(TORCHCODEC_WERROR_OPTION "-Werror")
    endif()
endif()
```

当设置 `TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1` 时：
- `TORCHCODEC_WERROR_OPTION` 为空字符串
- 不会添加 `-Werror` 到编译选项
- 废弃 API 警告不会导致编译失败

---

## 编译流程

### 步骤 1: 克隆仓库（如果还没有）

```bash
git clone https://github.com/pytorch/torchcodec.git
cd torchcodec
git checkout v0.7.0  # 或你需要的版本
```

### 步骤 2: 修改 CMakeLists.txt

使用文本编辑器修改 `src/torchcodec/_core/CMakeLists.txt`：

```bash
# 方法1: 使用 vim/nano 等编辑器手动修改
vim src/torchcodec/_core/CMakeLists.txt

# 定位到第 269 行附近，应用上述代码改动
```

或者使用 sed 自动修改：

```bash
# 备份原文件
cp src/torchcodec/_core/CMakeLists.txt src/torchcodec/_core/CMakeLists.txt.backup

# 自动修改（需要仔细检查是否正确）
# 由于改动较复杂，建议手动编辑
```

### 步骤 3: 清理旧的构建产物

```bash
# 删除所有构建相关目录
rm -rf build/
rm -rf dist/
rm -rf src/torchcodec.egg-info/
rm -rf build_temp/

# 确认清理完成
ls -la | grep -E "build|dist|egg-info"
# 应该没有输出
```

### 步骤 4: 编译 Wheel

使用以下完整命令编译：

```bash
MAX_JOBS=64 \
ENABLE_CUDA=1 \
BUILD_VERSION=0.7.0 \
CMAKE_BUILD_TYPE=Release \
TORCH_CUDA_ARCH_LIST="8.0 8.6 9.0 10.0 12.0+PTX" \
TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1 \
I_CONFIRM_THIS_IS_NOT_A_LICENSE_VIOLATION=1 \
python -m pip wheel . --no-build-isolation --no-deps -w dist/
```

**参数说明：**

| 参数 | 说明 |
|------|------|
| `MAX_JOBS=64` | 并行编译任务数，根据 CPU 核心数调整 |
| `ENABLE_CUDA=1` | 启用 CUDA 支持 |
| `BUILD_VERSION=0.7.0` | 指定版本号（不含 git hash） |
| `CMAKE_BUILD_TYPE=Release` | 使用 Release 优化级别 |
| `TORCH_CUDA_ARCH_LIST` | 支持的 CUDA 架构列表 |
| `TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1` | 禁用 -Werror（关键！） |
| `I_CONFIRM_THIS_IS_NOT_A_LICENSE_VIOLATION=1` | 确认构建 wheel 的许可 |
| `--no-build-isolation` | 使用当前环境而非隔离环境 |
| `--no-deps` | 不安装依赖（假设已安装 PyTorch） |
| `-w dist/` | 输出目录 |

**CUDA 架构说明：**
- `8.0`: A100
- `8.6`: RTX 30xx 系列
- `9.0`: H100
- `10.0`: **GB200**（重要！）
- `12.0`: Blackwell 架构
- `+PTX`: 包含 PTX 代码以支持未来架构

### 步骤 5: 等待编译完成

编译过程大约需要 1-3 分钟（取决于 CPU 性能）。你会看到类似输出：

```
Processing /path/to/torchcodec
  Preparing metadata (pyproject.toml): started
  Preparing metadata (pyproject.toml): finished with status 'done'
Building wheels for collected packages: torchcodec
  Building wheel for torchcodec (pyproject.toml): started
  Building wheel for torchcodec (pyproject.toml): still running...
  Building wheel for torchcodec (pyproject.toml): finished with status 'done'
  Created wheel for torchcodec: filename=torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl
Successfully built torchcodec
```

### 步骤 6: 验证生成的 Wheel

```bash
# 检查 wheel 文件
ls -lh dist/
# 应该看到: torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl

# 检查 wheel 内容
unzip -l dist/torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl | grep -E "\.so|version"

# 应该看到三个 .so 文件：
# libtorchcodec_core7.so
# libtorchcodec_custom_ops7.so
# libtorchcodec_pybind_ops7.so
```

### 步骤 7: 检查 SHA256

```bash
sha256sum dist/torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl
```

---

## 验证测试

### 安装编译的 Wheel

```bash
# 使用 python -m pip 安装（不要直接用 pip）
python -m pip install dist/torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl --force-reinstall --no-deps
```

### 基础功能测试

创建测试脚本 `test_basic.py`：

```python
import torch
import torchcodec
from torchcodec.decoders import VideoDecoder

print(f"TorchCodec version: {torchcodec.__version__}")
print(f"PyTorch version: {torch.__version__}")
print(f"CUDA available: {torch.cuda.is_available()}")
if torch.cuda.is_available():
    print(f"CUDA device: {torch.cuda.get_device_name(0)}")

# 替换为你的视频文件路径
video_path = "/path/to/your/video.mp4"

# Test with CPU
print("\n=== Testing with CPU ===")
try:
    decoder_cpu = VideoDecoder(video_path, device="cpu")
    frames_cpu = decoder_cpu.get_frames_at(indices=[0, 10, 20])
    print(f"✓ CPU decoding successful!")
    print(f"  Frame shape: {frames_cpu.data.shape}")
    print(f"  Frame dtype: {frames_cpu.data.dtype}")
    print(f"  Frame device: {frames_cpu.data.device}")
    print(f"  Total frames in video: {len(decoder_cpu)}")
except Exception as e:
    print(f"✗ CPU decoding failed: {e}")

# Test with CUDA
print("\n=== Testing with CUDA ===")
try:
    decoder_cuda = VideoDecoder(video_path, device="cuda:0")
    frames_cuda = decoder_cuda.get_frames_at(indices=[0, 10, 20])
    print(f"✓ CUDA decoding successful!")
    print(f"  Frame shape: {frames_cuda.data.shape}")
    print(f"  Frame dtype: {frames_cuda.data.dtype}")
    print(f"  Frame device: {frames_cuda.data.device}")
    print(f"  Total frames in video: {len(decoder_cuda)}")
except Exception as e:
    print(f"✗ CUDA decoding failed: {e}")

print("\n=== Test Complete ===")
```

运行测试：

```bash
python test_basic.py
```

**预期输出：**
```
TorchCodec version: 0.7.0
PyTorch version: 2.8.0+cu129
CUDA available: True
CUDA device: NVIDIA GB200

=== Testing with CPU ===
✓ CPU decoding successful!
  Frame shape: torch.Size([3, 3, 1080, 1920])
  Frame dtype: torch.uint8
  Frame device: cpu
  Total frames in video: 277

=== Testing with CUDA ===
✓ CUDA decoding successful!
  Frame shape: torch.Size([3, 3, 1080, 1920])
  Frame dtype: torch.uint8
  Frame device: cuda:0
  Total frames in video: 277

=== Test Complete ===
```

---

## 性能测试

### CPU vs CUDA 性能对比

创建性能测试脚本 `test_performance.py`：

```python
import torch
import torchcodec
from torchcodec.decoders import VideoDecoder
import time

video_path = "/path/to/your/video.mp4"  # 替换为你的视频路径

print(f"TorchCodec version: {torchcodec.__version__}")
print(f"PyTorch version: {torch.__version__}")
print(f"CUDA device: {torch.cuda.get_device_name(0)}")
print(f"Video: {video_path}\n")

# Get video info
decoder_temp = VideoDecoder(video_path, device="cpu")
total_frames = len(decoder_temp)
sample_frame = decoder_temp.get_frames_at([0])
print(f"Total frames in video: {total_frames}")
print(f"Frame resolution: {sample_frame.data.shape[1:]}\n")

# Test settings
num_runs = 3
frame_indices = list(range(0, total_frames, 10))  # Sample every 10th frame
num_frames = len(frame_indices)

print(f"Testing with {num_frames} frames (every 10th frame)")
print(f"Number of runs: {num_runs}\n")

# ============ CPU Decoding ============
print("=" * 60)
print("CPU Decoding Test")
print("=" * 60)

cpu_times = []
for run in range(num_runs):
    decoder_cpu = VideoDecoder(video_path, device="cpu")

    start_time = time.time()
    frames_cpu = decoder_cpu.get_frames_at(indices=frame_indices)
    end_time = time.time()

    elapsed = end_time - start_time
    cpu_times.append(elapsed)
    fps = num_frames / elapsed

    print(f"Run {run+1}: {elapsed:.4f}s ({fps:.2f} fps)")

cpu_avg = sum(cpu_times) / len(cpu_times)
cpu_fps = num_frames / cpu_avg
print(f"\nAverage: {cpu_avg:.4f}s ({cpu_fps:.2f} fps)")

# ============ CUDA Decoding ============
print("\n" + "=" * 60)
print("CUDA Decoding Test (GB200)")
print("=" * 60)

cuda_times = []
for run in range(num_runs):
    decoder_cuda = VideoDecoder(video_path, device="cuda:0")

    torch.cuda.synchronize()
    start_time = time.time()

    frames_cuda = decoder_cuda.get_frames_at(indices=frame_indices)

    torch.cuda.synchronize()
    end_time = time.time()

    elapsed = end_time - start_time
    cuda_times.append(elapsed)
    fps = num_frames / elapsed

    print(f"Run {run+1}: {elapsed:.4f}s ({fps:.2f} fps)")

cuda_avg = sum(cuda_times) / len(cuda_times)
cuda_fps = num_frames / cuda_avg
print(f"\nAverage: {cuda_avg:.4f}s ({cuda_fps:.2f} fps)")

# ============ Summary ============
print("\n" + "=" * 60)
print("Performance Summary")
print("=" * 60)
print(f"CPU:  {cpu_avg:.4f}s ({cpu_fps:.2f} fps)")
print(f"CUDA: {cuda_avg:.4f}s ({cuda_fps:.2f} fps)")
speedup = cpu_avg / cuda_avg
print(f"\nSpeedup: {speedup:.2f}x faster on CUDA")
print(f"Time saved: {(cpu_avg - cuda_avg):.4f}s ({(1 - cuda_avg/cpu_avg)*100:.1f}% faster)")
```

运行测试：

```bash
python test_performance.py
```

### 我的测试结果

**测试环境：**
- GPU: NVIDIA GB200
- 视频: 1920x1080, 277帧
- 测试帧数: 28帧（每隔10帧采样）

**结果：**

| 指标 | CPU | CUDA (GB200) | 提升 |
|------|-----|--------------|------|
| 平均时间 | 2.6325s | 0.2418s | **10.89x 更快** |
| 吞吐量 | 10.64 fps | 115.80 fps | **10.89x** |
| 时间节省 | - | 2.39s | **90.8% 更快** |

### 详细性能测试（不同批量大小）

创建脚本 `test_performance_detailed.py`：

```python
import torch
import torchcodec
from torchcodec.decoders import VideoDecoder
import time
import numpy as np

video_path = "/path/to/your/video.mp4"

print(f"TorchCodec version: {torchcodec.__version__}")
print(f"PyTorch version: {torch.__version__}")
print(f"CUDA device: {torch.cuda.get_device_name(0)}")
print(f"Video: {video_path}\n")

# Get video info
decoder_temp = VideoDecoder(video_path, device="cuda:0")
total_frames = len(decoder_temp)
sample_frame = decoder_temp.get_frames_at([0])
print(f"Total frames in video: {total_frames}")
print(f"Frame resolution: {sample_frame.data.shape[1:]}\n")

# Test configurations
test_configs = [
    {"name": "10 frames (sparse)", "indices": list(range(0, total_frames, total_frames//10))[:10]},
    {"name": "28 frames (every 10th)", "indices": list(range(0, total_frames, 10))},
    {"name": "50 frames (every 5th)", "indices": list(range(0, total_frames, 5))},
    {"name": "All frames", "indices": list(range(total_frames))},
]

num_runs = 5

print("=" * 70)
print("CUDA Decoding Performance Test (GB200)")
print("=" * 70)

for config in test_configs:
    indices = config["indices"]
    num_frames = len(indices)

    print(f"\n📊 Test: {config['name']} ({num_frames} frames)")
    print("-" * 70)

    times = []

    for run in range(num_runs):
        decoder_cuda = VideoDecoder(video_path, device="cuda:0")

        # Warm up GPU
        if run == 0:
            _ = decoder_cuda.get_frames_at(indices[:1])
            torch.cuda.synchronize()

        torch.cuda.synchronize()
        start_time = time.time()

        frames_cuda = decoder_cuda.get_frames_at(indices=indices)

        torch.cuda.synchronize()
        end_time = time.time()

        elapsed = end_time - start_time
        times.append(elapsed)
        fps = num_frames / elapsed

        print(f"  Run {run+1}: {elapsed:.4f}s ({fps:.2f} fps)")

    # Statistics
    avg_time = np.mean(times)
    std_time = np.std(times)
    min_time = np.min(times)
    max_time = np.max(times)
    avg_fps = num_frames / avg_time

    print(f"\n  📈 Statistics:")
    print(f"     Average: {avg_time:.4f}s ± {std_time:.4f}s ({avg_fps:.2f} fps)")
    print(f"     Best:    {min_time:.4f}s ({num_frames/min_time:.2f} fps)")
    print(f"     Worst:   {max_time:.4f}s ({num_frames/max_time:.2f} fps)")

print("\n" + "=" * 70)
print("Test Complete")
print("=" * 70)
```

**我的详细测试结果：**

| 测试场景 | 帧数 | 平均速度 | 平均吞吐量 | 最佳性能 |
|---------|------|---------|-----------|---------|
| 稀疏采样 | 10帧 | 0.2109s | 47.42 fps | 57.45 fps |
| 每10帧采样 | 28帧 | 0.2333s | 120.03 fps | 139.03 fps |
| 每5帧采样 | 56帧 | 0.2487s | 225.19 fps | 236.19 fps |
| 全部帧 | 277帧 | 0.3373s | 821.22 fps | **1117.17 fps** 🔥 |

**关键发现：**
- 🚀 批量解码效率随帧数增加而提升
- 🏆 全帧解码峰值达到 **1117 fps**（比 30fps 视频快 37 倍！）
- ⚡ GB200 完美支持 sm_100 架构
- 💪 适合高吞吐量视频 AI 应用

---

## 常见问题

### Q1: 如何检查我的 FFmpeg 版本？

```bash
# 方法1: 使用 pkg-config
pkg-config --modversion libavcodec libavformat libavutil

# 方法2: 使用 ffmpeg 命令
ffmpeg -version | head -5

# 查看详细的库版本
ffmpeg -version 2>&1 | grep libavcodec
```

如果 libavcodec 版本 >= 61，你就需要应用本指南的修改。

### Q2: 编译时提示 "CUDA not found" 怎么办？

**检查 CUDA 安装：**
```bash
# 检查 nvcc
which nvcc
nvcc --version

# 检查 CUDA 库路径
echo $LD_LIBRARY_PATH | grep cuda
ls /usr/local/cuda/lib64/
```

**解决方法：**
```bash
# 设置 CUDA 路径
export PATH=/usr/local/cuda/bin:$PATH
export LD_LIBRARY_PATH=/usr/local/cuda/lib64:$LD_LIBRARY_PATH

# 或者在编译时指定
CMAKE_CUDA_COMPILER=/usr/local/cuda/bin/nvcc ...
```

### Q3: Wheel 文件名和 Python 版本不匹配？

生成的 wheel 文件名格式为：`torchcodec-0.7.0-cp312-cp312-linux_aarch64.whl`

- `cp312`: Python 3.12
- `linux_aarch64`: Linux ARM64 架构

如果你的 Python 版本不是 3.12，wheel 文件名会相应变化（如 `cp311` 对应 Python 3.11）。

**确认 Python 版本：**
```bash
python --version
python -c "import sys; print(f'cp{sys.version_info.major}{sys.version_info.minor}')"
```

### Q4: 如何确认编译的 wheel 支持 GB200 (sm_100)？

**方法1: 检查编译日志**

在编译输出中查找：
```
-- Added CUDA NVCC flags for: -gencode;arch=compute_100,code=sm_100
```

**方法2: 检查 PyTorch 的架构支持**

```python
import torch
print(torch.cuda.get_arch_list())
# 应该包含 'sm_100'
```

**方法3: 运行测试确认**

运行 CUDA 解码测试，成功表示支持：
```bash
python test_basic.py
```

### Q5: 为什么第一次运行 CUDA 解码比较慢？

这是正常现象，原因包括：
- **GPU 初始化**: 首次调用 CUDA 需要初始化设备
- **JIT 编译**: PyTorch 的 JIT 编译器需要编译算子
- **缓存预热**: FFmpeg 和 CUDA 的各种缓存需要预热

**解决方法：**
```python
# 在正式测试前进行 warm-up
decoder = VideoDecoder(video_path, device="cuda:0")
_ = decoder.get_frames_at([0])  # Warm up
torch.cuda.synchronize()

# 现在开始正式测试
start_time = time.time()
# ...
```

### Q6: 编译时内存不足怎么办？

如果出现 OOM（Out of Memory）错误：

**方法1: 减少并行任务数**
```bash
# 将 MAX_JOBS=64 改为更小的值
MAX_JOBS=32 ...  # 或 MAX_JOBS=16
```

**方法2: 增加 swap**
```bash
# 检查当前 swap
free -h

# 临时增加 swap (需要 root 权限)
sudo dd if=/dev/zero of=/swapfile bs=1G count=32
sudo chmod 600 /swapfile
sudo mkswap /swapfile
sudo swapon /swapfile
```

**方法3: 分阶段编译**
```bash
# 先只配置 CMake
mkdir -p build && cd build
cmake ..

# 再逐个编译目标
make libtorchcodec_core7 -j8
make libtorchcodec_custom_ops7 -j8
make libtorchcodec_pybind_ops7 -j8
```

### Q7: 能否跳过修改 CMakeLists.txt？

不建议。如果不修改：
- CMake 配置阶段会直接报错
- 无法生成 Makefile
- 完全无法编译

**唯一的替代方案：**
降级 FFmpeg 到 libavcodec 61 或更低版本（不推荐，因为可能失去新特性和 bug 修复）。

### Q8: TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1 安全吗？

是的，这是安全的：
- 只是允许编译器警告，不会改变运行时行为
- TorchCodec 使用的废弃 API 在 FFmpeg 7.1 中仍然可用
- FFmpeg 保持向后兼容性，废弃 API 通常会保留多个版本
- 后续版本的 TorchCodec 会更新代码以使用新 API

**长期解决方案：**
向 TorchCodec 项目提交 PR，更新代码使用 FFmpeg 7.1 的新 API。

### Q9: 编译成功但导入时出错？

**错误信息：**
```python
ImportError: libtorch_cuda.so: cannot open shared object file
```

**解决方法：**
```bash
# 检查 PyTorch 库路径
python -c "import torch; import os; print(os.path.dirname(torch.__file__))"

# 添加到 LD_LIBRARY_PATH
export LD_LIBRARY_PATH=/path/to/torch/lib:$LD_LIBRARY_PATH

# 或者在 Python 中设置
import sys
import os
torch_lib = "/path/to/torch/lib"
if torch_lib not in sys.path:
    sys.path.insert(0, torch_lib)
```

### Q10: 如何回退修改？

如果需要恢复原始代码：

```bash
# 如果你做了备份
cp src/torchcodec/_core/CMakeLists.txt.backup src/torchcodec/_core/CMakeLists.txt

# 或者从 git 恢复
git checkout src/torchcodec/_core/CMakeLists.txt

# 清理构建
rm -rf build/ dist/ src/torchcodec.egg-info/
```

---

## 参考资料

### 相关链接

- [TorchCodec GitHub](https://github.com/pytorch/torchcodec)
- [TorchCodec 文档](https://pytorch.org/torchcodec/)
- [FFmpeg 文档](https://ffmpeg.org/documentation.html)
- [PyTorch CUDA 文档](https://pytorch.org/docs/stable/notes/cuda.html)
- [NVIDIA GB200 规格](https://www.nvidia.com/en-us/data-center/gb200/)

### 相关 Issue

- [TorchCodec Issue #XXX](https://github.com/pytorch/torchcodec/issues): FFmpeg 7.1 compatibility
- 欢迎向上游提交 PR 以支持更新版本的 FFmpeg

### 版本信息

本指南基于以下版本测试：
- TorchCodec: 0.7.0
- PyTorch: 2.8.0+cu129
- CUDA: 12.9
- FFmpeg: 7.1 (libavcodec 62.13.101)
- 平台: Ubuntu 24.04, ARM64
- 硬件: NVIDIA GB200

### 贡献

如果你发现本指南有任何问题或改进建议，欢迎：
- 提交 Issue
- 发起 Pull Request
- 分享你的使用经验

---

## 总结

通过本指南，你应该能够：

✅ **理解问题**：为什么 TorchCodec 在 GB200 + FFmpeg 7.1 环境下无法编译

✅ **应用解决方案**：
- 修改 CMakeLists.txt 支持 libavcodec >= 61
- 禁用编译警告即错误

✅ **成功编译**：生成支持 GB200 (sm_100) 的 wheel 文件

✅ **验证功能**：测试 CPU 和 CUDA 解码功能

✅ **评估性能**：确认 GPU 加速效果（10.89x，峰值 1117 fps）

### 关键要点

1. **核心修改**：让 CMake 接受 libavcodec >= 61 的所有版本
2. **重要环境变量**：`TORCHCODEC_DISABLE_COMPILE_WARNING_AS_ERROR=1`
3. **CUDA 架构**：确保包含 `10.0` (sm_100) 支持 GB200
4. **性能验证**：CUDA 解码比 CPU 快 10.89 倍

### 下一步

- 🚀 将 wheel 用于你的视频 AI 项目
- 📊 在实际数据集上测试性能
- 🤝 向 TorchCodec 上游贡献改进
- 📚 探索 TorchCodec 的更多功能

祝编译顺利！如有问题，欢迎交流讨论。

---

*最后更新: 2025-10-17*
*作者: 根据实际编译经验整理*
*许可: 遵循 TorchCodec 项目的 BSD 许可*
