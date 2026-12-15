/*
 * Copyright (c) 2024-2026 The Khronos Group Inc.
 * Copyright (c) 2024-2026 RasterGrid Kft.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <vulkan/vulkan.h>

#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <optional>

namespace icd {

class EnvironmentHelper {
  public:
    EnvironmentHelper();

    VkDebugUtilsMessageSeverityFlagsEXT LogSeverityEnv() const { return log_severity_; }
    bool RecyclePipelineMemory() const { return recycle_pipeline_memory_; }
    const std::optional<uint32_t>& GetGlobalMaxInstances() const { return global_max_instances_; }
    uint32_t GetMaxLogicalDevices() const { return max_logical_devices_; }
    uint32_t GetEmulatedDisplayCount() const { return emulated_display_count_; }
    const char* GetEmulatedDisplayConfig() const { return emulated_display_config_; }
    bool StrictPipelineJsonParsing() const { return strict_pipeline_json_parsing_; }
    bool AllowPipelineJsonDataMismatch() const { return allow_pipeline_json_data_mismatch_; }

    const std::unordered_map<const char*, std::string> PrivateEnvs() const { return private_envs_; }
    const std::unordered_map<const char*, std::string> LayeredEnvs() const { return layered_envs_; }
    std::mutex& EnvironmentOverrideMutex() const;

  private:
    VkDebugUtilsMessageSeverityFlagsEXT ParseLogSeverity();
    bool ParseRecyclePipelineMemory();
    std::optional<uint32_t> ParseGlobalMaxInstances();
    uint32_t ParseMaxLogicalDevices();
    uint32_t ParseEmulatedDisplayCount();
    bool ParseStrictPipelineJsonParsing();
    bool ParseAllowPipelineJsonDataMismatch();
    const std::unordered_map<const char*, std::string> InitPrivateEnvs();
    const std::unordered_map<const char*, std::string> InitLayeredEnvs();
    const std::vector<const char*>& LoaderEnvVars() const;

    const VkDebugUtilsMessageSeverityFlagsEXT log_severity_;
    const bool recycle_pipeline_memory_;
    const std::optional<uint32_t> global_max_instances_;
    const uint32_t max_logical_devices_;
    const uint32_t emulated_display_count_;
    const char* emulated_display_config_;
    const bool strict_pipeline_json_parsing_;
    const bool allow_pipeline_json_data_mismatch_;
    const std::unordered_map<const char*, std::string> private_envs_;
    const std::unordered_map<const char*, std::string> layered_envs_;
};

class EnvironmentOverride {
  public:
    EnvironmentOverride(const EnvironmentHelper& env);
    ~EnvironmentOverride();

  private:
    std::unique_lock<std::mutex> lock_;
    const EnvironmentHelper& env_;
};

}  // namespace icd
