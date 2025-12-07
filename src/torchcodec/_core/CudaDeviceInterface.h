// Copyright (c) Meta Platforms, Inc. and affiliates.
// All rights reserved.
//
// This source code is licensed under the BSD-style license found in the
// LICENSE file in the root directory of this source tree.

#pragma once

#include <npp.h>
#include "src/torchcodec/_core/DeviceInterface.h"

namespace facebook::torchcodec {

class CudaDeviceInterface : public DeviceInterface {
 public:
  CudaDeviceInterface(const torch::Device& device);

  virtual ~CudaDeviceInterface();

  std::optional<const AVCodec*> findCodec(const AVCodecID& codecId) override;

  void initializeContext(AVCodecContext* codecContext) override;

  void convertAVFrameToFrameOutput(
      const VideoStreamOptions& videoStreamOptions,
      const AVRational& timeBase,
      UniqueAVFrame& avFrame,
      FrameOutput& frameOutput,
      std::optional<torch::Tensor> preAllocatedOutputTensor =
          std::nullopt) override;

 private:
  // Performance statistics for profiling PyTorch API overhead
  struct PerformanceStats {
    // Tensor allocation statistics
    int64_t tensor_alloc_count = 0;
    double tensor_alloc_total_ms = 0.0;
    double tensor_alloc_min_ms = 1e9;
    double tensor_alloc_max_ms = 0.0;

    // CUDA Stream management (getCurrentCUDAStream)
    int64_t stream_get_current_count = 0;
    double stream_get_current_total_ms = 0.0;
    double stream_get_current_min_ms = 1e9;
    double stream_get_current_max_ms = 0.0;

    // CUDA Stream management (getStreamFromExternal)
    int64_t stream_get_external_count = 0;
    double stream_get_external_total_ms = 0.0;
    double stream_get_external_min_ms = 1e9;
    double stream_get_external_max_ms = 0.0;

    // CUDA Event creation
    int64_t event_create_count = 0;
    double event_create_total_ms = 0.0;
    double event_create_min_ms = 1e9;
    double event_create_max_ms = 0.0;

    // CUDA Event record operation
    int64_t event_record_count = 0;
    double event_record_total_ms = 0.0;
    double event_record_min_ms = 1e9;
    double event_record_max_ms = 0.0;

    // CUDA Event block operation
    int64_t event_block_count = 0;
    double event_block_total_ms = 0.0;
    double event_block_min_ms = 1e9;
    double event_block_max_ms = 0.0;

    // NPP color conversion
    int64_t npp_convert_count = 0;
    double npp_convert_total_ms = 0.0;
    double npp_convert_min_ms = 1e9;
    double npp_convert_max_ms = 0.0;

    // Overall statistics
    int64_t total_frames_decoded = 0;
    double total_convert_time_ms = 0.0;
  };

  // Helper to update statistics
  inline void updateStats(
      int64_t& count,
      double& total,
      double& min_val,
      double& max_val,
      double elapsed_ms) {
    count++;
    total += elapsed_ms;
    min_val = std::min(min_val, elapsed_ms);
    max_val = std::max(max_val, elapsed_ms);
  }

  void printPerformanceStats() const;

  UniqueAVBufferRef ctx_;
  std::unique_ptr<NppStreamContext> nppCtx_;
  PerformanceStats perfStats_;
};

} // namespace facebook::torchcodec
