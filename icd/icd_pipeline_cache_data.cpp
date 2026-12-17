/*
 * Copyright (c) 2024-2025 The Khronos Group Inc.
 * Copyright (c) 2024-2025 RasterGrid Kft.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "icd_pipeline_cache_data.h"
#include "vksc_device.h"
#include "vksc_instance.h"
#include "vksc_global.h"

#include <vulkan/utility/vk_struct_helper.hpp>
#include <spirv-tools/optimizer.hpp>
#include <spirv/unified1/spirv.hpp>

namespace icd {

PipelineStage::PipelineStage(const Pipeline& pipeline, uint32_t stage_idx, std::vector<uint32_t>&& spirv, std::string&& entry_point)
    : device_(pipeline.GetDevice()), stage_idx_(stage_idx), spirv_(std::move(spirv)), entry_point_(std::move(entry_point)) {}

PipelineStage::~PipelineStage() {
    if (shader_module_ != VK_NULL_HANDLE) {
       // GetDevice().DestroyShaderModule(shader_module_, nullptr);
    }
}

VkResult PipelineStage::ValidateStage(const Pipeline& pipeline) const {
    std::unique_lock lock(shader_module_mutex_);
    if (shader_module_ != VK_NULL_HANDLE) {
        // If we already managed to create the shader module for this stage of the pipeline
        // then no need to redo validation
        return VK_SUCCESS;
    }

    // Validate SPIR-V
    spv_target_env spirv_environment = GetDevice().GetSpirvEnvironment();
    spv_context ctx = spvContextCreate(spirv_environment);
    spv_const_binary_t binary{spirv_.data(), spirv_.size()};
    spv_diagnostic diag = nullptr;
    const auto& options = GetDevice().GetSpirvValidatorOptions();
    spv_result_t spv_valid = spvValidateWithOptions(ctx, options, &binary, &diag);
    if (spv_valid != SPV_SUCCESS) {
        if (spv_valid == SPV_WARNING) {
            GetDevice().Log().Warning("VKSC-EMU-PipelineCacheData-SpirvVal",
                                      "SPIR-V data at stage index %u for pipeline (%s) produced spirv-val warning:\n%s", stage_idx_,
                                      pipeline.ID().toString().c_str(), diag && diag->error ? diag->error : "(no error text)");
        } else {
            GetDevice().ReportFault(VK_FAULT_LEVEL_CRITICAL, VK_FAULT_TYPE_INVALID_API_USAGE);
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-SpirvVal",
                                    "SPIR-V data at stage index %u for pipeline (%s) produced spirv-val error:\n%s", stage_idx_,
                                    pipeline.ID().toString().c_str(), diag && diag->error ? diag->error : "(no error text)");
            spvDiagnosticDestroy(diag);
            spvContextDestroy(ctx);
            return VK_ERROR_VALIDATION_FAILED;
        }
    }
    spvDiagnosticDestroy(diag);
    spvContextDestroy(ctx);

    return CreateShaderModule(pipeline, spirv_);
}

VkResult PipelineStage::CreateShaderModule(const Pipeline& pipeline, const std::vector<uint32_t>& spirv) const {
    auto create_info = vku::InitStruct<VkShaderModuleCreateInfo>();
    create_info.codeSize = spirv.size() * sizeof(uint32_t);
    create_info.pCode = spirv.data();
    auto result = GetDevice().CreateShaderModule(&create_info, nullptr, &shader_module_);
    if (result < VK_SUCCESS) {
        GetDevice().ReportFault(VK_FAULT_LEVEL_CRITICAL, VK_FAULT_TYPE_IMPLEMENTATION);
        GetDevice().Log().Error("VKSC-EMU-Shader-ShaderModuleCreateFailed",
                                "Failed to create VkShaderModule for pipeline %s stage index %u (result: %d)",
                                pipeline.ID().toString().c_str(), GetIndex(), result);
    }
    return result;
}

Pipeline::Pipeline(const PipelineCache& pipeline_cache, const utils::UUID& id, uint64_t memory_size)
    : device_(pipeline_cache.GetDevice()), id_(id), memory_size_(memory_size), stages_(), pipeline_json_parser_(vpjCreateParser()) {
    vpjSetAcceptLegacyInvalidInputData(pipeline_json_parser_, !vksc::ICD.Environment().StrictPipelineJsonParsing());
}

PipelineCache::PipelineCache(vksc::Device& device, const VkPipelineCacheCreateInfo& create_info) : device_(device), pipelines_() {
    if (create_info.pInitialData == nullptr) {
        valid_ = false;
        return;
    }

    icd::PipelineCacheData data(create_info);
    if (!ValidatePipelineCacheDataHeader(data)) {
        valid_ = false;
        return;
    }

    for (uint32_t pipeline_idx = 0; pipeline_idx < data.PipelineIndexCount(); ++pipeline_idx) {
        std::vector<std::string> entry_points{};

        auto entry = data.PipelineIndexEntry(pipeline_idx);
        auto id = entry.PipelineID();
        icd::Pipeline pipeline(*this, id, entry->pipelineMemorySize);

        if (!ValidatePipelineCacheDataEntry(data, pipeline_idx, pipeline, &entry_points)) {
            valid_ = false;
            return;
        }

        for (uint32_t stage_idx = 0; stage_idx < entry.StageIndexCount(); ++stage_idx) {
            if (!pipeline.AddStage(
                    icd::PipelineStage(pipeline, stage_idx, entry.StageSPIRV(stage_idx), std::move(entry_points[stage_idx])))) {
                valid_ = false;
                return;
            }
        }

        if (!pipelines_.emplace(pipeline.ID(), std::move(pipeline)).second) {
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-DuplicatePipelineID",
                                    "Duplicate pipeline ID (%s) in pipeline cache data (%p)", id.toString().c_str(),
                                    create_info.pInitialData);
            valid_ = false;
            return;
        }
    }
}

bool PipelineCache::ValidatePipelineCacheDataHeader(const icd::PipelineCacheData& data) {
    auto header = data.GetHeader();
    if (!header.has_value() || header->headerVersionOne.headerSize != sizeof(VkPipelineCacheHeaderVersionSafetyCriticalOne) ||
        header->headerVersionOne.headerVersion != VK_PIPELINE_CACHE_HEADER_VERSION_SAFETY_CRITICAL_ONE ||
        header->validationVersion != VK_PIPELINE_CACHE_VALIDATION_VERSION_SAFETY_CRITICAL_ONE ||
        header->pipelineIndexStride < sizeof(VkPipelineCacheSafetyCriticalIndexEntry) ||
        header->pipelineIndexOffset + header->pipelineIndexCount * header->pipelineIndexStride > data.Size()) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidHeader", "Invalid header in pipeline cache data (%p)",
                                data.Data());
        return false;
    }

    if (header->implementationData != VK_DRIVER_ID_VULKAN_SC_EMULATION_ON_VULKAN) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-Incompatible",
                                "Incompatible implementation data (%u) in pipeline cache data (%p)", header->implementationData,
                                data.Data());
        return false;
    }

    if (header->headerVersionOne.vendorID != VK_VENDOR_ID_KHRONOS) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidVendorID", "Invalid vendor ID (%u) in pipeline cache data (%p)",
                                header->headerVersionOne.vendorID, data.Data());
        return false;
    }

    if (header->headerVersionOne.deviceID != VK_DEVICE_ID_PORTABLE) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidDeviceID", "Invalid device ID (%u) in pipeline cache data (%p)",
                                header->headerVersionOne.deviceID, data.Data());
        return false;
    }

    if (utils::UUID(header->headerVersionOne.pipelineCacheUUID) != utils::UUID(utils::EmulationPipelineCacheUUID)) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidPipelineCacheUUID",
                                "Invalid pipeline cache UUID (%s) in pipeline cache data (%p)",
                                utils::UUID(header->headerVersionOne.pipelineCacheUUID).toString().c_str(), data.Data());
        return false;
    }

    return true;
}

bool PipelineCache::ValidatePipelineCacheDataEntry(const icd::PipelineCacheData& data, uint32_t pipeline_idx, Pipeline& pipeline,
                                                   std::vector<std::string>* entry_points) {
    auto entry = data.PipelineIndexEntry(pipeline_idx);
    if (!entry) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidPipelineEntry",
                                "Invalid pipeline entry at index %u in pipeline cache data (%p)", pipeline_idx, data.Data());
        return false;
    }

    if (entry->jsonSize == 0 || entry->jsonOffset + entry->jsonSize > data.Size()) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidJson",
                                "Missing or out-of-bounds JSON data for pipeline (%s) in pipeline cache data (%p)",
                                entry.PipelineID().toString().c_str(), data.Data());
        return false;
    }

    if (entry->stageIndexCount == 0 || entry->stageIndexStride != sizeof(VkPipelineCacheStageValidationIndexEntry) ||
        entry->stageIndexOffset + entry->stageIndexCount * entry->stageIndexStride > data.Size()) {
        GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidStageValidation",
                                "Missing or out-of-bounds stage validation data for pipeline (%s) in pipeline cache data (%p)",
                                entry.PipelineID().toString().c_str(), data.Data());
        return false;
    }

    {
        const auto get_pipeline_type = [](const VpjData& pipeline_data) {
            const VkBaseInStructure* in_struct =
                reinterpret_cast<const VkBaseInStructure*>(pipeline_data.graphicsPipelineState.pGraphicsPipeline);
            return in_struct->sType;
        };

        const char* messages = nullptr;
        if (!vpjParsePipelineJson(pipeline.GetPipelineJsonParser(), entry.JSONData(), &pipeline.GetPipelineJsonData(), &messages)) {
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidJson",
                                    "Failed to parse JSON data for pipeline (%s) in pipeline cache data (%p):\n%s",
                                    entry.PipelineID().toString().c_str(), data.Data(), messages);
            return false;
        }

        uint32_t stage_count = 0;
        const VkPipelineShaderStageCreateInfo* stages = nullptr;

        switch (get_pipeline_type(pipeline.GetPipelineJsonData())) {
            case VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO: {
                const VkGraphicsPipelineCreateInfo* graphics_pipeline = static_cast<const VkGraphicsPipelineCreateInfo*>(
                    pipeline.GetPipelineJsonData().graphicsPipelineState.pGraphicsPipeline);
                stage_count = graphics_pipeline->stageCount;
                stages = graphics_pipeline->pStages;
                break;
            }
            case VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO: {
                const VkComputePipelineCreateInfo* compute_pipeline = static_cast<const VkComputePipelineCreateInfo*>(
                    pipeline.GetPipelineJsonData().computePipelineState.pComputePipeline);
                stage_count = 1;
                stages = &compute_pipeline->stage;
                break;
            }
            default:
                GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidJson",
                                        "Unknown pipeline type in JSON for pipeline (%s) from pipeline cache data (%p)",
                                        entry.PipelineID().toString().c_str(), data.Data());
                return false;
        }

        if (stage_count != entry.StageIndexCount()) {
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidJson",
                                    "JSON data stage count (%zu) for pipeline (%s) does not match stage index entry count (%u) for "
                                    "pipeline (%s) in pipeline cache data (%p)",
                                    stage_count, entry.StageIndexCount(), entry.PipelineID().toString().c_str(), data.Data());
            return false;
        }

        // Collect entry point names
        entry_points->reserve(stage_count);
        for (uint32_t stage_idx = 0; stage_idx < stage_count; stage_idx++) {
            const auto& stage = stages[stage_idx];
            entry_points->emplace_back(stage.pName);
        }
    }

    // Validate stage entry metadata but do not actually validate SPIR-V here (with the exception of the header)
    for (uint32_t stage_idx = 0; stage_idx < entry.StageIndexCount(); ++stage_idx) {
        auto stage_info = entry.StageIndexEntry(stage_idx);
        if (!entry) {
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidStageEntry",
                                    "Invalid stage validation entry at index %u for pipeline (%s) in pipeline cache data (%p)",
                                    stage_idx, entry.PipelineID().toString().c_str(), data.Data());
            return false;
        }

        if (stage_info->codeSize == 0 || stage_info->codeSize % 4 != 0 ||
            stage_info->codeOffset + stage_info->codeSize > data.Size()) {
            GetDevice().Log().Error(
                "VKSC-EMU-PipelineCacheData-InvalidJson",
                "Missing or out-of-bounds SPIR-V data at stage index %u for pipeline (%s) in pipeline cache data (%p)", stage_idx,
                entry.PipelineID().toString().c_str(), data.Data());
            return false;
        }

        uint32_t spv_header = 0;
        memcpy(&spv_header, data.Data() + stage_info->codeOffset, sizeof(spv_header));
        if (spv_header != spv::MagicNumber) {
            GetDevice().Log().Error("VKSC-EMU-PipelineCacheData-InvalidSpirvHeader",
                                    "SPIR-V header is invalid for stage index %u for pipeline (%s) in pipeline cache data (%p)",
                                    stage_idx, entry.PipelineID().toString().c_str(), data.Data());
            return false;
        }
    }

    return true;
}

}  // namespace icd
